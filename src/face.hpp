#pragma once
#include "drawing.hpp"

namespace paw {
inline void ear(Canvas& c,const Palette& p,double alert,double away) {
    // The root sits inside the skull. Only the tip swivels into the light.
    auto g=c.group({-55,-32},.155*alert);
    Points shell={{-19,24},{-27,-5},{-30,-55},{-18,-60},
        {-8,-65},{21,-40},{43,-20},{32,2},{3,21},{-19,24}};
    c.shape(shell,light({-18,-46},{52,76},p.ear.top,p.ear.bottom),p.edge,.45);
    c.path(shell,paper());
    double visible=std::clamp(1.6-3.4*away,0.,1.);
    if(visible<.01) return;
    auto inner=c.group({-8*(1-visible),0},0,visible,1);
    Points velvet={{-17,12},{-24,-11},{-25,-50},{-18,-52},
        {-10,-55},{7,-29},{17,-6},{2,3},{-7,10},{-17,12}};
    c.path(velvet,light({-15,-22},{33,43},0xd78c74,0xa35143));
    c.path(velvet,paper(1.25));
    c.path({{-21,-46},{-18,-57},{-11,-52},{-4,-41},
            {-12,-50},{-17,-55},{-21,-46}},wash(0xffab88,.5));
}
inline void eye(Canvas& c,const Palette& p,const Pose& s,double side,double width) {
    // The inner corner sits lower than the outer one. The eyelids travel over
    // a full-size pupil; even during a blink the catchlight stays on the lens.
    const double up=s.curiosity, b=s.blink, open=1-b;
    auto g=c.group({side*38+26*s.turn*s.turn*s.turn,24-4*up},0,-side*width,1+.09*up);
    double top=-19.7+26*b, bottom=18.7-12.4*b;
    Point outer{-19.6,-1+4*b},inner{16.7-1.6*up,12-7*b};
    Points aperture={outer,{-20,top+7*open},{-11,top-1.8*open},{-2,top},
        {11,top+open},{23,4+2*b},inner,{11,bottom+3.5*open},{-5,bottom},{-12,11-6*b},
        {-17,7-3*b},{-19,4},outer};
    c.path({outer,{-20,top+7*open},{-11,top-2*open},{-2,top},
            {10,top},{23,4+2*b},inner},wash(0x170f10,.85),1.9);
    if(open<.14) return;
    c.clipShape(aperture);
    c.oval({0,0},28,29,light({2,9},{32,32},p.iris.bottom,p.iris.top));
    c.oval({0,0},28,29,paper(.74));
    c.path({{-22,-5},{-17,-22},{7,-24},{16,-3},{8,-28},{-22,-28},{-22,-5}},
           wash(0x583017,.24));
    double attention=1-up;
    Point pupil{3.1+5.4*attention-6.4*side*s.gaze.x,1+8.6*s.gaze.y};
    {
        auto lens=c.group(pupil,.18*attention-.20*up-.09*side*s.gaze.x);
        c.oval({},7.6+1.2*up,12.4+up,Ink{0x241913,0x493425});
        c.oval({},7.6+1.2*up,12.4+up,paper(.55));
        c.oval({side*2.2,-6.8},2.05,2.47,0xfff5dc);
    }
    c.endShape();
}
inline void muzzle(Canvas& c,Coat coat,const Palette& p,const Pose& s) {
    double a=s.curiosity;
    auto nose=c.group({s.turn*29,42-12*a});
    auto cream=coat==Coat::Tuxedo?p.bib:coat==Coat::Seal?Ink{0x654238,0x49302c}:p.bib;
    {
        // Let the throat patch grow into view when the chin comes up.
        auto marking=c.group({},0,1+.16*a,1+.57*a);
        Points blaze={{-1,2},{-4,2},{-6,5},{-8,6},
            {-13,4},{-21,6},{-24,11},{-23,10},{-22,10},{-21,9},
            {-28,18},{-18,23},{-12,20},{-15,22},{-16,22},{-17,22},
            {-5,26},{11,24},{21,19},{18,19},{18,18},{18,18},
            {22,17},{22,14},{15,12},{9,10},{8,7},{5,4},{3,2},{1,2},{-1,2}};
        c.path(blaze,light({-6,6},{39,26},cream.top,cream.bottom));
        c.path(blaze,paper(.6));
        c.path({{-23,12},{-24,8},{-20,5},{-17,5},{-20,7},{-22,8},{-23,12}},cream.top);
    }
    double y=12+3*a;
    c.path({{0,3},{1,8},{.6,y-3},{1,y},{2,y+2},{5,y+3},{7,y+4+a*2},
            {2,y+1},{-1,y+2},{-7,y+5+a*2},{-4,y+3},{-2,y+2},{0,y},
            {.4,y-2},{0,8},{0,3}},0x452421);
    if(a>.01) c.path({{0,y},{2,y+2},{5,y+3+a},{6,y+4+a},
            {2,y+3+a*.5},{-2,y+3+a},{-6,y+4+a},{-4,y+3},{-1,y+1},{0,y}},
            wash(0x724035,a));
    c.path({{-6,.2},{-5,-1},{-2,-3},{0,-3.7},{2,-3},{5,-1},{6,.5},
            {3,3},{1,6},{0,7},{-2,5},{-5,3},{-6,.2}},cream.top);
    c.path({{-6.3,.3},{-3,-.4},{3,-.5},{6.3,.4},{6,2},{1.7,6},{.3,7},
            {-2,6},{-4,3},{-6.3,.3}},Ink{0xe78a72,0xb75b49});
    c.path({{-5,.5},{-4,0},{-1,-.2},{1,0},{-2,.3},{-3,.6},{-5,.5}},0xffc5a6);
}
inline void whiskers(Canvas& c,const Pose& s,double side) {
    if(side*s.turn>.78) return;
    auto g=c.group({side*56,41-7*s.curiosity},side*s.whisker,side,1);
    for(int i=0;i<2;i++) {
        auto row=c.group({0,i*7.5},i*.26,1-i*.12,1);
        // A light convex edge over fur and a dark tapered tip over wallpaper.
        c.path({{0,0},{11,-8},{31,-12},{43,-10},{34,-10},{17,-8},{0,0}},
               wash(0x523630,.9));
        c.path({{0,0},{9,-7},{27,-11},{38,-10.1},{24,-9},{14,-6},{0,0}},0xffedd3);
    }
}
inline void face(Canvas& c,Coat coat,const Pose& s,bool back=false) {
    auto p=palette(coat);
    double lean=headScale(s);
    double squash=.008*s.breath+.015*std::max(s.contact[0],s.contact[1]);
    auto head=c.group(s.head,s.tilt,lean*(1+squash*.46),lean*(1-squash));
    double turn=s.turn;
    for(int i:{-1,1}) {
        auto mirror=c.group({turn*7+turn*turn*8-i*std::abs(turn)*19,turn*turn*6},
                            0,-i*(1-.08*i*turn),1);
        ear(c,p,s.ear+i*s.tilt,back ? 1. : s.away);
    }
    Points skull={{-80,10},{-81,-29},{-42,-63},{-2,-64},
        {43,-67},{80,-28},{80,9},{80,43},{48,63},{16,65},
        {6,67},{-5,67},{-17,65},{-52,63},{-79,44},{-80,10}};
    Ink fur=light({-18,-37},{109,115},p.fur.top,p.fur.bottom);
    c.shape(skull,fur,p.edge,.52);
    for(double i:{-1.,1.}) {
        auto mirror=c.group({},0,i,1);
        c.path({{29,-55},{40,-54},{48,-50},{53,-46},{49,-47},{47,-47},{46,-47},
                {52,-45},{60,-39},{63,-34},{57,-39},{56,-39},{56,-39},
                {63,-32},{65,-30},{66,-26},{48,-39},{34,-43},{29,-55}},light({-18*i,-37},{109,115},p.fur.top,p.fur.bottom));
    }
    c.path(skull,paper());
    if(back) return;
    if(coat==Coat::Seal) {
        auto mask=c.group({turn*19,8},0,1-.18*std::abs(turn),.94);
        c.path({{-67,12},{-67,-15},{-41,-13},{-25,-27},{-5,-46},{7,-45},{24,-29},
                {42,-13},{67,-15},{67,12},{67,43},{27,60},{0,60},{-27,60},{-67,43},{-67,12}},
                Ink{0x906350,0x3e2926});
    }
    // The far eye disappears first. Roll the near eye and muzzle
    // around the skull instead of squeezing the entire face to a line.
    double profile=std::clamp((s.away-.15)/.35,0.,1.);
    if(profile>0) c.clipShape(skull);
    auto features=c.group({turn*43+57*profile*profile,0},0,1-.25*std::abs(turn),1);
    for(int side:{-1,1}) {
        double w=std::clamp(1.-side*turn*turn,0.,1.);
        if(w>.01) eye(c,p,s,side,w);
        whiskers(c,s,side);
    }
    muzzle(c,coat,p,s);
    if(profile>0) c.endShape();
}
} // namespace paw
