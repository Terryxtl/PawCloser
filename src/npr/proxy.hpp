#pragma once
#include "motion.hpp"

namespace paw::npr {
// A tapered capsule for contact tests. Its sections are ellipses, `wide` times
// as broad along x as they are deep.
struct Proxy {
    Vec a,b;
    float ra=0,rb=0;
    Vec x{1,0,0};
    float wide=1;
};
struct Touching {
    float depth=-1e6f; // Positive inside.
    Vec normal{0,1,0}; // Out of the solid.
    float along=0;     // Nearest station, 0 at a and 1 at b.
};
// First-order distance from a ball to the surface, exact for round sections.
inline Touching touch(const Proxy& s,Vec p,float radius) {
    Vec d=s.b-s.a,q=p-s.a;
    float length=dot(d,d),t=length>0?std::clamp(dot(q,d)/length,0.f,1.f):0.f;
    q=q-d*t;
    const float squeeze=1/s.wide-1,side=dot(q,s.x);
    q=q+s.x*(side*squeeze);
    const float r=std::sqrt(dot(q,q))+1.e-4f;
    Vec n=q*(1/r);
    n=n+s.x*(dot(n,s.x)*squeeze);
    const float slope=std::sqrt(dot(n,n))+1.e-4f;
    return {(s.ra+(s.rb-s.ra)*t-r)/slope+radius,n*(1/slope),t};
}
// Depth with a rounded foot, so a contact begins and ends without a kick.
inline float press(float depth,float band=3) {
    if(depth<=-band) return 0;
    return depth>=band?depth:(depth+band)*(depth+band)/(4*band);
}
} // namespace paw::npr
