#pragma once
#include <algorithm>
#include <cmath>

namespace paw {
struct Point {
    double x=0, y=0;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(double s) const { return {x*s,y*s}; }
};
inline Point mix(Point a,Point b,double t) { return a+(b-a)*t; }
} // namespace paw
