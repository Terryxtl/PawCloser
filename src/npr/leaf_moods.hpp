#pragma once
#include "leaf.hpp"

namespace paw::npr {
inline void Leaf::shy() {
    // Look away first. Peek back once before facing you again.
    float peek=carried(.46f,.53f,.62f,.74f);
    p.gazeX-=(.8f-1.3f*peek)*lead;p.gazeY+=(.38f-.60f*peek)*lead;
    p.nod+=(.27f-.07f*peek)*hold;p.yaw-=(.38f-.12f*peek)*hold;p.tilt+=.12f*late;
    for(auto& ear:p.ears) ear-=.9f*hold;
    eyes(.10f*hold*(1-peek));tail(0,.35f*late,0);
}
inline void Leaf::puff() {
    // A sudden start and a slow recovery.
    float start=window(0,.10f,.40f,1);
    p.fluff=start;p.squash-=.07f*start;p.lean-=9*start;p.nod-=.08f*start;p.arch+=.5f*start;
    for(auto& ear:p.ears) ear-=1.1f*start;
    p.attention+=start;raiseTail(p,.75f*start);
    p.balance+=1.6f*wave(14)*window(.10f,.16f,.30f,.44f);
}
inline void Leaf::rub() {
    // A slow figure of eight, cheek first.
    // Linger where the cheek presses on.
    auto press=[&](float delay) {float s=wave(1,delay);return s*(1.4f-.4f*s*s);};
    p.lean+=18*hold;p.tilt+=.40f*press(0)*hold;p.balance-=14*press(.05f)*hold;
    p.yaw+=.20f*wave(2,.12f)*hold;p.nod+=.08f*wave(2)*hold;
    for(auto& ear:p.ears) ear-=.7f*hold;
    eyes(window(.04f,.24f,.80f,1));
}
inline void Leaf::waitPet() {
    float glance=window(.40f,.52f,.62f,.76f);
    p.nod-=.17f*lead;p.tilt+=(.20f*carried(.06f,.28f,.48f,.64f)-.12f*glance)*hold;
    p.lean+=5*late;p.attention+=.6f*lead;tail(2,.28f*hold,0);
    eyes(.95f*window(.70f,.78f,.80f,.92f));
}
inline void Leaf::slack() {
    // Sag in two steps and catch the chin just before the desk.
    float first=window(.04f,.34f,.80f,1),second=std::pow(window(.42f,.68f,.70f,.76f),1.6f);
    p.nod+=.18f*first+.16f*second;p.lean-=8*first;p.tilt+=.12f*second;
    p.squash+=.07f*first+.03f*second;p.neck.y-=5*first+6*second;p.bend+=.06f*second;
    eyes(std::max(.55f*first,window(.40f,.58f,.72f,.80f)));
    for(auto& ear:p.ears) ear-=.6f*first;
}
inline void Leaf::resume() {
    // Shake off the pause, roll the shoulders and square up.
    float shake=window(.06f,.18f,.30f,.48f);
    p.yaw+=.16f*wave(6)*shake;p.tilt+=.08f*wave(6,.12f)*shake;p.lean+=12*hold;p.nod+=.16f*late;
    p.twist+=.14f*wave(1.5f,.35f)*window(.36f,.52f,.70f,.96f);
    p.paw[1].y+=22*window(.34f,.54f,.62f,.90f);p.articulation[1].pitch+=.35f*window(.34f,.54f,.62f,.90f);
    p.balance-=6*window(.30f,.50f,.62f,.94f);
}
} // namespace paw::npr
