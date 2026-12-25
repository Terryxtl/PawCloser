#pragma once
#include "workbench.hpp"

namespace paw::npr {
// Drive the real controller on a repeating 20-second clock. Split frames
// crossing a cue so different presentation rates get identical inputs.
class Study {
    Workbench desk;
    double time=0;
    int cue=0;
public:
    Scene advance(double dt) {
        constexpr double times[]={1,2,3,10,20};
        double left=std::clamp(dt,0.,.1);
        if(time+left+1e-12>=times[cue]) {
            double part=times[cue]-time;
            desk.advance(part);
            left=std::max(0.,left-part);
            time=times[cue];
            switch(cue++) {
            case 0: desk.setTyping(false); break;
            case 1: desk.setTyping(true); break;
            case 2: desk.beckon({0,-.3}); break;
            case 3: desk.retreat(); break;
            case 4: time=0; cue=0; break;
            }
        }
        time+=left;
        return desk.advance(left);
    }
};
} // namespace paw::npr
