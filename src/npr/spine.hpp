#pragma once
#include "motion.hpp"

namespace paw::npr {
// Flex the folded trunk and everything hanging from it. The shoulder blades,
// hips and neck use the same map as the ribs, so a turn or a slump of the back
// reaches the elbows while the planted paws stay where they are.
struct Spine {
    static constexpr float hinge=-50; // Depth of the pelvis on four legs.
    float seated,slouch,twist,bend,arch,squash,gather,pivot;
    explicit Spine(const Posture& p):
        seated(1-ease(p.chest)),slouch(p.slouch*seated),twist(p.twist),bend(p.bend),
        arch(p.arch),squash(p.squash),gather(p.gather*ease(p.chest)),pivot(-6+(hinge+6)*ease(p.chest)) {}
    bool rigid() const {return !slouch && !twist && !bend && !arch && !squash && !gather;}
    static float upper(float station) {return ease((station-3)/14);}
    static float middle(float station) {return std::sin(pi*std::clamp(station/20,0.f,1.f));}
    float yaw(float station) const {return twist*upper(station);}
    // A sideways bend rolls each rib cage section about the line of travel.
    float roll(float station) const {return -bend*seated*1.25f*ease(station/20);}
    float width(float station) const {
        float hips=1-ease((station-2)/13);
        return 1+.5f*squash+.9f*gather*middle(station)+slouch*(.09f*hips-.02f*upper(station));
    }
    Vec point(Vec p,float station) const {
        if(rigid()) return p;
        float up=upper(station),mid=middle(station);
        // The back sags into the pelvis and the chest settles forward.
        p.y*=1-seated*(.27f*slouch+.8f*squash)-(1-seated)*.5f*squash;
        p.y*=1+.22f*gather*mid;
        p.z+=gather*(pivot-p.z);
        p.z+=slouch*(15*up*up-7*(1-up)-3*mid);
        p.x+=bend*(seated*66*up*up-(1-seated)*30*mid);
        p.z-=arch*seated*26*mid;
        p.y+=arch*(1-seated)*34*mid;
        float a=yaw(station),c=std::cos(a),s=std::sin(a);
        float z=p.z-pivot;
        return {c*p.x+s*z,p.y,pivot+c*z-s*p.x};
    }
    // Section axes: x is lateral, z runs front to back (or up when prone).
    void frame(Vec& x,Vec& z,float station) const {
        if(rigid()) return;
        float r=roll(station),a=yaw(station);
        x={x.x*std::cos(r),x.x*std::sin(r),x.z};
        float c=std::cos(a),s=std::sin(a);
        auto turn=[&](Vec v){return Vec{c*v.x+s*v.z,v.y,c*v.z-s*v.x};};
        x=turn(x);z=turn(z);
    }
};
} // namespace paw::npr
