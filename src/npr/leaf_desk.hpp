#pragma once
#include "leaf.hpp"

namespace paw::npr {
inline void Leaf::workDesk() {
    using B=Behavior;
    const float beat=.5f-.5f*wave(4,-.25f);
    // The arm is at its full length, so nothing may carry past the goal.
    const float hold=window(0,.28f,.72f,1);
    for(int i=0;i<2;i++) {
        bool mouse=action==B::MousePlay;
        if(action!=B::Type && (i==Bench::mouseHand)!=mouse) continue;
        Key key=scene.bench.board->like({3,i?3:9});
        Vec target=Bench::key(key,*scene.bench.board);
        float land=window(.22f,.32f,.68f,.78f);
        float strike=window(.32f,.38f,.62f,.68f)*(i?1-beat:beat);
        float drop=Bench::stroke*strike;
        if(mouse) {
            scene.grip=land;
            Vec slide=Vec{-6*wave(3),0,8*wave(1)}*window(.32f,.42f,.58f,.68f);
            scene.bench.mouse=Bench::mouseRest+slide;
            scene.bench.mouseYaw=MouseShape::swing*slide.x;
            target=MouseShape::contact(scene.bench);
            MouseShape::hold(p.articulation[i],scene.bench,land);
            p.balance-=18*hold;p.bend-=.12f*hold;p.twist-=.16f*hold;p.yaw-=.24f*hold;drop=0;
        } else {
            scene.bench.press[i]={key,drop};
            if(action==B::KeyPlay) p.tilt-=.39f*hold;
        }
        auto& foot=p.paw[i];
        foot=blend(foot,target,window(.10f,.30f,.70f,.90f));
        foot.y=12+34*window(0,.13f,.87f,1)-(34-target.y)*land-drop;
        p.articulation[i].support=target.y*land;
        p.articulation[i].travel=drop;
    }
}
inline void Leaf::trackMouse() {
    float x=float(scene.pointer.x),y=float(scene.pointer.y);
    p.gazeX+=(x-p.gazeX)*hold;
    p.gazeY+=(y-p.gazeY)*hold;
    p.yaw+=(.62f*x-p.yaw)*hold;
    p.nod+=(.26f*y-p.nod)*hold;
    p.lean+=8*hold;
}
} // namespace paw::npr
