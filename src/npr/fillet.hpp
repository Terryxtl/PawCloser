#pragma once
#include "muscle.hpp"
#include "skeleton.hpp"

namespace paw::npr {
struct Ring {
    Vec center,x,z;
    Vec point(const Vertex& v) const {return center+x*v.u+z*v.v;}
};

// Distance to the swept trunk, measured in the section through the point.
struct Tube {
    void add(Vec center,Vec x,Vec z) {
        float width=std::sqrt(dot(x,x)),depth=std::sqrt(dot(z,z));
        if(width<1 || depth<1) return;
        x=x*(1/width);z=z*(1/depth);
        Vec n=cross(x,z);
        if(count && dot(center-rings[0].center,n)<0) n=n*-1;
        rings[count++]={center,x,z,n,width,depth};
        // Orient the first section once the direction of the sweep is known.
        if(count==2 && dot(center-rings[0].center,rings[0].n)<0) rings[0].n=rings[0].n*-1;
    }
    Touch touch(Vec p) const {
        Touch best;
        float last=dot(p-rings[0].center,rings[0].n);
        for(int j=1;j<count;j++) {
            float next=dot(p-rings[j].center,rings[j].n);
            if(last>=0 && next<0) section(p,rings[j-1],rings[j],last/(last-next),best);
            last=next;
        }
        return best;
    }
private:
    struct Slice {Vec center,x,z,n;float width,depth;} rings[torsoRows+1];
    int count=0;
    static void section(Vec p,const Slice& a,const Slice& b,float t,Touch& best) {
        Vec step=b.center-a.center,d=p-a.center-step*t;
        Vec x=unit(blend(a.x,b.x,t)),z=unit(blend(a.z,b.z,t)),n=unit(blend(a.n,b.n,t));
        float w=a.width+(b.width-a.width)*t,h=a.depth+(b.depth-a.depth)*t;
        float u=dot(d,x)/w,v=dot(d,z)/h,r=std::sqrt(u*u+v*v);
        if(r<.05f) return;
        // The section shifts and swells along the tube, which tilts the normal.
        float run=std::max(1.f,dot(step,n));
        float axial=-(u*u*(b.width-a.width)/w+v*v*(b.depth-a.depth)/h+u*dot(step,x)/w+v*dot(step,z)/h)/(r*run);
        Vec grade=x*(u/(w*r))+z*(v/(h*r))+n*axial;
        float slope=std::sqrt(dot(grade,grade)),distance=(r-1)/slope;
        if(distance<best.distance) best={distance,grade*(1/slope)};
    }
};

// Upper and lower muscles of one limb. Only the upper ones grow out of the trunk.
struct Root {
    Muscle upper[2],lower[2];
    Touch touch(Vec p) const {return merge(reach(upper[0],p),reach(upper[1],p),8);}
    // Further down the limb only leans on the body. Skin on skin keeps its crease.
    float share(Vec p,float distance) const {
        float away=std::min(reach(lower[0],p).distance,reach(lower[1],p).distance);
        return ease((away-distance+7)/16);
    }
};

// The trunk and the limbs are separate closed shells. Where they cross, the skin
// of both is lifted onto one rounded surface, the smooth union of the two shapes.
// The topology never changes and the hidden parts stay hidden, but the crease
// and the islands of a thigh barely breaking through the flank disappear.
struct Fillet {
    static constexpr float band=17;
    static constexpr int start=12;
    static constexpr int count=2+32*(torsoRows-1)+2*(2+24*(limbRows-1))+2*(2+20*(limbRows-1));

    // Direction of the joined surface, scaled by how close the seam is.
    Vec seam[count];
    static Vec join(Vec own,const Touch& other,float weight) {
        float h=(1-std::abs(other.distance)/band)*weight;
        // Opposite skins, as in a groin, have no common surface.
        h*=ease((dot(own,other.normal)+.85f)/.7f);
        if(h<=0) return {0,0,0};
        return unit(own*(1-.5f*h)+other.normal*(.5f*h))*h;
    }
    template<class Surface>
    static Vec facing(const Surface& out,const Sheet& s,int row,int k) {
        auto at=[&](int j,int i) {return out[s.at(j,i)].p;};
        Vec n=cross(at(row,k+1)-at(row,k+s.sides-1),at(row+1,k)-at(row-1,k));
        return n*(1/std::sqrt(std::max(1.e-6f,dot(n,n))));
    }
    template<class Surface>
    void solve(const Mesh& mesh,Surface& out,const Tube& trunk,const Root (&limbs)[4]) {
        const auto& s=mesh.trunk;
        for(int foot=0;foot<4;foot++) {
            const auto& limb=mesh.limb[foot];
            for(int j=start+1;j<limbRows;j++) for(int k=0;k<limb.sides;k++) {
                auto id=limb.at(j,k);
                Vec p=out[id].p;
                auto touch=trunk.touch(p);
                seam[id]={0,0,0};
                if(std::abs(touch.distance)<band)
                    seam[id]=join(facing(out,limb,j,k),touch,limbs[foot].share(p,0));
            }
        }
        for(int j=1;j<torsoRows;j++) for(int k=0;k<s.sides;k++) {
            auto id=s.at(j,k);
            Vec p=out[id].p,own{0,0,0},sum{0,0,0};
            bool known=false;
            for(auto& limb:limbs) {
                auto touch=limb.touch(p);
                if(std::abs(touch.distance)>=band) continue;
                if(!known) {own=facing(out,s,j,k);known=true;}
                sum=sum+join(own,touch,limb.share(p,touch.distance));
            }
            float h=std::sqrt(dot(sum,sum));
            seam[id]=h>1?sum*(1/h):sum;
        }
        auto lift=[&](const Sheet& s,int from) {
            for(int j=from;j<s.rows;j++) for(int k=0;k<s.sides;k++) {
                auto id=s.at(j,k);
                float h=std::sqrt(dot(seam[id],seam[id]));
                out[id].p=out[id].p+seam[id]*(.25f*band*h);
            }
        };
        for(auto& limb:mesh.limb) lift(limb,start+1);
        lift(s,1);
    }
    // Both skins shade alike along the seam. Returns how close it is.
    float shade(size_t id,Vec& n) const {
        Vec d=seam[id];
        float h=std::sqrt(dot(d,d));
        if(h<=0) return 0;
        d=d*(1/h);
        n=unit(blend(n,d,ease(h)*ease(4*dot(n,d))));
        return h;
    }
};
} // namespace paw::npr
