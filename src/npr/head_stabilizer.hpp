#pragma once
#include "head_frame.hpp"
#include "quiet.hpp"

namespace paw::npr {
// Steadies the skull while the shoulders bob and sway below it. The path of the
// body is smooth already, so only what the neck base does on top of it counts
// as a disturbance. Turns and nods of the head are its own.
class HeadStabilizer {
    // rad/s. Well below the beat of a walk, and close behind anything else.
    static constexpr float slow=2.4f,near=12;
    static constexpr float most=8;
    Spring x,y,z;
    Vec error{};
    bool known=false;
    Spring active;
    static Vec carried(Posture p) {
        p.nod=p.tilt=p.yaw=0;
        return HeadFrame(p).origin;
    }
public:
    // Only a walk needs it. `neck` is the tension of the neck.
    void tick(const Posture& p,bool walking,float neck,float dt) {
        const Vec now=carried(p);
        if(!known) {x.x=now.x;y.x=now.y;z.x=now.z;known=true;}
        const float rate=walking?slow:near;
        error=now-Vec{float(x.follow(now.x,rate,dt)),float(y.follow(now.y,rate,dt)),float(z.follow(now.z,rate,dt))};
        const float goal=walking?std::min(1.f,.60f+.5f*neck):0;
        active.follow(goal,6,dt);
        quiet(active,goal);
    }
    void apply(Posture& p,float k=1) const {
        const float size=std::sqrt(dot(error,error));
        if(size>1.e-4f) p.neck=p.neck-error*(k*float(active.x)*most*std::tanh(size/most)/size);
    }
    void reset() {*this={};}
};
} // namespace paw::npr
