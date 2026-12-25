#pragma once
#include "rig.hpp"

namespace paw::npr {
// The skin of a limb or the trunk as a solid, for contacts between flesh. The proxies are
// good enough to steer bones, but skin also fills the hollow behind a knee.
// A point falls between two rings of the mesh, and there into one patch of it.
class Sweep {
public:
    static constexpr int widest=32,most=limbRows;
    struct Hit {
        float depth=-1e6f; // Positive inside.
        Vec normal{0,1,0};
        float row=0;
    };
    struct Box {
        Vec lo{1e6f,1e6f,1e6f},hi{-1e6f,-1e6f,-1e6f};
        void add(Vec p) {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        void add(const Box& b) {add(b.lo);add(b.hi);}
        bool meets(const Box& b,float gap) const {
            return lo.x<b.hi.x+gap && b.lo.x<hi.x+gap && lo.y<b.hi.y+gap && b.lo.y<hi.y+gap &&
                   lo.z<b.hi.z+gap && b.lo.z<hi.z+gap;
        }
    };
    Box all;
    void build(const Surface& skin,const Sheet& sheet) {
        sides=sheet.sides;end=sheet.rows-1;all={};
        for(int j=1;j<=end;j++) {
            auto& r=ring[j];
            r.box={};r.center={0,0,0};
            for(int k=0;k<sides;k++) {
                r.rim[k]=skin[sheet.at(j,k)].p;
                r.box.add(r.rim[k]);r.center=r.center+r.rim[k];
            }
            r.center=r.center*(1.f/sides);
            Vec n{0,0,0};
            for(int k=0;k<sides;k++) n=n+cross(r.rim[k]-r.center,r.rim[(k+1)%sides]-r.center);
            r.normal=unit(n+Vec{0,1.e-4f,0});
            all.add(r.box);
        }
        // Order the planes from the pad to the cap.
        for(int j=1;j<=end;j++) {
            auto& r=ring[j];
            const Vec along=ring[std::min(j+1,end)].center-ring[std::max(j-1,1)].center;
            r.sign=dot(r.normal,along)<0?-1.f:1.f;
            r.axis=r.normal*r.sign;
            r.x=unit(r.rim[0]-r.center-r.normal*dot(r.rim[0]-r.center,r.normal));
            r.z=cross(r.normal,r.x);
            for(int k=0;k<sides;k++) {
                const Vec d=r.rim[k]-r.center;
                r.u[k]=dot(d,r.x);r.v[k]=dot(d,r.z);
            }
        }
    }
    // Rows close to a box. False if there are none.
    bool span(const Box& box,float gap,int& first,int& last) const {
        first=most;last=0;
        if(!all.meets(box,gap)) return false;
        for(int j=1;j<=end;j++) if(ring[j].box.meets(box,gap)) {first=std::min(first,j);last=std::max(last,j);}
        if(!last) return false;
        first=std::max(1,first-1);last=std::min(end,last+1);
        return first<last;
    }
    Hit touch(Vec p) const {return touch(p,1,end);}
    Hit touch(Vec p,int first,int last) const {
        Hit best;
        float below=dot(p-ring[first].center,ring[first].axis);
        for(int j=first;j<last;j++) {
            const float above=dot(p-ring[j+1].center,ring[j+1].axis);
            if(below>=0 && above<0) patch(p,j,below/(below-above),best);
            below=above;
        }
        return best;
    }
    const Box& box(int row) const {return ring[row].box;}
private:
    struct Ring {
        Vec center,normal,axis,x,z;
        float sign;
        Box box;
        std::array<Vec,widest> rim;
        std::array<float,widest> u,v; // Rim in the plane of the ring.
    };
    Ring ring[most];
    int sides=0,end=0;
    void patch(Vec p,int j,float t,Hit& best) const {
        const auto &a=ring[j],&b=ring[j+1];
        const Vec q=p-blend(a.center,b.center,t);
        const float x=dot(q,blend(a.x,b.x,t)),z=dot(q,blend(a.z,b.z,t));
        // Sector of the rim. The turn changes sign once from left to right.
        auto side=[&](int k) {return (a.u[k]+(b.u[k]-a.u[k])*t)*z-(a.v[k]+(b.v[k]-a.v[k])*t)*x;};
        float last=side(0);
        int k=0;
        for(;k<sides;k++) {
            const float next=side(k+1==sides?0:k+1);
            if(last>=0 && next<0) break;
            last=next;
        }
        if(k==sides) return;
        const int m=k+1==sides?0:k+1;
        const Vec left=blend(a.rim[k],b.rim[k],t),right=blend(a.rim[m],b.rim[m],t);
        const Vec n=cross(right-left,(b.rim[k]-a.rim[k])+(b.rim[m]-a.rim[m]))*a.sign;
        const float length=std::sqrt(dot(n,n));
        if(length<1.e-4f) return;
        const float depth=-dot(p-left,n)/length;
        if(depth>best.depth) best={depth,n*(1/length),j+t};
    }
};
} // namespace paw::npr
