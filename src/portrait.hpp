#pragma once
#include "face.hpp"

namespace paw {
inline void pawTip(Canvas& c,const Palette& p,Point at,double angle,double scale,double weight=0) {
    // The toes splay under weight. The outside two end slightly higher.
    auto g=c.group(at,angle,scale*(1+.075*weight),scale*(1-.10*weight));
    Points glove={{-19.6,4},{-20,-9},{-11,-19},{.6,-19},
        {11,-19},{19,-10},{19.6,2},{20.4,9},{17,14},{12,14},
        {10,17.6},{3,18.8},{-1,16.8},{-7,18},{-12,17},{-15,13},
        {-18,12},{-19.7,8},{-19.6,4}};
    c.shape(glove,light({-5,-6},{29,30},p.mitten.top,p.mitten.bottom),p.edge,.62);
    c.path(glove,paper());
    c.path({{-4,-2},{-1,2},{.5,12},{-1,16.8},{-.9,10},{-2,3},{-4,-2}},p.toe);
    c.path({{8,-3},{12,2},{14.3,9},{12,14.3},{12,9},{10.7,2},{8,-3}},p.toe);
    c.path({{-17,8},{-15,15},{-8,18},{-1,16.8},{-9,20},{-16,15},{-17,8}},wash(0x8c6148,.36));
}
inline void body(Canvas& c,Coat coat,const Pose& s) {
    auto p=palette(coat);
    auto g=c.group(s.chest,0,1+.24*s.near,1+s.breath*.021);
    // Follow the longer hind leg through weight transfer without moving
    // the planted foot or stretching the shoulders.
    double reach=std::clamp(std::max(s.feet[0].y,s.feet[1].y)-s.chest.y-76.,0.,42.);
    double belly=74+.68*reach;
    Points pear={{-96,40},{-98,1},{-69,-11},{-53,-58},{-39,-85},{35,-86},{53,-60},
                 {66,-22},{95,2},{96,39},{97,72},{75,belly},{0,belly},
                 {-75,belly},{-96,73},{-96,40}};
    c.shape(pear,light({-54,-7},{124,101},p.fur.top,p.fur.bottom),p.edge,.52);
    c.path(pear,paper());
}
inline void collar(Canvas& c,Coat coat,const Pose& s) {
    auto p=palette(coat);
    auto g=c.group(s.chest,0,1+.24*s.near,1+s.breath*.021);
    auto bib=c.group({s.turn*25,10*s.near*s.near},0,(1-.57*std::abs(s.turn))*(1+.38*s.near),1+.72*s.near);
    // The bib wraps under the jaw. An off-centre point and small tufts break
    // the symmetry at the edge where the chest fur changes direction.
    Points bibShape={{-50,-59},{-45,-38},{-31,-22},{-16,-7},
            {-18,-11},{-18,-11},{-18,-11},{-11,-4},{-6,3},{-2,15},
            {1,6},{10,-2},{15,-10},{14,-7},{14,-6},{14,-6},
            {23,-13},{35,-26},{39,-35},{39,-32},{39,-32},{39,-32},
            {46,-41},{48,-53},{46,-60},{28,-63},{-25,-66},{-50,-59}};
    c.path(bibShape,Ink{p.bib.bottom,p.bib.top});
    c.path(bibShape,paper());
    double chin=(s.head.y-s.chest.y-10*s.near*s.near+65*headScale(s))/(1+.72*s.near);
    c.path(bibShape,shade({s.head.x-s.chest.x,chin-3},{69,23},.38,0x633d31));
}
inline void tail(Canvas& c,const Palette& p,const Pose& s) {
    auto root=c.group(s.chest+Point{-80+87*s.near,70-22*s.near},-.02);
    const Point bend{s.tail[1]*.65,s.tail[2]*.24};
    const Point tip{s.tail[4],s.tail[4]*.45};
    Points plume={{8,0},{-26,1},bend+Point{-72,-17},bend+Point{-79,-57},
        bend+Point{-85,-91},tip+Point{-66,-126},tip+Point{-42,-125},
        tip+Point{-21,-125},tip+Point{-16,-99},tip+Point{-32,-96},
        tip+Point{-48,-93},bend+Point{-54,-77},bend+Point{-48,-57},
        bend+Point{-43,-37},{-25,-17},{8,-13},{10,-6},{10,-3},{8,0}};
    c.shape(plume,light({-68,-70},{69,92},p.ear.top,p.ear.bottom),p.edge,.57);
    c.path(plume,paper());
    c.clipShape(plume);
    auto end=c.group(tip);
    Points white={{-69,-106},{-62,-118},{-53,-125},{-42,-125},
        {-21,-125},{-16,-99},{-32,-96},{-35,-96},{-36,-94},{-39,-94},
        {-37,-98},{-38,-100},{-44,-102},{-41,-103},{-41,-103},{-41,-103},
        {-44,-106},{-52,-106},{-55,-103},{-54,-106},{-54,-106},{-54,-106},
        {-58,-105},{-60,-104},{-61,-101},{-63,-103},{-63,-106},{-62,-110},
        {-66,-109},{-68,-107},{-69,-106}};
    c.path(white,light({-41,-117},{28,32},p.mitten.top,p.mitten.bottom));
    c.path(white,paper());
    c.endShape();
}
inline void foreleg(Canvas& c,const Palette& p,const Pose& s,int i) {
    const double side=2.*i-1;
    // Work in the shoulder's local space with +x pointing outwards.
    // The outside sweeps over the elbow, the inside folds towards the wrist.
    Point joint=s.chest+Point{side*(46+7*s.near),-50+10*s.near};
    auto basis=c.group(joint,0,side,1);
    Point w=s.hands[i]-joint; w.x*=side;
    double lifted=std::clamp((106-w.y)/41.,0.,1.)*(1-s.near);
    double reach=std::max(0.,w.x-15)*(1-s.near);
    double ex=22+lifted*12+reach*.8,ey=w.y*.59;
    Point out=w+Point{16,6},in=w+Point{-17,5};
    Points sleeve={{-6,-12},{10,4},{ex+2,ey-24},{ex,ey},
        {ex-1,ey+22},w+Point{24,6},out,
        w+Point{5,13},w+Point{-8,15},in,
        w+Point{-23,-19},{-17,36},{-18,18},
        {-16,1},{-12,-9},{-6,-12}};
    c.path(sleeve,light({ex-8,ey-5},{62,68},p.ear.top,p.ear.bottom));
    c.path(sleeve,paper());
    c.path({{5,2},{15,14},{ex,ey-20},{ex,ey},
            {ex,ey+20},w+Point{25,6},out,
            w+Point{26,6},{ex+1,ey+19},{ex+.8,ey},
            {ex,ey-19},{17,14},{5,2}},wash(0xcba089,.28));
    // Soft crease fades into the shoulder instead of tracing a detached joint.
    c.path(sleeve,shade(w+Point{-17.,-8.},{35,43},.33,0x120d10));
    c.path({w+Point{-16,-5},w+Point{-20,-26},{-6,ey-17},{7,ey-19},
            {-7,ey-19},w+Point{-22,-24},w+Point{-16,-5}},wash(0x170f11,.42));
}
inline void cat(Canvas& c,Coat coat,const Pose& s,bool back=false) {
    auto p=palette(coat);
    double floor=290+98*s.near;
    c.shadow({s.chest.x-15,floor},133,12,.31);
    c.shadow({s.chest.x-8,floor-1},98,6,.27);
    if(!back) tail(c,p,s);
    for(int i=0;i<2;i++) {
        double side=2.*i-1;
        Point hip=s.chest+Point{side*62,28};
        Point foot=s.feet[i]-hip;
        foot.x*=side;
        auto leg=c.group(hip,0,side,1);
        Points haunch={{-26,-3},{-8,-18},{17,-10},{23,6},
            {34,29},foot+Point{16,-22},foot+Point{15,-2},
            foot+Point{9,7},foot+Point{-9,7},foot+Point{-15,-1},
            foot+Point{-20,-23},{-31,39},{-26,-3}};
        c.path(haunch,light({8,10},{55,78},p.fur.top,p.fur.bottom));
        c.path(haunch,paper());
    }
    body(c,coat,s);
    for(int i=0;i<2;i++) {
        double side=2.*i-1;
        c.shadow(s.feet[i]+Point{0,13},24,7,.38);
        pawTip(c,p,s.feet[i],-.18*side,.86,.52);
        if(back) continue;
        c.shadow(s.hands[i]+Point{3,9},30,25,.51,0x120c0c);
        foreleg(c,p,s,i);
    }
    if(!back) collar(c,coat,s);
    if(back) {
        auto root=c.group({30,-10},0,1,1);
        tail(c,p,s);
    }
    face(c,coat,s,back);
}
inline void hands(Canvas& c,Coat coat,const Pose& s) {
    for(int i=0;i<2;i++) {
        auto h=s.hands[i];
        double side=i?1.:-1.;
        // Only the palm that has reached the edge takes weight. Keep
        // its rotation independent of the shoulders once it is planted.
        double load=std::clamp((s.near-(.85+.08*side))/.06,0.,1.);
        double weight=std::max(s.contact[i],load);
        double scale=1+.50*s.near;
        double roll=side*(.17-.13*weight)+.0025*(h.x-s.chest.x-side*44)*(1-load);
        c.shadow(h+Point{0,scale*16},scale*26,scale*8,.1+.37*weight);
        auto mirror=c.group(h,roll,-side,1);
        pawTip(c,palette(coat),{},0,scale,weight);
    }
}
} // namespace paw
