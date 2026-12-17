#include "svg.hpp"
#include "../src/motion.hpp"
#include <iostream>
using namespace paw;

void label(Svg& c,int x,int y,const char* text,int size=16) {
    c.out<<"<text x='"<<x<<"' y='"<<y<<"' font-family='sans-serif' font-weight='bold' "
            "fill='#624b42' font-size='"<<size<<"'>"<<text<<"</text>\n";
}
int main(){
    Svg c(std::cout,1200,1150);
    c.out<<"<rect width='1200' height='1150' fill='#f6f0e4'/>";
    label(c,42,47,"PawCloser    /    Character study     02",25);
    label(c,901,45,"DESKTOP    +    SILHOUETTE");
    const char* coats[]={"01    Tuxedo","02    Midnight","03    Seal point"};
    for(int i=0;i<3;i++){
        auto cell=c.group({i*400.+12,70},0,.94,.94);
        Motion m;
        for(int n=0;n<i*16;n++) m.advance(1./60);
        auto s=m.state();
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
        Motion m;
        m.beckon({.25,-.73});
        int frames[]={0,24,60,102,156};
        for(int j=0;j<frames[i];j++) m.advance(1./60);
        auto s=m.state();
        c.out<<"<svg x='"<<i*240<<"' y='840' width='240' height='204' viewBox='"<<i*240<<" 840 240 204'>";
        scene(c,s);
        c.out<<"</svg>";
        label(c,i*240+62,1086,beats[i]);
    }
}
