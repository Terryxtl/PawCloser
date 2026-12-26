#pragma once
#include "support_solver.hpp"

namespace paw::npr {
// The rib cage and the pelvis hang between the legs on springs of their own.
// Each lags when its part of the body speeds up and swings past when it stops.
class BodyDynamics {
    struct Segment {
        Vec at{},speed{};      // of the authored motion, in the world
        float angle=0,spin=0;
        Vec offset{},drift{};  // of the spring, in the space of the body
        float turn=0,whirl=0;
        int seen=0;            // ticks of history, two give an acceleration

        void tick(Vec world,float yaw,float heading,bool driven,float tension,float dt) {
            Vec push{};
            float twist=0;
            const Vec now=(world-at)*(1/dt);
            const float rate=std::remainder(yaw-angle,2*pi)/dt;
            if(driven && seen>1) {
                push=paw::npr::turn((now-speed)*(1/dt),-heading);
                // A change of plan is not a collision.
                const float size=std::sqrt(dot(push,push));
                if(size>hardest) push=push*(hardest/size);
                twist=std::clamp((rate-spin)/dt,-30.f,30.f);
            }
            speed=now;at=world;spin=rate;angle=yaw;
            seen=driven?std::min(seen+1,2):0;
            // Tense muscles are stiffer and stop the swing sooner.
            const float w=13+7*tension,stiff=w*w,damp=2*w*(.42f+.40f*tension);
            drift=drift-(push*share+offset*stiff+drift*damp)*dt;
            offset=offset+drift*dt;
            whirl-=(twist*share+turn*stiff+whirl*damp)*dt;
            turn+=whirl*dt;
            // Stop outright, short of subnormal numbers.
            if(dot(offset,offset)+dot(drift,drift)<1.e-12f) offset=drift={};
            if(turn*turn+whirl*whirl<1.e-12f) turn=whirl=0;
        }
        static constexpr float hardest=900,share=.42f;
        Vec shift() const {
            auto soft=[](float v,float most) {return most*std::tanh(v/most);};
            return {soft(offset.x,2.6f),soft(offset.y,2.2f),soft(offset.z,2.6f)};
        }
    };
    Segment chest,pelvis;
public:
    // Without `driven` the springs only come to rest, as in a jump cut.
    void tick(const Scene& scene,bool driven,float foreTension,float hindTension,float dt) {
        const Girdles mass(scene.pose);
        const float heading=scene.root.heading;
        chest.tick(scene.root.world(mass.chest),heading+scene.pose.twist,heading,driven,foreTension,dt);
        pelvis.tick(scene.root.world(mass.pelvis),heading,heading,driven,hindTension,dt);
    }
    void apply(Posture& p,float k=1) const {
        const Vec c=chest.shift()*k,h=pelvis.shift()*k;
        // Haunches and chest that rest on the floor cannot sink into it.
        const float ext=ease(p.chest);
        p.balance+=c.x;
        p.hipShift+=c.x+h.x;
        p.lean+=c.z-.5f*h.z;
        p.shoulder=std::max(std::min(0.f,p.shoulder),p.shoulder+ext*ease(p.shoulder/.3f)*c.y/94);
        p.hip=std::max(std::min(0.f,p.hip),p.hip+ext*ease(p.hip/.3f)*h.y/90);
        p.twist+=k*.05f*std::tanh(chest.turn/.05f);
    }
    void reset() {*this={};}
};
} // namespace paw::npr
