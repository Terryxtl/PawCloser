#pragma once
#include "../src/motion.hpp"

namespace paw {
// A continuous performance driven only by the same public inputs as the
// desktop host. No pose overrides, cuts, or changes to the simulation clock.
template<class Controller>
struct Performance {
    static constexpr int fps=60, frames=25*fps;
    Controller cat;
    int frame=0;
    Point window{};
    auto next() {
        double t=double(frame)/fps;
        switch(frame) {
            case 138: cat.setTyping(false); break;
            case 264: cat.setTyping(true); break;
            case 360: cat.beckon({.18,-.84}); break;
            case 934: cat.beckon({-.62,-.52}); break;
            case 1048: cat.retreat(); break;
            case 1088: cat.beckon({.72,-.24}); break;
            // Drag begins: the host cancels the call and moves the HWND.
            case 1284: cat.retreat(); break;
        }
        if(t>=8.35 && t<12) {
            double x=.18-1.08*ramp(t,8.35,9.02)+1.78*ramp(t,9.38,10.35)
                          -1.13*ramp(t,10.68,11.62);
            double y=-.84+1.12*ramp(t,8.35,9.16)-.85*ramp(t,9.4,10.42)
                          +1.12*ramp(t,10.63,11.74);
            cat.aim({x,y});
        }
        // Continue tracking while the longer 3D walk is at the ledge.
        if(t>=12 && t<14)
            cat.aim({-.25+1.1*ramp(t,12,12.7)-1.55*ramp(t,12.9,13.9),.55-.9*ramp(t,12,13)});
        if(t>=19.45 && t<21.4)
            cat.aim({.72-1.38*ramp(t,19.45,20.2)+.71*ramp(t,20.38,21.24),
                     -.24-.52*ramp(t,19.45,20.2)+.96*ramp(t,20.38,21.24)});
        window={-14*ramp(t,21.4,21.8)+35*ramp(t,21.8,22.47)-21*ramp(t,22.47,23.08),
                -6*ramp(t,21.4,21.8)+10*ramp(t,21.8,22.47)-4*ramp(t,22.47,23.08)};
        ++frame;
        return cat.advance(1./fps);
    }
};
using Reel=Performance<Motion>;
inline void drawReel(Canvas& canvas,const Reel& reel,const Pose& pose,double scale) {
    auto move=canvas.group(reel.window*scale,0,scale,scale);
    canvas.clipBottom(340);
    scene(canvas,pose);
    canvas.endClip();
}
}
