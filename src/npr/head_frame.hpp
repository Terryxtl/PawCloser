#pragma once
#include "model.hpp"
#include "breeds.hpp"
#include "skeleton.hpp"
#include "spine.hpp"

namespace paw::npr {
struct Pitch {
    float c,s;
    explicit Pitch(float angle):c(std::cos(angle)),s(std::sin(angle)){}
    Vec operator()(Vec p) const {return {p.x,c*p.y-s*p.z,s*p.y+c*p.z};}
};

// Carry of the skull. Leaves aim a grooming paw through the same map.
struct HeadFrame {
    float sway,bob;
    Vec origin;
    explicit HeadFrame(const Posture& pose):
        sway(pose.balance+pose.drive*2*std::sin(pose.phase*2*pi)),
        bob(pose.drive*3*std::cos(4*pi*pose.phase)+1.35f*pose.breath),
        neck(.10f*pose.head-.16f*pose.shoulder+.016f*bob+pose.nod),
        yawCos(std::cos(pose.yaw)),yawSin(std::sin(pose.yaw)),
        tiltCos(std::cos(pose.tilt)),tiltSin(std::sin(pose.tilt)) {
        float ext=pose.chest,raise=pose.shoulder;
        origin={.55f*sway,200-119*ext+100*raise+22*(ext-pose.head)+bob-54*pose.nod,21+79*ext-3*raise+pose.lean};
        origin=Spine(pose).point(origin,20)+pose.neck;
        // Roll around the neck so the cheeks travel with the top of the head.
        origin.x-=42*tiltSin;
    }
    Vec turn(Vec v) const {
        Vec q=neck(v);
        float x=tiltCos*q.x-tiltSin*q.y;
        return {yawCos*x+yawSin*q.z,tiltSin*q.x+tiltCos*q.y,yawCos*q.z-yawSin*x};
    }
    // Map a point of the skull in rest space.
    Vec point(Vec p) const {return origin+turn({.93f*p.x,.92f*(p.y-201),.80f*(p.z-21)});}
private:
    Pitch neck;
    float yawCos,yawSin,tiltCos,tiltSin;
};

// The ear root rotates about the head. The second joint flexes the outer
// rim about the already-rotated root, with a soft blend into the cranium.
struct Ears {
    Vec origin[2],mid[2];
    float c[2],s[2],tipC[2],tipS[2];
    static Vec roll(Vec p,Vec pivot,float cosine,float sine) {
        Vec d=p-pivot;
        return pivot+Vec{cosine*d.x-sine*d.y,sine*d.x+cosine*d.y,d.z};
    }
    Ears(const Posture& pose) {
        for(int i=0;i<2;i++) {
            float side=i?1.f:-1.f;
            float a=side*.21f*pose.ears[i];
            c[i]=std::cos(a);s[i]=std::sin(a);
            tipC[i]=std::cos(a*.52f);tipS[i]=std::sin(a*.52f);
            origin[i]={side*46,238,6};
            mid[i]=roll({side*59,270,0},origin[i],c[i],s[i]);
        }
    }
    Vec point(Vec p,int side,int row) const {
        auto weights=bones::pinna(side,row);
        Vec base=roll(p,origin[side],c[side],s[side]);
        Vec tip=roll(base,mid[side],tipC[side],tipS[side]);
        return p*weights.w[0]+base*weights.w[1]+tip*weights.w[2];
    }
};

// Breed features are offsets from the shared surface, in rest space.
inline Vec sculpt(Vec p,const Vertex& v,const Physique& shape) {
    if(v.paint==Ear) {
        float side=p.x<0?-1.f:1.f;
        float h=std::max(0.f,p.y-226)*shape.ear;
        return p+Vec{side*.30f*h,h,0};
    }
    if(shape.cheek) p.x*=1+shape.cheek*(1-ease((p.y-172)/80))*ease((p.y-126)/24);
    return p;
}
} // namespace paw::npr
