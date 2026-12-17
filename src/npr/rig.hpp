#pragma once
#include "motion.hpp"

namespace paw::npr {
// Bind-space positions remain available for the coat shader. Only the
// deformed positions and normals are streamed to the second vertex slot.
struct SurfacePoint {Vec p,n;};
using Surface=std::vector<SurfacePoint>;

struct Pitch {
    float c,s;
    explicit Pitch(float angle):c(std::cos(angle)),s(std::sin(angle)){}
    Vec operator()(Vec p) const {return {p.x,c*p.y-s*p.z,s*p.y+c*p.z};}
};

// Each cross-section of the foreleg follows the shoulder, elbow and
// wrist with quadratic weights. The plane of the section turns with the arm.
struct Foreleg {
    Vec wrist,shoulder,elbow;
    Pitch tilt;
    Foreleg(float side,Vec paw,float bend,float lift,float sway)
      :wrist(paw+Vec{-side*(13-7*bend), -5+6*bend,-10+8*bend}),
       shoulder{side*(49-5*bend)+sway,145-65*bend+45*lift,30+5*bend},
       elbow((wrist+shoulder)*.5f+Vec{0,-27*bend,-30*bend}),
       tilt(.30805f-std::atan2(wrist.z-shoulder.z,shoulder.y-wrist.y)) {}
    Vec skin(Vec p,float side) const {
        float y=(p.y-79)/66,t=(y+1)*.5f;
        Vec center=blend(blend(wrist,elbow,t),blend(elbow,shoulder,t),t);
        Vec offset={p.x-side*(35+14*y),0,p.z-(51-21*y)};
        return center+tilt(offset);
    }
};

// Short, rounded lower leg links the haunch to the heel during extension.
struct Hindleg {
    Vec hip,heel;
    Pitch tilt;
    Hindleg(float side,Vec paw,float reach,float lift,float sway)
      :hip{side*(61-10*reach)-sway,49+47*lift,-4-74*reach},
       heel(paw+Vec{-side*10,-1,-12}),
       tilt(std::atan2(hip.z-heel.z,hip.y+12-heel.y)) {}
    Vec shin(Vec p,float side) const {
        float t=(p.y-6)/60;
        return blend(heel,hip+Vec{0,12,0},t)+tilt({p.x-side*70,0,p.z-8});
    }
};

inline void deform(const Mesh& mesh,const Posture& pose,Surface& out) {
    out.resize(mesh.vertices.size());
    float phase=pose.phase*2*pi;
    float sway=pose.drive*5*std::sin(phase);
    float bob=pose.drive*3*std::cos(2*phase)+1.35f*pose.breath;
    float ext=pose.chest,lift=pose.hip;
    float raise=std::min(lift,pose.head);
    Pitch spine(1.45f*ext),neck(.105f*pose.head-.16f*raise+.018f*bob);
    Vec skull={.55f*sway,201-96*pose.head+72*raise+bob,21+63*pose.head-9*raise};
    Vec torso={0,91-17*ext+66*ext*(1-ext)+40*lift+.4f*(bob+1.35f),-10-23*ext};
    Foreleg arms[]={{-1,pose.paw[0],ext,lift,sway},{1,pose.paw[1],ext,lift,sway}};
    Hindleg hind[]={{-1,pose.paw[2],pose.reach,lift,sway},{1,pose.paw[3],pose.reach,lift,sway}};
    // The curl unrolls behind the hip as it lowers. Delay the tip on each
    // step and keep the root inside the rump.
    Vec curl[43];
    Pitch unroll(.84f*pose.tail);
    for(int j=0;j<=42;j++){
        float t=j/42.f;
        float wave=std::sin(phase-3*t)*pose.drive;
        curl[j]={t*t*(-13*pose.tail+5*wave+6*pose.breath)-sway*(1-t),
                 -9*pose.tail+(1-.55f*t)*53*lift+t*t*6*wave,
                 -98*pose.tail+7*wave*t};
    }
    for(size_t i=0;i<out.size();++i) {
        auto b=mesh.bindings[i];
        auto& v=mesh.vertices[i];
        float side=b.side?1.f:-1.f;
        Vec p=v.p;
        switch(b.part){
        case Part::Skull:
            p=skull+neck(p-Vec{0,201,21});
            break;
        case Part::Torso:{
            Vec local=p-Vec{0,91,-10};
            local.x+=sway*local.y/91;
            local.y*=1+.24f*ext;
            p=torso+spine(local);
            break;
        }
        case Part::Arm: p=arms[b.side].skin(p,side); break;
        case Part::ForePaw: p=p+(pose.paw[b.side]-Vec{side*34,18,82}); break;
        case Part::Thigh:
            p=p+(hind[b.side].hip-Vec{side*61,49,-4});
            break;
        case Part::Shin: p=hind[b.side].shin(p,side); break;
        case Part::HindPaw: p=p+(pose.paw[2+b.side]-Vec{side*82,17,39}); break;
        case Part::Curl: p=unroll(p)+curl[int(v.u*42+.5f)];break;
        }
        out[i]={p,{}};
    }
    // Rebuild area-weighted normals for the bent sections and nonuniform
    // torso stretch. Reuse the immutable topology and the caller's storage.
    for(size_t j=0;j<mesh.indices.size();j+=3) {
        auto& a=out[mesh.indices[j]];
        auto& b=out[mesh.indices[j+1]];
        auto& c=out[mesh.indices[j+2]];
        Vec n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(auto& v:out) v.n=unit(v.n);
}
} // namespace paw::npr
