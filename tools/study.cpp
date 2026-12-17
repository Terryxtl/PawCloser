#include "svg.hpp"
#include "../src/desk.hpp"
#include <iostream>
using namespace paw;

void label(Svg& c,int x,int y,const char* text,int size=16) {
    c.out<<"<text x='"<<x<<"' y='"<<y<<"' font-family='sans-serif' font-weight='bold' "
            "fill='#624b42' font-size='"<<size<<"'>"<<text<<"</text>\n";
}
int main(){
    Svg c(std::cout,1200,1150);
    c.out<<"<rect width='1200' height='1150' fill='#f6f0e4'/>";
    label(c,42,47,"PawCloser    /    Character study     01",25);
    label(c,901,45,"DESKTOP    +    SILHOUETTE");
    const char* coats[]={"01    Tuxedo","02    Midnight","03    Seal point"};
    for(int i=0;i<3;i++){
        auto cell=c.group({i*400.+12,70},0,.94,.94);
        Pose s;
        s.tilt=(i-1)*.095;
        s.gaze={.38*(i-1),.85};
        scene(c,s,Coat(i));
        label(c,134+i*400,395,coats[i]);
    }
    c.out<<"<rect y='425' width='1200' height='320' fill='#e7dfcf'/>";
    const char* views[]={"Front","Three-quarter","Profile","Back"};
    for(int i=0;i<4;i++){
        auto cell=c.group({i*300.+4,455},0,.74,.74);
        Pose s;
        s.turn=i==1?.48:i==2?1:0;
        s.hands[0]={159+32*s.turn,264};
        s.hands[1]={241+23*s.turn,264};
        cat(c,Coat::Tuxedo,s,i==3);
        if(i!=3) hands(c,Coat::Tuxedo,s);
        label(c,110+i*300,714,views[i]);
    }
    label(c,42,790,"Beckon    /    key press to contact",22);
    const char* beats[]={"0.0 s    Type","0.4 s    Listen","1.0 s    Tilt","1.7 s    Step","2.6 s    Reach"};
    for(int i=0;i<5;i++){
        auto cell=c.group({240.*i,840},0,.60,.60);
        Pose s;
        if(i==0) {s.gaze={-.32,1};s.hands[0]={153,259};s.contact[0]=1;}
        else {s.ear=1;s.gaze={-.6,-.6};s.curiosity=1;s.hands[0]={158,239};}
        if(i==2) {s.tilt=-.29;s.head.y=129;}
        if(i==3) {
            s.turn=.35;s.near=.28;s.feet[1].y-=25;s.hands[0].y-=20;
            s.head={219,138};s.chest={216,214};
        }
        if(i==4) {
            s.near=1;s.tilt=-.085;s.head={198,171};s.chest={200,297};
            s.feet[0].y=s.feet[1].y=373;
            s.hands[0]={118,299};s.hands[1]={282,299};
        }
        c.out<<"<svg x='"<<i*240<<"' y='840' width='240' height='204' viewBox='"<<i*240<<" 840 240 204'>";
        scene(c,s);
        c.out<<"</svg>";
        label(c,i*240+62,1086,beats[i]);
    }
}
