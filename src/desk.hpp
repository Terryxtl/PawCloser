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
    Point top() const {
        double center=deck[row].widths[col]*.5;
        for(int i=0;i<col;i++) center+=deck[row].widths[i];
        return {195+(7.5-center)*unit(),302.-8.45*row+.11*row*row};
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
    // Rounded palm hump at the rear, split buttons descending towards us.
    auto g=c.group({328,292});
    c.shadow({1,15},36,9,.48);
    c.shadow({3,14},26,6,.57);
    Points sole={{-26,-1},{-29,-12},{-18,-20},{-6,-20},
        {10,-21},{26,-2},{25,9},{25,18},{-4,19},{-13,15},
        {-21,13},{-22,6},{-26,-1}};
    c.shape(sole,Ink{0xd3b693,0x725543},0x45342d,.85);
    c.path({{-23,3},{-16,10},{-9,14},{22,10},{22,15},{-7,18},{-15,13},
           {-20,11},{-22,6},{-23,3}},0x967b64);
    Points shell={{-26,-4},{-28,-14},{-19,-22},{-6,-22},
        {7,-22},{22,-8},{25,6},{26,12},{4,13},{-10,11},
        {-19,10},{-19,3},{-26,-4}};
    c.shape(shell,light({-8,-14},{36,30},0xfff7e3,0xe1bc93),0x76543f,.74);
    c.path(shell,paper(.52));
    c.path({{-25,-9},{-22,-15},{-16,-18},{-12,-18},
            {-16,-16},{-21,-11},{-19,-3},{-17,3},{-17,5},{-13,9},
            {-19,7},{-19,2},{-25,-4},{-25,-6},{-25,-7},{-25,-9}},wash(0x956946,.28));
    c.path({{-12,-18},{-3,-16},{8,-3},{9,11},{7,-1},{-5,-15},{-12,-18}},0x886245);
    c.path({{-7,-14},{2,-10},{8,0},{8,10}},wash(0xfffae3,.88),.75);
    c.path({{-23,-12},{-18,-14},{-9,-14},{-5,-12},{4,-14},{12,-11},{17,-7}},
           wash(0x714532,.68),.7);
    auto wheel=c.group({3.8,-3.7},-.58);
    c.oval({},2.35,5.15,0x634331);
    c.oval({-.35,-.46},1.64,4.25,Ink{0xd89551,0x9e5e2d});
    for(int j=-2;j<=2;j+=2) c.line({-1.5,double(j)},{.75,double(j)},.46,0xffdea3);
}
inline void desk(Canvas& c,const Pose& s) {
    keyboard(c,s);
    mouse(c);
}
inline double deskOffset(const Pose& s) {
    // Keep the front edge below the toes, even on a mid-stride reversal.
    return std::max({119*s.near,s.feet[0].y-281,s.feet[1].y-281});
}
inline void scene(Canvas& c,const Pose& s,Coat coat=Coat::Tuxedo) {
    double y=317+(1-s.near)*72;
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
    hands(c,coat,s);
}
} // namespace paw
