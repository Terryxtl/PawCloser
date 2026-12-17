#include "svg.hpp"
#include "../src/motion.hpp"
#include <iostream>
using namespace paw;
int main(){
    Svg c(std::cout,1680,1144);
    c.out<<R"(<defs>
<pattern id="paper" width="180" height="160" patternUnits="userSpaceOnUse">
<rect width="180" height="160" fill="#476666"/>
<path d="M0 100L90 0L180 100V160H0Z" fill="#b4c4a7"/>
<path d="M0 92L60 45L180 144V160H0Z" fill="#74907b"/>
<circle cx="140" cy="29" r="17" fill="#efb26b"/>
<path d="M0 105L45 73L180 158V160H0Z" fill="#26484a"/>
</pattern>
<g id="figure">)";
    Motion m;
    scene(c,m.advance(.01));
    c.out<<"</g></defs>\n";
    const char* bg[]={"#fcf9ef","#21232c","url(#paper)"};
    const char* labels[]={"Porcelain","Charcoal","Pattern"};
    int y=64;
    for(int size:{40,100,140}) {
        int h=34*size/10;
        for(int i=0;i<3;i++) {
            int x=i*560;
            c.out<<"<rect x='"<<x<<"' y='"<<y-64<<"' width='560' height='64' fill='#e6dfd1'/>"
                 <<"<text x='"<<x+30<<"' y='"<<y-25<<"' font-family='sans-serif' font-size='20'"
                 <<" fill='#594336'>"<<labels[i]<<"   /   "<<size<<"%   /   "<<4*size<<" × "<<h<<"</text>"
                 <<"<rect x='"<<x<<"' y='"<<y<<"' width='560' height='"<<h<<"' fill='"<<bg[i]<<"'/>"
                 <<"<use xmlns:xlink='http://www.w3.org/1999/xlink' xlink:href='#figure' transform='translate("
                 <<x+280-2*size<<" "<<y<<") scale("<<size*.01<<")'/>\n";
        }
        y+=h+64;
    }
}
