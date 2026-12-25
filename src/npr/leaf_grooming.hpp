#pragma once
#include "leaf.hpp"

namespace paw::npr {
inline void Leaf::yawn() {
    // Tuck the chin, stretch up into the yawn, then smack the lips.
    float tuck=window(0,.14f,.16f,.38f),open=window(.16f,.46f,.62f,.78f);
    float smack=window(.84f,.89f,.90f,.96f)+.7f*window(.92f,.955f,.96f,1);
    p.jaw=open+.26f*smack;
    // The tip of the tongue wets the lips.
    p.tongue=std::max(p.tongue,.42f*window(.835f,.88f,.90f,.95f));p.lick+=.5f*window(.86f,.90f,.91f,.95f);
    p.nod+=.13f*tuck-.34f*open+.09f*window(.74f,.87f,.90f,1);
    p.lean+=9*open-4*tuck;p.squash+=.05f*tuck-.055f*open;p.tilt+=.10f*open;
    // The stretch trembles at its peak.
    float shiver=window(.42f,.50f,.58f,.66f)*wave(27);
    p.nod+=.007f*shiver;p.tilt+=.006f*shiver;
    p.neck.y+=3*open;p.breath+=1.6f*open;
    for(auto& ear:p.ears) ear-=1.7f*open;
    for(int i=0;i<2;i++) for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.12f*(j-1.5f)*open;
    eyes(window(.12f,.34f,.72f,.96f));
}
inline void Leaf::lickPaw() {
    // Hold the paw below the chin and bring the tongue to it. Four long
    // strokes, a short look at the result, then two more.
    float raise=window(0,.17f,.85f,1);
    float first=window(.15f,.19f,.53f,.55f),second=window(.62f,.65f,.81f,.83f);
    float u=t<.58f?cycle((run-.15f)/.10f+.11f*vary(.10f,1)):cycle((t-.62f)/.105f);
    // During a long wash it stops now and then to look the paw over.
    float muse=ease((vary(.45f,2)-.30f)/.30f)*after(2);
    float size=.86f+.20f*vary(.10f,3);
    float stroke=size*lick(u,std::max(first,second)*(1-muse));
    float rest=std::max(window(.52f,.58f,.60f,.66f),.8f*muse);
    p.nod+=(.26f-.075f*stroke-.16f*rest)*lead;p.lean+=(4-2*stroke)*lead;
    p.neck.y-=(6-4*rest)*lead;p.squash+=.04f*late;p.tilt+=(.12f+.04f*stroke)*lead;p.yaw-=(.16f-.05f*vary(.23f,4))*lead;p.tilt+=.05f*vary(.31f,5)*lead;
    p.balance+=6*late;p.bend+=.05f*late;p.twist-=.06f*late;
    eyes(lead*(.92f-.55f*rest));
    carry(0,{{-10+2.5f*vary(.17f,6),126,114},{-.55f,-.30f,.85f},{.20f,1,.30f}},raise,{-.9f,-.7f,.1f});
    // Spread the toes to get at the fur between them.
    for(int j=0;j<4;j++) p.articulation[0].toe[j].splay+=.10f*(j-1.5f)*raise*(.5f+.5f*vary(.19f,7));
}
inline void Leaf::washFace() {
    // Wet the paw, then wipe from the brow to the muzzle three times. It
    // leaves the fur on the way back up.
    // In a long wash the paw goes back to the tongue every few wipes.
    float again=ease((vary(.62f,1)-.05f)/.55f)*after(1)*window(.30f,.42f,.70f,.84f);
    float raise=window(0,.15f,.84f,1),wet=std::max(1-ease((t-.29f)/.07f),again);
    float stroke=lick(again>0?cycle((run-.13f)/.0775f):cycle((t-.13f)/.09f),
                      std::max(window(.12f,.16f,.29f,.31f),ease((again-.7f)/.3f)));
    // Down is a firm drag, up a quick return. Some wipes stop short.
    float wash=window(.30f,.38f,.80f,.90f)*(1-again),turn=2*pi*((run-.36f)/.155f+.05f*vary(.155f,2));
    turn-=.28f*std::sin(turn);
    float low=wash*(.5f-.5f*std::cos(turn))*(.90f+.10f*vary(.155f,3)),away=wash*std::max(0.f,-std::sin(turn));
    p.tilt-=(.10f*lead+.17f*wash*(1-low));p.nod+=(.24f-.07f*stroke)*lead-.10f*wash*(1-low);
    p.yaw+=(.14f+.08f*low)*lead;p.balance-=7*late;p.neck.y-=4*lead;
    p.ears[1]-=.9f*wash*(1-low);eyes(window(.06f,.20f,.82f,.95f));
    // Each wipe starts somewhere else between the brow and the ear.
    float up=vary(.155f,4);
    Hold brow{{46+4*up,226+6*up,90-5*up},{.45f,.10f,1},{-.50f,.85f,-.1f}},cheek{{30,163,99},{.30f,-.25f,1},{-.75f,.62f,.1f}};
    auto wipe=merge(brow,cheek,low);
    wipe.sole=wipe.sole+Vec{9,0,17}*away;
    carry(1,merge(wipe,{{10,126,114},{.55f,-.30f,.85f},{-.20f,1,.30f}},wet),raise,{.9f,-.65f,.25f});
}
inline void Leaf::groom() {
    // Long licks up the shoulder, with the torso curving out to meet them.
    float stroke=(.88f+.20f*vary(.12f,1))*lick(cycle((run-.20f)/.12f+.10f*vary(.12f,2)),window(.18f,.23f,.78f,.81f),.72f);
    // Work along the shoulder instead of on one spot.
    float place=vary(.33f,3);
    p.yaw+=(.68f+.05f*place)*hold;p.nod+=(.34f-.09f*stroke+.025f*place)*hold;p.balance-=9*late;
    p.twist-=.16f*late;p.bend-=(.09f+.02f*stroke)*late;
    p.neck=p.neck+Vec{8,0,5}*hold;p.tilt-=(.10f-.05f*stroke)*hold;
    p.lean-=4*hold;eyes(lead);
    p.ears[1]-=.6f*lead;tail(1/.48f,.16f*late,0);
}
inline void Leaf::shake() {
    // The twist starts at the nose and runs out along the tail.
    float swing=window(.10f,.22f,.42f,.94f);
    p.nod+=.18f*window(0,.13f,.60f,.95f);eyes(window(.02f,.12f,.74f,.98f));
    p.yaw-=.42f*wave(5)*swing;p.tilt+=.30f*wave(5,.10f)*swing;
    p.twist-=.16f*wave(5,.16f)*swing;p.bend+=.05f*wave(5,.22f)*swing;
    p.balance+=7*wave(5,.20f)*swing;
    for(int i=0;i<2;i++) p.ears[i]+=(i?1.1f:-1.1f)*wave(5,.18f)*swing;
    tail(5,.40f*swing,0);
    // A last little flick of the ears once the head is still.
    p.ears[0]+=.8f*window(.86f,.90f,.91f,1);
}
inline void Leaf::scratch() {
    // Rub behind the cheek with the pad, leaning the head into it. Two bouts,
    // with a moment to enjoy the first.
    float bout=window(.14f,.24f,.42f,.48f)+window(.53f,.60f,.74f,.82f);
    float rub=.5f+.5f*std::sin(2*pi*(9*run+.12f*vary(.11f,1)))*bout*(.85f+.15f*vary(.11f,2));
    p.tilt+=(.30f+.05f*rub)*lead;p.nod+=.10f*lead;p.balance+=8*late;
    p.bend+=.08f*late;p.neck.x-=4*lead;p.yaw+=.10f*lead;
    p.tilt+=.05f*window(.44f,.51f,.54f,.62f);
    p.ears[0]-=(.8f+.6f*rub)*lead;p.ears[1]-=.5f*late;eyes(lead);
    Hold low{{-68,176,74},{-.75f,-.15f,.8f},{.15f,1,.1f}},high{{-64,206,72},{-.75f,.05f,.8f},{.25f,1,-.05f}};
    carry(0,merge(low,high,rub),window(0,.20f,.80f,1),{-.8f,-.7f,.3f});
}
} // namespace paw::npr
