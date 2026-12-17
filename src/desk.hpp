#pragma once
#include "portrait.hpp"

namespace paw {
inline Point keyPosition(int row,int col) {
    return {200.+(col-5)*(15.+row*.65),274.+row*10.};
}
inline void desk(Canvas& c,const Pose& s) {
    c.oval({202,313},112,9,Ink{0x271516,0x271516,.19});
    c.shape({{101,311},{101,306},{111,278},{115,271},{125,269},{275,269},{285,271},
             {289,278},{299,306},{299,311},{299,318},{101,318},{101,311}},
            Ink{0xffe6c7,0xc79972});
    c.path({{106,306},{106,302},{114,277},{118,273},{159,271},{241,271},{282,273},
            {286,277},{294,302},{294,306},{272,308},{128,308},{106,306}},0x89644c);
    for(int row=0;row<4;row++) for(int k=0;k<11;k++) {
        if(row==3 && k>2 && k<8 && k!=5) continue;
        Point at=keyPosition(row,k);
        double w=(15+row*.65)*(row==3 && k==5?5:1)*.46;
        double depth=0;
        for(int i=0;i<2;i++)
            if(std::abs(s.hands[i].x-at.x)<w+1 && std::abs(s.hands[i].y+15-at.y)<6)
                depth=std::max(depth,s.contact[i]);
        auto key=c.group(at+Point{0,depth*3},0,w,1);
        bool esc=k==0 && row==0;
        c.path({{-1,3},{-1,0},{-.9,-6},{-.8,-6},{-.5,-6},{.5,-6},{.8,-6},
                {.9,-6},{1,0},{1,3},{1,4},{-1,4},{-1,3}},esc?0xb64c1b:0xc89e76);
        c.path({{-.96,-1},{-.96,-2},{-.9,-6},{-.8,-6},{-.6,-7},{.6,-7},{.8,-6},
                {.9,-6},{.96,-2},{.96,-1},{.92,0},{-.92,0},{-.96,-1}},
                esc||depth>.1?0xff933e:0xffedce);
    }
    c.oval({329,301},28,6,Ink{0x321d21,0x321d21,.21});
    c.shape({{304,282},{294,253},{325,250},{339,268},{358,291},{356,301},{336,301},
             {315,301},{310,298},{304,282}},Ink{0xfff2d9,0xe6c39b});
    c.path({{310,263},{320,266},{329,281},{333,300}},0x967359,1);
}
inline void scene(Canvas& c,const Pose& s,Coat coat=Coat::Tuxedo) {
    double y=317+(1-s.near)*72;
    c.clipBottom(std::min(340.,y));
    cat(c,coat,s);
    c.endClip();
    if(s.near<.98) {
        auto move=c.group({0,86*s.near});
        desk(c,s);
    }
    if(y<340) {
        c.line({20,y},{380,y},2,outline);
    }
    hands(c,coat,s);
}
} // namespace paw
