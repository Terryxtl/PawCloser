#pragma once
#include "drawing.hpp"

namespace paw {
inline void ear(Canvas& c,const Palette& p,double lift,bool back) {
    auto g=c.group({-53,-34},lift*.12);
    c.shape({{-26,16},{-35,-14},{-37,-67},{-22,-69},{-11,-73},{24,-37},{35,-19},
             {12,-17},{-11,-2},{-26,16}},p.ear,p.edge);
    if(back) return;
    c.path({{-24,4},{-30,-18},{-30,-60},{-22,-60},{-12,-64},{7,-35},{14,-21},
            {1,-24},{-15,-10},{-24,4}},Ink{0xd48b76,0xa0514a});
    c.path({{-25,1},{-20,-10},{-14,-17},{-2,-18},{-9,-15},{-10,-14},{-12,-10},
            {-7,-13},{0,-14},{6,-13},{-8,-5},{-19,1},{-25,1}},p.ear);
}
inline void eye(Canvas& c,const Palette& p,const Pose& s,double side,double width) {
    auto g=c.group({side*40+28*s.turn*s.turn*s.turn,24},-.24*side,width,1);
    double open=1-s.blink;
    c.path({{-23,2},{-15,11},{13,11},{23,-1}},0x20181b,2.5);
    if(open<.015) return;
    auto lid=c.group({0,6*(1-open)},0,1,open);
    c.oval({0,-1},23,23.4,0x21191a);
    c.oval({0,0},21.8,22.1,0xffdf9f);
    c.oval({0,-.6},21.5,21.9,p.iris);
    Point iris={s.gaze.x*8-side*(3-1.8*s.curiosity),s.gaze.y*5+1};
    double dilation=9.0+2*s.curiosity;
    iris.x=std::clamp(iris.x,-9.,9.);
    iris.y=std::clamp(iris.y,-4.,5.);
    c.oval(iris,dilation,14+s.curiosity,Ink{0x211719,0x433024});
    c.oval(iris+Point{-3,-8},2.65,3.05,0xfff6d9);
    c.oval(iris+Point{2,-5},.95,1.05,0xffe6b9);
}
inline void face(Canvas& c,Coat coat,const Pose& s,bool back=false) {
    auto p=palette(coat);
    auto head=c.group(s.head,s.tilt,1+s.near*.52,1+s.near*.52);
    double turn=s.turn;
    for(int i:{-1,1}) {
        auto mirror=c.group({turn*6+turn*turn*9-i*std::abs(turn)*26,turn*turn*6},0,-i*(1-.08*i*turn),1);
        ear(c,p,s.ear+i*s.tilt,back);
    }
    c.shape({{-87,7},{-87,-40},{-49,-69},{0,-69},{49,-69},{87,-40},{87,7},
             {87,48},{49,72},{0,72},{-49,72},{-87,48},{-87,7}},p.fur,p.edge,1.25);
    if(back) return;
    if(coat==Coat::Seal) {
        auto mask=c.group({turn*19,10},0,1-.18*std::abs(turn),1);
        c.path({{-67,12},{-67,-15},{-41,-13},{-25,-27},{-5,-46},{7,-45},{24,-29},
                {42,-13},{67,-15},{67,12},{67,43},{27,60},{0,60},{-27,60},{-67,43},{-67,12}},
                Ink{0x906350,0x3e2926});
    }
    auto features=c.group({turn*46,-s.curiosity*5},0,1-.25*std::abs(turn),1);
    for(int side:{-1,1}) {
        double w=std::clamp(1.-side*turn*turn,0.,1.);
        if(w>.01) eye(c,p,s,side,w);
    }
    auto muzzle=c.group({turn*33,46});
    Ink patch=coat==Coat::Tuxedo?p.bib:coat==Coat::Seal?Ink{0x694339,0x49302c}:p.bib;
    c.path({{0,-1},{-6,-2},{-6,9},{-11,8},{-24,5},{-30,19},{-20,22},
            {-15,24},{-10,22},{-7,20},{-8,23},{-10,24},{-13,25},
            {3,30},{26,24},{25,18},{24,12},{9,11},{6,4},{4,0},{2,-2},{0,-1}},patch);
    c.path({{-6,18},{-3,16},{0,14},{0,7},{1,14},{4,16},{6,18}},0x382021,1.1);
    c.path({{-7,0},{-5,-4},{5,-4},{7,0},{7,2},{2,7},{0,7},{-2,7},{-7,2},{-7,0}},
           Ink{0xf1a188,0xb55747});
    c.line({-4,-1},{-1,-1.7},1.25,0xffd7b0);
    for(int i:{-1,1}) {
        auto whiskers=c.group({i*58.,1},s.whisker*i,i,1);
        if(i*turn>.78) continue;
        for(double y:{0.,10.}) {
            Points curve={{0,y},{17,y-6},{34,y-12+y*.6},{49,y-8+y}};
            c.path(curve,0x624537,2);
            c.path(curve,0xffeace,1.18);
        }
    }
}
inline void pawTip(Canvas& c,const Palette& p,Point at,double angle,double scale) {
    auto g=c.group(at,angle,scale,scale);
    c.shape({{-21,2},{-21,-11},{-9,-21},{2,-20},{16,-19},{22,-7},{21,4},
             {21,11},{16,16},{11,15},{9,20},{1,20},{-3,17},
             {-11,20},{-15,16},{-16,13},{-20,13},{-22,8},{-21,2}},p.mitten,p.edge,1.2);
    c.path({{-3,17},{-6,12},{-5,6},{-4,3}},p.toe,1.15);
    c.path({{11,15},{13,11},{12,7},{11,4}},p.toe,1.15);
}
inline Point elbow(Point a,Point b,double side) {
    Point d=b-a;
    double n=length(d);
    if(n<.01) return a+Point{side*30,0};
    double bend=std::sqrt(std::max(0.,46*46-n*n*.25));
    return mix(a,b,.5)+Point{d.y,-d.x}*(side*std::min(30.,bend)/n);
}
inline void body(Canvas& c,Coat coat,const Pose& s,bool back=false) {
    auto p=palette(coat);
    auto g=c.group(s.chest,0,1+.4*s.near,1+s.breath*.028);
    c.shape({{-103,42},{-103,1},{-72,-7},{-56,-62},{-37,-85},{39,-85},{56,-62},
             {72,-7},{103,1},{103,42},{103,77},{65,74},{0,74},
             {-65,74},{-103,77},{-103,42}},p.fur,p.edge);
    if(back) return;
    auto bib=c.group({s.turn*44,0},0,1-.57*std::abs(s.turn),1);
    c.path({{-51,-50},{-43,-11},{-14,-6},{0,17},{-1,14},{-1,12},{-2,9},
            {2,14},{3,16},{3,19},{9,-3},{49,-12},{51,-50},
            {26,-59},{-22,-59},{-51,-50}},p.bib);
    c.oval({0,-37},48,13,Ink{0x402d2b,0x402d2b,.16});
}
inline void tail(Canvas& c,const Palette& p,const Pose& s) {
    std::array<Point,6> t={Point{0,0},{-46,-9},{-71,-42},{-72,-81},{-57,-105},{-43,-107}};
    for(int i=1;i<=5;i++) t[i]=t[i]+Point{s.tail[i-1],s.tail[i-1]*.35};
    auto g=c.group(s.chest+Point{-75+63*s.near,59+18*s.near},-.09);
    Points curve={t[0],t[1],t[2],mix(t[2],t[3],.4),t[3],t[4],t[5]};
    c.path(curve,p.edge,34);
    c.path(curve,p.ear,31);
    c.path({t[5],t[5],t[4],mix(t[4],t[3],.22)},p.mitten.top,30);
}
inline void cat(Canvas& c,Coat coat,const Pose& s,bool back=false) {
    auto p=palette(coat);
    c.oval({s.chest.x,291+98*s.near},123,9,Ink{0x301615,0x301615,.17});
    if(!back) tail(c,p,s);
    // Hind legs join the planted foot to a moving hip behind the belly.
    for(int i=0;i<2;i++) {
        double side=2.*i-1;
        Point hip=s.chest+Point{side*68,29};
        Point ankle=s.feet[i]-Point{0,7};
        c.line(hip,ankle,38,p.edge);
        c.line(hip,ankle,36,p.fur);
    }
    body(c,coat,s,back);
    for(int i=0;i<2;i++) {
        double side=2.*i-1;
        pawTip(c,p,s.feet[i],.12*side,.93);
        if(back) continue;
        Point a=s.chest+Point{side*(61+s.near*18),-38+28*s.near};
        Point b=s.hands[i], e=elbow(a,b,side);
        Points arm={a,mix(a,e,.92),mix(b,e,.92),b};
        c.path(arm,p.edge,42);
        c.path(arm,p.ear,40);
    }
    if(back) tail(c,p,s);
    face(c,coat,s,back);
}
inline void hands(Canvas& c,Coat coat,const Pose& s) {
    for(int i=0;i<2;i++) {
        auto h=s.hands[i];
        c.oval(h+Point{0,16+9*s.near},20+12*s.near,5,Ink{0x35191b,0x35191b,.22});
        pawTip(c,palette(coat),h,(i?1:-1)*.17,1+.59*s.near);
    }
}
} // namespace paw
