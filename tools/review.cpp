#include "svg.hpp"
#include "reel.hpp"
#include <iostream>

// Export the same Motion and scene used by the app, for review only.
// With --motion, emit one complete SVG per frame separated by NUL bytes.
using namespace paw;
int main(int argc,char** argv) {
    if(argc>1 && std::string(argv[1])=="--reel") {
        Reel reel;
        for(int i=0;i<Reel::frames;i++) {
            {
                Svg c(std::cout,1080,918);
                auto pose=reel.next();
                drawReel(c,reel,pose,2.7);
            }
            std::cout.put('\0');
        }
        return 0;
    }
    Motion m;
    if(argc>1 && std::string(argv[1])=="--motion") {
        for(int frame=0;frame<540;frame++) {
            if(frame==150) m.beckon({.16,-.86});
            if(frame==280) m.aim({-.45,-.4});
            if(frame==341) m.aim({.84,.15});
            if(frame==384) m.aim({-.6,-.4});
            if(frame==410) m.retreat();
            {
                Svg c(std::cout,640,544);
                c.out<<"<rect width='640' height='544' fill='#e3e5d6'/>";
                auto g=c.group({},0,1.6,1.6);
                scene(c,m.advance(1./60));
            }
            std::cout.put('\0');
        }
        return 0;
    }
    Svg c(std::cout,1680,476);
    c.out<<"<rect width='1680' height='476' fill='#e3e5d6'/>";
    m.advance(.01);
    for(int i=0;i<3;i++) {
        auto g=c.group({560.*i,0},0,1.4,1.4);
        if(i==1) m.beckon({.2,-.9});
        if(i==2) m.aim({-.36,-.44});
        for(int j=0;j<(i==1?70:i==2?108:0);j++) m.advance(1./60.);
        scene(c,m.state());
    }
}
