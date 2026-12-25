#pragma once
#include "motion.hpp"

namespace paw::npr {
// A muscle is a tapered capsule along a bone. A limb is swept as level sections,
// so each section takes the silhouette of every muscle that crosses its height.
// The skin keeps its ring order at any flexion and cannot turn inside out.
struct Muscle {Vec a,b;float ra,rb,wide=1;};
struct Silhouette {float x=0,z=0,width=0,front=0,back=0,fore=0,aft=0;};

template<size_t N>
inline Silhouette slice(const Muscle (&muscles)[N],float y) {
    struct Span {float front,back,width,here,x,fore,aft;} spans[N];
    float sum=0,x=0,z=0;
    for(size_t i=0;i<N;i++) {
        const auto& m=muscles[i];
        const Vec d=m.b-m.a;
        const float taper=m.rb-m.ra,h=y-m.a.y;
        // The outline is convex: two round ends and their common tangents.
        float front=-1e6f,back=1e6f;
        auto cover=[&](float z) {front=std::max(front,z);back=std::min(back,z);};
        for(float t:{0.f,1.f}) {
            float r=m.ra+taper*t,up=h-d.y*t,chord=r*r-up*up;
            if(chord<=0) continue;
            chord=std::sqrt(chord);
            cover(m.a.z+d.z*t-chord);cover(m.a.z+d.z*t+chord);
        }
        const float length=std::max(.1f,std::hypot(d.y,d.z)),lean=-taper/length;
        if(std::abs(lean)<1) for(float side:{-1.f,1.f}) {
            float square=side*std::sqrt(1-lean*lean);
            float ny=(lean*d.y-square*d.z)/length,nz=(lean*d.z+square*d.y)/length,rise=d.y+ny*taper;
            float t=(h-ny*m.ra)/rise;
            if(t>=0 && t<=1) cover(m.a.z+nz*m.ra+t*(d.z+nz*taper));
        }
        // Half-width at the fullest point of the section.
        float t=0,chord=m.ra*m.ra-h*h;
        auto fuller=[&](float at) {
            float r=m.ra+taper*at,up=h-d.y*at,c=r*r-up*up;
            if(c>chord) {chord=c;t=at;}
        };
        fuller(1);
        if(float bend=d.y*d.y-taper*taper;bend>0) fuller(std::clamp((taper*m.ra+d.y*h)/bend,0.f,1.f));
        if(chord<=0) {spans[i]={m.a.z,m.a.z,0,0,m.a.x,m.a.x,m.a.x};continue;}
        chord=std::sqrt(chord);
        const float middle=.5f*(front+back),r=m.ra+taper*t;
        if(std::abs(d.z)>std::abs(d.y)) t=std::clamp((middle-m.a.z)/d.z,0.f,1.f);
        float w=chord*chord;
        sum+=w;x+=w*(m.a.x+d.x*t);z+=w*middle;
        // A muscle enters a section gradually, or its end would pop out.
        auto axis=[&](float z) {return m.a.x+d.x*(std::abs(d.z)>1?std::clamp((z-m.a.z)/d.z,0.f,1.f):t);};
        spans[i]={front,back,chord*m.wide,ease(chord/(.62f*r)),m.a.x+d.x*t,axis(front-r),axis(back+r)};
    }
    Silhouette s;
    if(sum<=0) return s;
    s.x=x/sum;s.z=z/sum;
    // Neighbouring muscles fill the hollow between them.
    auto grow=[](float& total,float& shift,float v,float x) {v*=v;v*=v;v*=v;total+=v;shift+=v*x;};
    float width=0,front=0,back=0,fore=0,aft=0;
    for(auto& k:spans) {
        // A leg spread to the side covers the floor between knee and paw.
        const float half=k.width+.8f*k.here*std::max(0.f,std::abs(k.x-s.x)-3);
        width+=half*half*half;
        grow(front,fore,k.here*std::max(0.f,k.front-s.z),k.fore-s.x);
        grow(back,aft,k.here*std::max(0.f,s.z-k.back),k.aft-s.x);
    }
    auto root=[](float v) {return std::sqrt(std::sqrt(std::sqrt(v)));};
    s.width=std::cbrt(width);s.front=root(front);s.back=root(back);
    if(front>0) s.fore=fore/front;
    if(back>0) s.aft=aft/back;
    return s;
}

// Signed distance to a muscle in space, with the direction away from it.
struct Touch {float distance=1e6f;Vec normal{0,1,0};};
inline Touch reach(const Muscle& m,Vec p) {
    Vec d=m.b-m.a,q=p-m.a;
    float t=std::clamp(dot(q,d)/std::max(1.e-4f,dot(d,d)),0.f,1.f);
    q=q-d*t;
    float l=std::sqrt(dot(q,q))+1.e-5f;
    return {l-(m.ra+(m.rb-m.ra)*t)*(.5f+.5f*m.wide),q*(1/l)};
}
inline Touch merge(Touch a,Touch b,float k) {
    float h=std::clamp(.5f+.5f*(b.distance-a.distance)/k,0.f,1.f);
    Vec n=blend(b.normal,a.normal,h);
    return {b.distance+(a.distance-b.distance)*h-k*h*(1-h),n*(1/std::sqrt(std::max(1.e-6f,dot(n,n))))};
}
} // namespace paw::npr
