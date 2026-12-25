#pragma once
#include "leaf.hpp"

namespace paw::npr {
inline void Leaf::tailPlay() {
    // Notice the tip, follow it with the eyes and bat at it when it comes
    // round. The body turns so the near paw can reach.
    float pat[3]={window(.24f,.33f,.35f,.44f),window(.42f,.50f,.52f,.60f),window(.62f,.70f,.73f,.84f)};
    float hit=pat[0]+pat[1]+pat[2];
    for(int i=0;i<6;i++) {
        p.tail[i].sweep+=(.75f+.10f*i)*hold+.35f*wave(3,.05f*i)*late;
        p.tail[i].curl-=.16f*hold;
    }
    p.yaw-=(.55f+.05f*wave(3))*lead;p.twist-=.30f*late;p.bend-=.07f*late;
    // The paw and the head draw back before each blow.
    float cock=window(.17f,.24f,.25f,.33f)+window(.36f,.42f,.43f,.50f)+window(.54f,.62f,.63f,.70f);
    p.nod+=(.30f+.05f*hit-.05f*cock)*lead;p.tilt+=(.14f+.05f*cock)*lead;p.balance+=7*late;
    p.gazeX-=(.55f+.25f*wave(3,.02f))*lead;p.gazeY+=.50f*lead;p.attention+=.6f*lead;
    float up=window(.10f,.24f,.84f,.97f);
    p.paw[0]=blend(p.paw[0],{-66+7*pat[1],40-22*hit+7*cock,58-3*cock},up);
    p.articulation[0].pitch+=(.40f-.55f*hit)*up;
    for(auto& toe:p.articulation[0].toe) toe.curl+=(.34f-.40f*hit)*up;
    p.ears[0]+=.6f*lead;p.ears[1]+=.4f*lead;
}
inline void Leaf::tailPounce() {
    // Gather over the haunches, wiggle and drop both paws on the tail.
    float crouch=window(0,.20f,.36f,.46f),strike=window(.38f,.50f,.70f,.92f);
    for(int i=0;i<6;i++) {
        p.tail[i].sweep+=(.75f+.10f*i)*window(0,.22f,.80f,1);
        p.tail[i].curl-=.16f*hold;
    }
    p.squash+=.08f*crouch+.05f*window(.50f,.56f,.60f,.80f);p.lean+=10*strike-8*crouch;
    p.hipShift+=6*wave(8)*window(.10f,.18f,.30f,.40f);
    p.yaw-=.52f*lead;p.twist-=.32f*strike+.10f*crouch;p.bend-=.08f*strike;
    p.nod+=.30f*crouch+.30f*strike;p.gazeX-=.45f*lead;p.gazeY+=.45f*lead;
    p.attention+=lead;
    for(int i=0;i<2;i++) {
        float a=ease((t-.39f-.03f*i)/.13f)*ease((.93f-.05f*i-t)/.16f);
        p.paw[i]=blend(p.paw[i],i?Vec{18,12,57}:Vec{-52,12,55},a);
        p.paw[i].y+=(i?26:34)*4*a*(1-a);
    }
    for(auto& ear:p.ears) ear+=.5f*lead-.9f*crouch;
    eyes(.6f*window(.60f,.68f,.72f,.82f));
}
inline void Leaf::pounce() {
    // Sink, wiggle the rump, then release. Land soft and look up.
    float crouch=window(0,.20f,.38f,.48f),spring=window(.42f,.54f,.57f,.72f);
    float land=window(.66f,.75f,.78f,1);
    p.nod+=.24f*crouch-.26f*spring+.16f*land;
    p.squash+=.13f*crouch-.08f*spring+.11f*land;
    p.lean+=20*spring-12*crouch+7*land;p.shoulder+=.12f*spring;p.neck.y+=2*spring;
    p.hipShift+=7*wave(11)*window(.12f,.20f,.32f,.41f);
    p.bend+=.05f*wave(11,.15f)*window(.12f,.20f,.32f,.41f);
    tail(5,.34f*crouch,0);
    for(auto& ear:p.ears) ear+=.9f*spring-.8f*crouch-.4f*land;
    for(int i=0;i<2;i++) {
        float up=window(.42f+.015f*i,.54f,.56f,.70f+.02f*i);
        p.paw[i].y+=40*up;p.paw[i].z+=5*up;
        p.articulation[i].pitch-=.25f*up;
        for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.14f*(j-1.5f)*up;
    }
    p.attention+=std::max(crouch,spring);
    eyes(.7f*window(.68f,.74f,.76f,.86f));
}
} // namespace paw::npr
