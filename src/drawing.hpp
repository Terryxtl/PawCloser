#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace paw {
struct Point {
    double x=0, y=0;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(double s) const { return {x*s,y*s}; }
};
inline Point mix(Point a,Point b,double t) { return a+(b-a)*t; }
inline double length(Point p) { return std::hypot(p.x,p.y); }
struct Transform {
    Point u{1,0},v{0,1},o{};
    Point vector(Point p) const { return u*p.x+v*p.y; }
    Point operator()(Point p) const { return o+vector(p); }
};
using Color=std::uint32_t;
struct Ink {
    Color top,bottom;
    double opacity;
    Ink(Color a):top(a),bottom(a),opacity(1){}
    Ink(Color a,Color b,double alpha=1):top(a),bottom(b),opacity(alpha){}
};
constexpr Color outline=0x533e39;
using Points=std::initializer_list<Point>;

// Cubic paths start with one point, followed by control/control/end triples.
struct Canvas {
    Transform matrix;
    virtual void path(Points pts,Ink ink,double width=0)=0;
    virtual void oval(Point center,double rx,double ry,Ink ink)=0;
    virtual void clipBottom(double y)=0;
    virtual void endClip()=0;
    virtual ~Canvas()=default;
    struct Group {
        Canvas& canvas;
        Transform saved;
        ~Group(){ canvas.matrix=saved; }
    };
    Group group(Point p,double angle=0,double sx=1,double sy=1) {
        auto m=matrix;
        double a=std::cos(angle),b=std::sin(angle);
        matrix={m.vector({sx*a,sx*b}),m.vector({-sy*b,sy*a}),m(p)};
        return {*this,m};
    }
    void shape(Points p,Ink ink,Color edge=outline,double w=1.6) {
        path(p,edge,w*2);
        path(p,ink);
    }
    void line(Point a,Point b,double w,Ink i) { path({a,a,b,b},i,w); }
};
struct Pose {
    Point gaze{}, head{200,119}, chest{200,214};
    Point hands[2]={{147,269},{252,232}}, feet[2]={{118,278},{282,278}};
    double tilt=0,ear=0,blink=0,curiosity=0,near=0,breath=0,turn=0;
    double tail[5]={}, whisker=0,contact[2]={};
};
enum class Coat { Tuxedo, Midnight, Seal };
struct Palette {
    Ink fur,ear,mitten,bib,iris;
    Color edge,toe;
};
inline Palette palette(Coat c) {
    Ink dark{0x493936,0x281f22},cream{0xfff5df,0xe7c5aa};
    switch(c) {
    case Coat::Midnight:
        return {{0x3a3b4b,0x191925},{0x393644,0x22202c},{0x504859,0x292636},
                {0x4a4350,0x242330},{0x98b651,0xe5f380},0x696071,0x1a1825};
    case Coat::Seal:
        return {{0xffefd4,0xcf9f7c},dark,dark,cream,{0x439bcb,0xacebfa},0x78554c,0x20191b};
    default:
        return {dark,dark,cream,cream,{0xe89939,0xffca62},0x76594d,0xbb9078};
    }
}
} // namespace paw
