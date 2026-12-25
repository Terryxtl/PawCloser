#pragma once
#include "model.hpp"
#include "spine.hpp"

namespace paw::npr {
// Lying on one side or curled up is a second deformation of the prone cat.
// Close the trunk around a vertical axis first, then roll it over its flank.
struct Settle {
    static constexpr float hub=58,mid=-12;
    float coil,curve,yaw,cy,sy,c,s,shift,floor=0;
    explicit Settle(const Posture& p):coil(p.coil),curve(p.coil/hub),yaw(-.70f*p.coil),
        cy(std::cos(yaw)),sy(std::sin(yaw)),c(std::cos(p.bodyRoll)),s(std::sin(p.bodyRoll)),shift(-28*p.bodyRoll) {}
    static bool active(const Posture& p) {return p.coil>0 || p.bodyRoll!=0;}
    float amount() const {return std::max(coil,std::min(1.f,std::abs(shift)/33));}
    float turn(float z) const {return curve*(z-mid);}
    static Vec spin(Vec p,float angle) {
        float c=std::cos(angle),s=std::sin(angle);
        return {c*p.x-s*p.z,p.y,s*p.x+c*p.z};
    }
    // Bend about the station of a given depth, so a rigid part stays rigid. The
    // whole coat goes through here, so a station takes one sine and one cosine.
    struct Station {float depth,c,s;Vec at;};
    Station station(float depth) const {
        if(!coil) return {depth,1,0,{0,0,depth}};
        const float a=.5f*turn(depth),half=std::sin(a),rest=std::cos(a);
        const float sine=2*half*rest,cosine=1-2*half*half;
        // Turn the opening of the ring towards the viewer and keep it centred.
        const Vec d{.8f*hub*coil-2*half*half/curve,0,sine/curve};
        return {depth,cy*cosine-sy*sine,sy*cosine+cy*sine,
                {cy*d.x-sy*d.z-.12f*hub*coil,0,sy*d.x+cy*d.z+mid}};
    }
    Vec tilt(Vec p) const {return {c*p.x-s*(p.y-52)+shift,s*p.x+c*p.y-floor,p.z};}
    Vec point(Vec p,const Station& q) const {
        p.z-=q.depth;
        return tilt(Vec{q.c*p.x-q.s*p.z,p.y,q.s*p.x+q.c*p.z}+q.at);
    }
    Vec point(Vec p,float depth) const {return point(p,station(depth));}
    Vec normal(Vec n,const Station& q) const {
        n={q.c*n.x-q.s*n.z,n.y,q.s*n.x+q.c*n.z};
        return {c*n.x-s*n.y,s*n.x+c*n.y,n.z};
    }
    Vec normal(Vec n,float depth) const {return normal(n,station(depth));}
    // Direction of each tail link once it lies on the floor.
    Vec trail(int i,float depth) const {
        constexpr Vec side[]={{-.25f,-.55f,-.80f},{-.45f,-.60f,-.65f},{-.75f,-.20f,-.60f},
                              {-1,0,-.10f},{-.90f,0,.40f},{-.70f,0,.70f}};
        float a=turn(depth)-(i+.5f)*.30f,out=.55f*(1-i/3.f);
        Vec wrap=Vec{std::sin(a),-.5f*std::max(0.f,1-i/3.f),-std::cos(a)}+
                 Vec{std::cos(a),0,std::sin(a)}*std::max(0.f,out);
        return blend(unit(side[i]),unit(spin(wrap,yaw)),coil);
    }
};
} // namespace paw::npr
