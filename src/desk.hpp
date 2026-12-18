#pragma once
#include "portrait.hpp"

namespace paw {
// A 15-unit compact deck, in the order seen by the cat looking out of
// the screen. Row 0 is Esc, row 4 is the space bar. Project BOTH axes.
struct Row {
    int count;
    double widths[14];
};
constexpr Row deck[]={
    {14,{1,1,1,1,1,1,1,1,1,1,1,1,1,2}},
    {14,{1.5,1,1,1,1,1,1,1,1,1,1,1,1,1.5}},
    {13,{1.75,1,1,1,1,1,1,1,1,1,1,1,2.25}},
    {12,{2.25,1,1,1,1,1,1,1,1,1,1,2.75}},
    {8,{1.25,1.25,1.25,6.25,1.25,1.25,1.25,1.25}}
};
struct Key {
    int row,col;
    double unit() const { return 11.6-.39*row; }
    double halfWidth() const { return unit()*deck[row].widths[col]*.5-.48; }
    double centerUnits() const {
        double center=deck[row].widths[col]*.5;
        for(int i=0;i<col;i++) center+=deck[row].widths[i];
        return center;
    }
    Point top() const {
        return {195+(7.5-centerUnits())*unit(),302.-8.45*row+.11*row*row};
    }
};
inline void cap(Canvas& c,Key k,double pressure) {
    bool orange=k.row==0 && k.col==0;
    Point top=k.top();
    double w=k.halfWidth(), drop=2.6*pressure;
    double shift=(top.x-195)*.007;
    auto place=c.group(top+Point{0,drop});
    // The skirt compresses down to a fixed base as the top face travels.
    double foot=6.5-drop;
    Points skirt={{-w+1.2,-2.4},{-w,-.8},{-w+shift,foot-2},{-w+shift,foot},
        {-w+shift,foot+.5},{w+shift,foot+.5},{w+shift,foot},
        {w+shift,foot-1},{w,-.6},{w-1.1,-2.4},{w-2,-3},{-w+2,-3},{-w+1.2,-2.4}};
    c.path(skirt,orange?Ink{0xf78d31,0xb34818}:Ink{0xedcfac,0xb18969});
    {
        auto inset=c.group({},0,(w-.38)/5,1);
        Points face={{-5,1.9},{-4.8,1},{-4.4,-2.1},{-4,-2.35},
            {-3.8,-2.65},{3.7,-2.65},{4,-2.35},{4.3,-2},{4.8,1},{5,1.9},
            {4.8,2.5},{-4.85,2.5},{-5,1.9}};
        c.path(face,orange?Ink{0xffab4e,0xfa802b}:pressure>.1?Ink{0xffcd85,0xffae53}:Ink{0xfff7e5,0xf6e1bf});
        c.path({{-4.8,1.6},{-2,2},{2,2},{4.8,1.6},{4.2,2.6},{-4.1,2.6},{-4.8,1.6}},
               wash(0xfff9e8,.77));
        c.path({{4.7,2},{4.2,.8},{4,-2},{3.9,-2.3},{4.4,-1.7},{4.9,1},{4.7,2}},
               wash(0x915d39,.37));
    }
}
inline void keyboard(Canvas& c,const Pose& s) {
    c.shadow({195,322},113,7,.46);
    c.shadow({195,320},99,4,.57);
    c.path({{101,316},{102,321},{101,322},{105,322},{117,323},{273,323},{285,322},
            {289,322},{288,320},{289,316},{280,315},{110,315},{101,316}},0x684734);
    Points shell={{99,311},{99,306},{112,273},{114,270},{115,268},{275,268},{276,270},
            {280,277},{291,306},{291,311},{291,315},{291,319},{289,319},
            {243,320},{148,320},{101,319},{99,319},{99,315},{99,311}};
    c.shape(shell,Ink{0xf4dcbd,0xd1aa83},outline,.9);
    c.path({{99,311},{103,298},{110,277},{114,270},{115,268},{275,268},{276,270},
            {280,280},{287,298},{291,311},{256,312},{131,312},{99,311}},
           Ink{0xecd1aa,0xffefd3});
    c.line({101,311.8},{289,311.8},.7,0xfff2d8);
    c.line({101,313},{289,313},.55,wash(0xb8815b,.46));
    c.path({{106,309},{108,301},{115,275},{118,269},{121,268},{269,268},{272,269},
            {275,275},{282,301},{284,309},{281,310},{109,310},{106,309}},0x73533d);
    for(int row=4;row>=0;--row) for(int col=0;col<deck[row].count;col++) {
        Key k{row,col};
        double press=0;
        for(int i=0;i<2;i++) {
            Point offset=s.hands[i]-k.top();
            if(std::abs(offset.x)<k.halfWidth()+.3 && std::abs(offset.y+14)<4)
                press=std::max(press,s.contact[i]);
        }
        cap(c,k,press);
    }
}
inline void mouse(Canvas& c) {
    auto g=c.group({329,292});
    c.shadow({-1,13},34,8,.39);
    c.shadow({3,13},24,5,.62);
    // The pearl shell overhangs a thin recessed foot. Both contours share
    // a tangent at the nose so the sidewall tapers away on the right.
    Points base={{-25,-4},{-27,-15},{-14,-22},{-3,-20},
        {10,-18},{23,-6},{24,6},{25,13},{14,15.6},{3,15.6},
        {-10,15.6},{-15,14},{-19,8},{-22,3},{-24,1},{-25,-4}};
    c.shape(base,Ink{0x806450,0x60473a},0x47352d,.68);
    c.path({{-24,-3},{-19,6},{-17,13},{-6,13.7},
            {5,15},{20,14},{23,9},{22,5},{-12,0},{-24,-3}},
            Ink{0xcaa888,0x96755d});
    Points shell={{-25.5,-7},{-25.5,-16},{-16,-22},{-6,-22},
        {7.8,-22},{20.5,-9},{24,3.5},{26,11},{13.5,12.3},{4,12.3},
        {-9,12.3},{-14,11.7},{-17.5,6},{-21,1},{-25.5,-1.8},{-25.5,-7}};
    c.shape(shell,light({-8,-14},{33,31},0xfff9e8,0xe4c39e),0x674a37,.72);
    c.path(shell,shade({-24,4},{15,21},.34,0x845330));
    c.path(shell,paper(.28));
    c.path({{-22,-12},{-17,-21},{-5,-22},{4,-18.7},
            {-5,-21},{-16,-19},{-22,-12}},wash(0xfffdf0,.84));
    // One T-junction behind the wheel. Split the centre groove where it
    // disappears under the recessed wheel, following the same curved axis.
    Points bridge={{-24.86,-10.7},{-18,-13.8},{-11,-14.1},{-5.2,-12.6},
        {1.2,-14.7},{10,-13.8},{18.28,-8.1}};
    Points seam={{-5.2,-12.6},{1.6,-7.1},{6.5,2.7},{7.86,11.78}};
    {
        auto rim=c.group({-.32,.47},0,.987,.965);
        c.path(bridge,wash(0xfff9e9,.83),.56);
        c.path({{-5.2,-12.6},{1.6,-7.1},{6.2,2.5},{7.6,11.18}},wash(0xfffaef,.86),.65);
    }
    c.path(bridge,0xa78161,.58);
    c.path(seam,0x805c43,.73);
    auto wheel=c.group({2.5,-3.1},-.5);
    c.oval({},2.48,5.22,0xfff2d5);
    c.oval({.14,-.28},2.38,5.05,0x684333);
    c.oval({-.14,-.44},1.7,4.32,light({-.79,-2},{3.2,6.1},0xfaba6b,0xb4632d));
    for(int j=-2;j<=2;j+=2) {
        auto ridge=c.group({-.1,j-.44});
        c.path({{-1.45,.22},{-.85,-.1},{.72,-.1},{1.4,.22}},0x9c5428,.46);
        c.path({{-1.37,-.19},{-.75,-.51},{.73,-.51},{1.29,-.19}},0xffd497,.34);
    }
}
inline void desk(Canvas& c,const Pose& s) {
    keyboard(c,s);
    mouse(c);
}
inline double deskOffset(const Pose& s) {
    // Keep the front edge below the toes, even on a mid-stride reversal.
    // Bring the keyboard back into view as the cat walks away.
    double clear=std::clamp((s.near-.14)/.28,0.,1.);
    double travel=119*s.near+(32+33*clear)*s.walking;
    return std::max({travel,s.feet[0].y-281,s.feet[1].y-281});
}
inline void scene(Canvas& c,const Pose& s,Coat coat=Coat::Tuxedo) {
    double y=ledgeY(s);
    c.clipBottom(std::min(340.,y));
    cat(c,coat,s);
    c.endClip();
    double offset=deskOffset(s);
    if(offset<76) {
        auto move=c.group({0,offset});
        desk(c,s);
    }
    if(y<340) {
        c.line({20,y},{380,y},2,outline);
    }
    if(s.away<.5) hands(c,coat,s);
}
} // namespace paw
