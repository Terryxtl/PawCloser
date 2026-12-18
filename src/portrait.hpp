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
    const double walk=s.walking;
    double width=1+.24*s.near*(1-walk);
    auto g=c.group(s.chest,0,width,1+s.breath*.021);
    // Follow the longer hind leg through weight transfer without moving
    // the planted foot or stretching the shoulders.
    double reach=std::clamp(std::max(s.feet[0].y,s.feet[1].y)-s.chest.y-76.,0.,42.);
    double belly=74+.68*reach;
    // Open the seated silhouette along the projected spine. Keep the
    // croup over the rear legs and the brisket behind the forelegs.
    double side=s.profile();
    auto rump=[&](Point rest,Point offset) { return mix(rest,offset,walk)+s.spine; };
    Points pear={rump({-96,40},{-54,4}),rump({-98,1},{-54,-41}),
                 rump({-69,-11},{-18,-64}),rump({-53,-58},{20,-61}),
                 mix({-39,-85},{-48,-77},walk),mix({35,-86},{34,-70},walk),
                 mix({53,-60},{50,-28},walk),mix({66,-22},{62,4},walk),
                 mix({95,2},{44,33},walk),mix({96,39},{18,37},walk),
                 mix({97,72},{-2,41},walk),mix({75,belly},{-20,20},walk),
                 rump({0,belly},{39,39}),rump({-75,belly},{-8,44}),
                 rump({-96,73},{-54,50}),rump({-96,40},{-54,4})};
    // In an end view the trunk narrows into the leg roots. Follow the
    // hips on the return pass and leave the full side profile at mid-turn.
    Point center=s.spine*s.away;
    double rx=49+5*s.away,ry=58+6*s.away;
    double hem=32+5*s.away;
    Points round={{-rx,0},{-rx,-39},{-.68*rx,-ry},{-18,-ry},
        {-9,-ry-2},{9,-ry-2},{18,-ry},{.68*rx,-ry},{rx,-39},{rx,0},
        {rx,31},{hem,46},{0,46},{-hem,46},{-rx,31},{-rx,0}};
    auto knot=[&](int i) { return mix(pear.begin()[i],center+round.begin()[i],walk*(1-side)); };
    Points contour={knot(0),knot(1),knot(2),knot(3),knot(4),knot(5),knot(6),knot(7),
                    knot(8),knot(9),knot(10),knot(11),knot(12),knot(13),knot(14),knot(15)};
    c.shape(contour,light({-54,-7},{124,101},p.fur.top,p.fur.bottom),p.edge,.52);
    c.path(contour,paper());
}
inline void collar(Canvas& c,Coat coat,const Pose& s) {
    auto p=palette(coat);
    auto g=c.group(s.chest,0,1+.24*s.near*(1-s.walking),1+s.breath*.021);
    double drop=10*s.near*s.near+14*s.walking-32*s.away;
    auto bib=c.group({s.turn*25+10*s.profile(),drop},0,
                     (1-.57*std::abs(s.turn))*(1+.38*s.near),1+.72*s.near);
    // The bib wraps under the jaw. An off-centre point and small tufts break
    // the symmetry at the edge where the chest fur changes direction.
    Points bibShape={{-50,-59},{-45,-38},{-31,-22},{-16,-7},
            {-18,-11},{-18,-11},{-18,-11},{-11,-4},{-6,3},{-2,15},
            {1,6},{10,-2},{15,-10},{14,-7},{14,-6},{14,-6},
            {23,-13},{35,-26},{39,-35},{39,-32},{39,-32},{39,-32},
            {46,-41},{48,-53},{46,-60},{28,-63},{-25,-66},{-50,-59}};
    c.path(bibShape,Ink{p.bib.bottom,p.bib.top});
    c.path(bibShape,paper());
    double chin=(s.head.y-s.chest.y-drop+65*headScale(s))/(1+.72*s.near);
    c.path(bibShape,shade({s.head.x-s.chest.x,chin-3},{69,23},.38,0x633d31));
}
inline void tail(Canvas& c,const Palette& p,const Pose& s) {
    Point base=mix({-80+87*s.near,70-22*s.near},{-37+38*s.away-9*s.profile(),2},s.walking);
    auto root=c.group(s.chest+s.spine+base,-.02+.21*s.profile()-.22*s.away,1-.14*s.walking,1);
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
// Foreshorten the same limb and mitten together. Undo the scale on
// the local wrist vector so the planted pad stays on its footprint.
inline double limbWidth(const Pose& s) {
    return 1-.16*s.walking*(1-s.profile());
}
inline void foreleg(Canvas& c,const Palette& p,const Pose& s,int i) {
    const double side=2.*i-1;
    // Work in the shoulder's local space with +x pointing outwards.
    // The outside sweeps over the elbow, the inside folds towards the wrist.
    Point joint=s.chest+mix({side*(46+7*s.near),-50+10*s.near},
                            {side*(20+9*s.profile()),-8},s.walking);
    double width=limbWidth(s);
    auto basis=c.group(joint,0,side*width,1);
    Point w=s.hands[i]-joint; w.x*=side/width;
    double lifted=std::clamp((106-w.y)/41.,0.,1.)*(1-s.near);
    double reach=std::max(0.,w.x-15)*(1-s.near);
    double ex=22+lifted*12+reach*.8,ey=w.y*.59;
    ex+=(16+3*s.profile()+.55*w.x-side*s.profile()*(9+9*(1-s.foreLoad[i]))-ex)*s.walking;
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
inline void hands(Canvas& c,Coat coat,const Pose& s);
inline void cat(Canvas& c,Coat coat,const Pose& s,bool back=false) {
    auto p=palette(coat);
    double walk=s.walking;
    double floor=290+98*s.near;
    Point shadow=mix({s.chest.x-15,floor},{s.chest.x+s.spine.x*.5,s.chest.y+97},walk);
    c.shadow(shadow,133,12+19*walk,.31-.13*walk);
    c.shadow(shadow+Point{7,-1},98,6,.27*(1-walk));
    bool returning=s.away>=.5;
    if(returning) {
        face(c,coat,s,true);
        for(int i=0;i<2;i++) foreleg(c,p,s,i);
        hands(c,coat,s);
    } else if(!back) tail(c,p,s);
    double width=limbWidth(s);
    auto rearPaw=[&](int i) {
        c.shadow(s.feet[i]+Point{0,13},24,7,.12+.50*s.hindLoad[i]);
        auto pad=c.group(s.feet[i],(i?-.18:.18)*(1-walk),width,1);
        pawTip(c,p,{},0,.86,s.hindLoad[i]);
    };
    // Once the belly clears the seated paws, the hind legs pass behind
    // the torso as the cat turns and reaches for the screen.
    bool behind=walk>.33 || s.near>.5;
    for(int i=0;i<2;i++) {
        double side=2.*i-1;
        Point hip=s.chest+s.spine+Point{side*(62-(39-3*s.profile())*s.walking),28-26*s.walking};
        Point foot=s.feet[i]-hip;
        foot.x*=side/width;
        auto leg=c.group(hip,0,side*width,1);
        // A rear ankle breaks the line between the forward knee and paw.
        Point hock={foot.x-side*15*s.profile(),foot.y-31};
        Point outer=mix({34,29},hock+Point{20,-10},s.walking);
        Point inner=mix({-31,39},hock+Point{-18,-8},s.walking);
        Points haunch={{-26,-3},{-8,-18},{17,-10},{23,6},
            outer,foot+Point{16,-22},foot+Point{15,-2},
            foot+Point{9,7},foot+Point{-9,7},foot+Point{-15,-1},
            foot+Point{-20,-23},inner,{-26,-3}};
        c.path(haunch,light({8,10},{55,78},p.fur.top,p.fur.bottom));
        c.path(haunch,paper());
    }
    if(behind) for(int i=0;i<2;i++) rearPaw(i);
    body(c,coat,s);
    if(returning) {
        // The near cheek remains in front until the turning shoulder
        // progressively covers it. Keep the tail above the haunches.
        if(s.away<.80) {
            double x=s.head.x-98+510*(s.away-.5),y=s.chest.y;
            c.clipShape({{x-100,y-120},{x-100,y-120},{x-100,y-73},{x-100,y-73},
                         {x-26,y-73},{x,y-43},{x,y+4},
                         {x,y+57},{x-60,y+80},{x-100,y+80},
                         {400,340},{400,340},{400,340},{400,0},{400,0},{400,0},
                         {x-100,0},{x-100,0},{x-100,y-120}});
            face(c,coat,s,true);
            c.endShape();
        }
        tail(c,p,s);
        return;
    }
    for(int i=0;i<2;i++) {
        if(!behind) rearPaw(i);
        if(back) continue;
        c.shadow(s.hands[i]+Point{3,9},30,25,.51*(1-walk),0x120c0c);
        foreleg(c,p,s,i);
    }
    if(!back && s.away<.39) collar(c,coat,s);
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
        // Ground and rim contacts both lock the palm against shoulder roll.
        double load=s.foreLoad[i];
        double weight=std::max(s.contact[i],load);
        double scale=1+.50*s.near-(.06+.31*s.near)*s.walking;
        double roll=side*(.17-.13*weight)+.0025*(h.x-s.chest.x-side*44)*(1-load);
        c.shadow(h+Point{0,scale*16},scale*26,scale*8,.10*(1-s.walking)+.37*weight);
        double width=limbWidth(s);
        auto mirror=c.group(h,roll,-side*width,1);
        pawTip(c,palette(coat),{},0,scale,weight);
    }
}
} // namespace paw
