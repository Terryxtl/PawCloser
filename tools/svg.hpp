#pragma once
#include "../src/drawing.hpp"
#include <ostream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <stdexcept>

namespace paw {
struct Svg : Canvas {
    std::ostream& out;
    std::map<std::pair<Color,Color>,int> fills;
    explicit Svg(std::ostream& output,int w,int h):out(output) {
        out<<"<svg xmlns='http://www.w3.org/2000/svg' width='"<<w<<"' height='"<<h
           <<"' viewBox='0 0 "<<w<<" "<<h<<"' stroke-linecap='round' stroke-linejoin='round'>\n";
        out<<std::fixed<<std::setprecision(2);
    }
    ~Svg(){ out<<"</svg>\n"; }
    static std::string hex(Color a) {
        std::ostringstream os;
        os<<'#'<<std::hex<<std::setw(6)<<std::setfill('0')<<a;
        return os.str();
    }
    std::string paint(Ink i) {
        if(i.top==i.bottom) return hex(i.top);
        auto [it,added]=fills.emplace(std::make_pair(i.top,i.bottom),int(fills.size()));
        std::string id="g"+std::to_string(it->second);
        if(added) out<<"<defs><linearGradient id='"<<id<<"' x2='0%' y2='100%'>"
                     <<"<stop stop-color='"<<hex(i.top)<<"'/><stop offset='1' stop-color='"
                     <<hex(i.bottom)<<"'/></linearGradient></defs>\n";
        return "url(#"+id+")";
    }
    void attr(Ink i,const std::string& color,double width=0) {
        auto m=matrix;
        out<<" transform='matrix("<<m.u.x<<" "<<m.u.y<<" "<<m.v.x<<" "<<m.v.y<<" "<<m.o.x<<" "<<m.o.y<<")'";
        if(width) out<<" fill='none' stroke='"<<color<<"' stroke-width='"<<width<<"'";
        else out<<" fill='"<<color<<"'";
        if(i.opacity!=1) out<<" opacity='"<<i.opacity<<"'";
        out<<"/>\n";
    }
    int clipId=0;
    void clipBottom(double y) override {
        auto corner=matrix({400,y});
        out<<"<defs><clipPath id='edge"<<++clipId<<"'><rect x='"<<matrix.o.x
           <<"' y='"<<matrix.o.y<<"' width='"<<corner.x-matrix.o.x<<"' height='"
           <<corner.y-matrix.o.y<<"'/></clipPath></defs>\n";
        out<<"<g clip-path='url(#edge"<<clipId<<")'>\n";
    }
    void endClip() override { out<<"</g>\n"; }
    void path(Points pts,Ink ink,double width=0) override {
        if(pts.size()%3!=1) throw std::logic_error("malformed cubic");
        auto color=paint(ink);
        out<<"<path d='M";
        int j=0;
        for(auto p:pts) out<<(j++==1?"C":" ")<<p.x<<" "<<p.y;
        out<<"'";
        attr(ink,color,width);
    }
    void oval(Point p,double rx,double ry,Ink ink) override {
        auto color=paint(ink);
        out<<"<ellipse cx='"<<p.x<<"' cy='"<<p.y<<"' rx='"<<rx<<"' ry='"<<ry<<"'";
        attr(ink,color);
    }
};
}
