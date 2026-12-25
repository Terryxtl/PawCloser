#pragma once
// How deep the parts of the deformed cat sit inside one another. Shared by the
// review tool and the clearance test, so both judge the same mesh.
#include "../src/npr/rig.hpp"
#include <array>

namespace paw::npr {
// Closed shells of the coat. The shoulder and hip caps are meant to sit inside
// the trunk, so each pair only counts the rows that should stay outside.
enum Solid { SolidArmL,SolidArmR,SolidLegL,SolidLegR,SolidTrunk,SolidHead,SolidTail,solidCount };
inline constexpr const char* solidNames[]={"armL","armR","legL","legR","trunk","head","tail"};
inline int solidOf(const Binding& b,int paint) {
    switch(b.part) {
    case Part::Arm: return SolidArmL+b.side;
    case Part::Thigh: return SolidLegL+b.side;
    case Part::Torso: return SolidTrunk;
    case Part::Curl: return SolidTail;
    case Part::Skull: return paint==Head?SolidHead:-1;
    }
    return -1;
}
struct Overlap {
    float depth=0;
    Vec at{};
    int ring=0;
};
class Clearance {
    const Mesh& mesh;
    std::vector<uint32_t> tris[solidCount];  // first index of each triangle
    std::vector<uint32_t> verts[solidCount];
    struct Box {Vec lo{1e6f,1e6f,1e6f},hi{-1e6f,-1e6f,-1e6f};
        void add(Vec p) {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        bool has(Vec p) const {return p.x>lo.x && p.x<hi.x && p.y>lo.y && p.y<hi.y && p.z>lo.z && p.z<hi.z;}
    };
    // Triangles binned over the floor plane, for vertical rays.
    static constexpr int cells=24;
    struct Bins {
        Box box;
        std::vector<uint32_t> cell[cells*cells];
    };
    static float triangle(Vec p,Vec a,Vec b,Vec c) {
        // Closest point on a triangle (Ericson, Real-Time Collision Detection 5.1.5).
        Vec ab=b-a,ac=c-a,ap=p-a;
        float d1=dot(ab,ap),d2=dot(ac,ap);
        auto far=[&](Vec q) {Vec d=p-q;return dot(d,d);};
        if(d1<=0 && d2<=0) return far(a);
        Vec bp=p-b;
        float d3=dot(ab,bp),d4=dot(ac,bp);
        if(d3>=0 && d4<=d3) return far(b);
        float vc=d1*d4-d3*d2;
        if(vc<=0 && d1>=0 && d3<=0) return far(a+ab*(d1/(d1-d3)));
        Vec cp=p-c;
        float d5=dot(ab,cp),d6=dot(ac,cp);
        if(d6>=0 && d5<=d6) return far(c);
        float vb=d5*d2-d1*d6;
        if(vb<=0 && d2>=0 && d6<=0) return far(a+ac*(d2/(d2-d6)));
        float va=d3*d6-d5*d4;
        if(va<=0 && d4-d3>=0 && d5-d6>=0) return far(b+(c-b)*((d4-d3)/((d4-d3)+(d5-d6))));
        float k=1/(va+vb+vc);
        return far(a+ab*(vb*k)+ac*(vc*k));
    }
public:
    // Outermost row of each limb that has to stay clear of the other part.
    // Zero skips the pair.
    static int rows(int a,int b) {
        bool arm=a<=SolidArmR,leg=a==SolidLegL || a==SolidLegR;
        if(arm) return b<=SolidArmR?bones::legRows[2]+2:b==SolidHead?bones::legRows[2]:b==SolidTrunk?15:b==SolidTail?0:bones::legRows[2];
        if(leg) return b==SolidTrunk?wrist+1:b<=SolidArmR?bones::legRows[2]:b==SolidHead?limbRows-1:b==SolidTail?0:bones::legRows[2]+1;
        if(a==SolidTail) return b==SolidTail?0:tailRows;
        return 0;
    }
    explicit Clearance(const Mesh& m):mesh(m) {
        for(size_t i=0;i<mesh.vertices.size();i++) {
            int s=solidOf(mesh.bindings[i],int(mesh.vertices[i].paint));
            if(s>=0) verts[s].push_back(uint32_t(i));
        }
        for(size_t t=0;t<mesh.indices.size();t+=3) {
            auto i=mesh.indices[t];
            int s=solidOf(mesh.bindings[i],int(mesh.vertices[i].paint));
            if(s>=0) tris[s].push_back(uint32_t(t));
        }
    }
    using Table=std::array<std::array<Overlap,solidCount>,solidCount>;
    Table measure(const Surface& skin) const {
        Table table{};
        // A slightly skewed ray avoids the regular ring seams.
        auto skew=[](Vec v) {return Vec{v.x-.0137f*v.y,v.y,v.z-.0071f*v.y};};
        // Two limbs that meet inside the trunk show no seam, so test it first.
        std::vector<unsigned char> buried(skin.size());
        for(int b:{int(SolidTrunk),0,1,2,3,int(SolidHead),int(SolidTail)}) {
            Bins bins;
            for(auto i:verts[b]) bins.box.add(skin[i].p);
            Box flat;
            for(auto i:verts[b]) flat.add(skew(skin[i].p));
            float sx=cells/(flat.hi.x-flat.lo.x+.01f),sz=cells/(flat.hi.z-flat.lo.z+.01f);
            auto cx=[&](float x) {return std::clamp(int((x-flat.lo.x)*sx),0,cells-1);};
            auto cz=[&](float z) {return std::clamp(int((z-flat.lo.z)*sz),0,cells-1);};
            bool filled=false;
            auto inside=[&](Vec p) {
                if(!filled) {
                    filled=true;
                    for(auto t:tris[b]) {
                        Box box;
                        for(int k=0;k<3;k++) box.add(skew(skin[mesh.indices[t+k]].p));
                        for(int z=cz(box.lo.z);z<=cz(box.hi.z);z++) for(int x=cx(box.lo.x);x<=cx(box.hi.x);x++)
                            bins.cell[z*cells+x].push_back(t);
                    }
                }
                Vec q=skew(p);
                int winding=0;
                for(auto t:bins.cell[cz(q.z)*cells+cx(q.x)]) {
                    Vec v[3];
                    for(int k=0;k<3;k++) v[k]=skew(skin[mesh.indices[t+k]].p)-q;
                    if(v[0].y<0 && v[1].y<0 && v[2].y<0) continue;
                    float u=cross(v[1],v[2]).y,w=cross(v[2],v[0]).y,s=cross(v[0],v[1]).y;
                    if((u<0 || w<0 || s<0) && (u>0 || w>0 || s>0)) continue;
                    float sum=u+w+s;
                    if(sum!=0 && (u*v[0].y+w*v[1].y+s*v[2].y)/sum>0) winding+=sum>0?1:-1;
                }
                return winding!=0;
            };
            for(int a=0;a<solidCount;a++) {
                int limit=a==b?0:rows(a,b);
                if(!limit) continue;
                const bool cover=b==SolidTrunk;
                auto& worst=table[a][b];
                for(auto i:verts[a]) {
                    int ring=mesh.bindings[i].ring;
                    // The first links of the tail leave through the rump.
                    const bool counts=a==SolidTail?ring>=9:ring<=limit;
                    if((!counts && !cover) || (buried[i] && !cover)) continue;
                    Vec p=skin[i].p;
                    if(!bins.box.has(p) || !inside(p)) continue;
                    if(cover) buried[i]=1;
                    if(!counts) continue;
                    float best=1e12f;
                    for(auto t:tris[b]) {
                        auto* k=&mesh.indices[t];
                        best=std::min(best,triangle(p,skin[k[0]].p,skin[k[1]].p,skin[k[2]].p));
                    }
                    best=std::sqrt(best);
                    if(best>worst.depth) worst={best,p,ring};
                }
            }
        }
        return table;
    }
};
} // namespace paw::npr
