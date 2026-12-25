#pragma once
#include "leaf.hpp"

namespace paw::npr {
inline void Leaf::look() {
    // Glance, hold and glance back. The eyes arrive before the head.
    auto glance=[&](float u,float quick=1) {
        auto to=[&](float a,float b){return arrive((u-a)/((b-a)*quick));};
        return .9f*to(.06f,.19f)-1.75f*to(.40f,.57f)+.85f*to(.78f,.93f);
    };
    float turn=glance(t);
    // The eyes leap ahead and roll back as the head catches up with them.
    p.gazeX+=1.05f*glance(t+.03f,.35f)-.62f*turn;p.yaw+=.70f*turn;p.tilt-=.10f*turn;
    p.twist+=.20f*glance(t-.05f);p.balance+=5*glance(t-.06f);p.neck.y+=3*std::abs(turn);
    p.ears[0]+=.35f*std::abs(turn);p.ears[1]+=.35f*std::abs(turn);
    eyes(.9f*window(.40f,.46f,.47f,.55f));
}
inline void Leaf::sniff() {
    // Work from one side to the other.
    auto glide=[](float u) {return (ease((u-.10f)/.18f)-2*ease((u-.44f)/.16f)+ease((u-.80f)/.15f));};
    float whiff=(.35f*std::max(0.f,wave(7))+.45f*std::max(0.f,wave(14)))*(1+.4f*vary(.07f,1))*(window(.14f,.22f,.40f,.50f)+window(.54f,.60f,.72f,.80f));
    p.lean+=17*hold+4*whiff;p.nod+=.20f*lead-.07f*whiff;p.squash+=.04f*hold;
    p.yaw+=.22f*glide(t);p.twist+=.08f*glide(t-.04f);p.tilt+=.08f*late;
    for(auto& ear:p.ears) ear+=.35f*lead;
}
inline void Leaf::explore() {
    using B=Behavior;
    fold(outing,action==B::Crawl?.23f:.67f);
    // Turn to one thing after another and take a moment over each. A cat
    // that sweeps its head about evenly looks like a lamp.
    auto to=[&](float a,float b,float u) {return arrive((u-a)/(b-a));};
    auto scan=[&](float u,float quick=1) {
        return .38f*to(.12f,.12f+.09f*quick,u)-.20f*to(.31f,.31f+.06f*quick,u)-.80f*to(.45f,.45f+.11f*quick,u)
               +.25f*to(.66f,.66f+.06f*quick,u)+.37f*to(.80f,.80f+.11f*quick,u);
    };
    float turn=scan(t);
    p.yaw+=.80f*turn;p.gazeX+=1.1f*scan(t+.012f,.35f)-.5f*turn;
    p.twist+=.12f*scan(t-.03f);p.tilt-=.08f*turn;
    // A closer look at the floor between two of them.
    float down=carried(.37f,.42f,.445f,.50f)+.8f*carried(.70f,.75f,.77f,.83f);
    p.nod+=.10f*lead+.10f*down;p.gazeY+=.3f*down;
    for(int i=0;i<2;i++) p.ears[i]+=.5f*carried(.28f+.03f*i,.33f+.03f*i,.38f,.46f)+.4f*carried(.63f,.67f,.71f,.80f);
    eyes(.9f*window(.455f,.475f,.480f,.505f));
    tail(3,.20f*hold,0);
    // Shift from foot to foot in the order of a walk, one paw at a time.
    for(int i=0;i<4;i++) {
        constexpr float order[]={.25f,.75f,0,.5f};
        float u=cycle(4*t-order[i]-.4f),beat=ease(u/.34f);
        float swing=4*beat*(1-beat)*window(.35f,.42f,.58f,.65f);
        p.paw[i].y+=13*swing;
        p.paw[i].z+=9*swing*(1-2*beat);
        p.articulation[i].pitch+=.35f*swing*(1-beat);
        for(auto& toe:p.articulation[i].toe) toe.curl+=.3f*swing*(1-beat);
        // The weight leaves a foot before it lifts.
        if(i<2) p.balance+=(i?-4:4)*swing;
        else p.hipShift+=(i==3?-4:4)*swing;
    }
}
inline void Leaf::curious() {
    // One curious tilt, then a smaller one to double-check. The shoulders
    // lean a little the other way.
    float first=carried(.03f,.20f,.46f,.62f),second=carried(.52f,.68f,.80f,.98f);
    p.tilt+=.50f*first-.32f*second;p.nod-=.05f*lead;
    p.bend+=.07f*window(.08f,.28f,.48f,.68f)-.05f*window(.58f,.74f,.82f,1);
    p.neck.x+=5*first-3*second;p.yaw+=.10f*first-.08f*second;
    p.ears[0]+=.7f*first-.3f*second;p.ears[1]+=.7f*second-.3f*first;p.attention+=.8f*lead;
    eyes(window(.44f,.50f,.51f,.58f));
}
} // namespace paw::npr
