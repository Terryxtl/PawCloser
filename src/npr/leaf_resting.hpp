#pragma once
#include "leaf.hpp"

namespace paw::npr {
inline void Leaf::breath() {
    // A sigh. Fill slowly, drop the shoulders and let the head sink.
    float in=window(0,.42f,.48f,.80f),out=window(.50f,.74f,.78f,1);
    p.breath+=2.6f*in-.8f*out;p.shoulder+=.045f*in-.015f*out;
    p.nod+=.07f*out-.06f*in;p.lean+=3*out;eyes(.45f*out);
}
inline void Leaf::sit() {
    // Shuffle the rump into place, drop the weight and sigh into it.
    float raise=window(0,.20f,.40f,.62f),drop=window(.50f,.64f,.68f,1);
    p.hip+=.09f*raise;p.lean+=9*raise-4*drop;p.squash+=.09f*drop-.03f*raise;
    p.hipShift+=8*wave(4)*window(.08f,.20f,.44f,.62f);
    p.bend+=.07f*wave(4,.08f)*window(.10f,.22f,.44f,.64f);
    p.nod+=.12f*drop-.05f*raise;eyes(.9f*window(.56f,.68f,.72f,.90f));
    for(int i=0;i<2;i++) p.paw[i].y+=9*std::max(0.f,(i?-1:1)*wave(2))*window(.10f,.22f,.42f,.52f);
    tail(2,.25f*hold,0);
}
inline void Leaf::loaf() {
    fold(1,0);
    // Fold one forepaw under the chest, then the other, and settle
    // the weight over them with a small shuffle.
    for(int i=0;i<2;i++) {
        float k=window(.09f*i,.20f+.09f*i,.80f+.08f*i,.90f+.08f*i);
        p.paw[i]=blend(p.paw[i],{i?20.f:-20.f,12,62},k);
        p.paw[i].y+=36*k*(1-k);
        p.articulation[i].yaw+=(i?-1:1)*.6f*k;
    }
    float loaf=window(.05f,.36f,.76f,1);
    p.gather=.20f*loaf;p.arch=.10f*loaf;p.neck=Vec{0,15,2}*loaf;
    p.hipShift+=5*wave(5)*window(.18f,.26f,.34f,.42f);
    p.breath+=.9f*wave(3)*loaf;
    // Doze off, catch the falling head and give in again.
    float nap=std::pow(window(.34f,.56f,.57f,.62f),1.6f),again=window(.63f,.76f,.84f,1);
    p.nod+=.20f*nap+.15f*again;p.neck.y-=7*(nap+again);p.tilt+=.09f*nap-.06f*again;
    eyes(.5f*loaf+.5f*std::max(nap,again));
    tail(0,.45f*loaf,.10f*loaf);
}
inline void Leaf::curled() {
    fold(1,0);
    // Tuck the paws, close the ring and rest the chin on the tail.
    float tuck=window(0,.20f,.86f,1),wind=window(0,.34f,.70f,1);
    p.coil=wind;
    for(int i=0;i<4;i++) {
        float side=i%2?1.f:-1.f;
        p.paw[i]=blend(p.paw[i],i<2?Vec{side*20,12,86}:Vec{side*24,11,-46},tuck);
        p.articulation[i].pitch+=.3f*tuck;
    }
    p.squash=.30f*wind;p.nod+=.16f*wind;p.neck.y-=5*wind;
    p.yaw-=.10f*wind;p.tilt-=.16f*wind;p.breath+=.9f*wave(3)*wind;
    for(auto& ear:p.ears) ear-=.5f*wind;
    eyes(window(.12f,.40f,.80f,1));
}
inline void Leaf::sprawl() {
    using B=Behavior;
    fold(1,0);
    bool belly=action==B::Roll;
    float over=belly?window(0,.40f,.60f,1):window(0,.28f,.72f,1);
    float roll=belly?2.75f:1.42f;
    // The body flops a little too far and rocks back.
    p.bodyRoll=-roll*(over+.05f*(belly?window(.34f,.42f,.43f,.55f):window(.22f,.30f,.31f,.42f)));
    // Loose legs hang out from the flank instead of standing on air.
    p.hip=.26f*over;p.shoulder=.24f*over;
    for(int i=0;i<4;i++) {
        float side=i%2?1.f:-1.f;
        auto& paw=p.paw[i];
        paw=blend(paw,i<2?Vec{side*22,12,60+side*8}:Vec{side*22,14-side*3,-70+side*12},over);
        p.articulation[i].pitch+=.40f*over;
        for(auto& toe:p.articulation[i].toe) toe.curl+=.35f*over;
    }
    p.tilt+=(belly?1.05f:.62f)*over;p.yaw-=.30f*over;
    // Once on its back it turns the face to the viewer.
    // The forepaws curl up on the chest to make room for it.
    if(belly) {
        float face=window(.28f,.45f,.57f,.74f);
        p.yaw+=.70f*face;
        for(int i=0;i<2;i++) {p.paw[i].z-=16*face;p.articulation[i].pitch+=.10f*face;}
    }p.nod+=.10f*over;
    p.breath+=.9f*wave(3)*over;
    eyes(belly?.55f*over:over);
    if(belly) {
        // Wriggle on the spine and bat at the air.
        float play=window(.34f,.46f,.56f,.68f);
        p.bend+=(.27f+.07f*vary(.08f,1))*wave(3)*play;p.yaw+=.22f*wave(3,.1f)*play;
        for(int i=0;i<2;i++) p.paw[i].z+=14*std::max(0.f,(i?1:-1)*wave(4,.03f*i))*play*(.8f+.3f*vary(.07f,2+i));
    }
}
inline void Leaf::stretch() {
    // Bow deep over the forepaws, hold, then come up slowly.
    fold(outing,0);
    float reach=window(.30f,.50f,.64f,.78f);
    p.hip+=.72f*window(.24f,.44f,.62f,.80f);p.lean+=13*hold+1.2f*wave(9)*reach;p.nod-=.17f*reach;
    for(auto& ear:p.ears) ear-=1.1f*reach;
    for(int i=0;i<2;i++) for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.13f*(j-1.5f)*reach;
    eyes(reach);tail(0,0,.34f*late);
}
inline void Leaf::knead() {
    // Push from the shoulder. The weight arrives after the paw and the
    // whole back rocks with it.
    for(int i=0;i<2;i++) {
        float k=window(0,.28f,.72f,1)*std::max(0.f,(i?1:-1)*std::sin(2*pi*(4*run+.035f*vary(.125f,1))))*(.82f+.24f*vary(.125f,2+i));
        // The paw that bears down opens its toes into the cushion.
        float push=window(0,.28f,.72f,1)*std::max(0.f,(i?-1:1)*wave(4));
        for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.10f*(j-1.5f)*push;
        p.paw[i].y+=24*k;p.paw[i].z-=5*k;p.articulation[i].pitch+=.42f*k;
        for(auto& toe:p.articulation[i].toe) toe.curl+=.48f*k;
    }
    p.balance-=7*wave(4,.07f)*hold;p.bend-=.07f*wave(4,.09f)*hold;
    p.twist+=.06f*wave(4,.05f)*hold;p.tilt+=.06f*wave(2,.1f)*hold;
    p.nod+=(.10f+(.04f+.02f*vary(.125f,4))*wave(8,.1f)+.04f*vary(.6f,5))*lead;p.neck.y-=4*lead;p.tilt+=.05f*vary(.8f,6)*lead;
    eyes(window(.06f,.26f,.74f,.95f)*(1-.5f*window(.44f,.50f,.54f,.62f)));tail(2,.22f*late,0);
    for(auto& ear:p.ears) ear-=.35f*late;
}
} // namespace paw::npr
