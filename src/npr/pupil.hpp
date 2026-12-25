#pragma once
#include "motion.hpp"
#include "../behavior.hpp"

namespace paw::npr {
// Opening of the pupil: 0 is an upright slit, 1 fills most of the iris.
// Both pupils always share one size.
class Pupil {
    float size=Posture{}.pupil,speed=0,drift=0,dark=0;
public:
    static constexpr float rest=Posture{}.pupil;
    // Where a behaviour wants the pupil at time t of its course, 0 to 1.
    static float aim(Behavior action,float t) {
        using B=Behavior;
        auto window=[t](float a,float b,float c,float d) {
            return ease((t-a)/(b-a))*(1-ease((t-c)/(d-c)));
        };
        auto towards=[](float goal,float amount) {return rest+(goal-rest)*amount;};
        switch(action) {
        // Wide open while stalking. The strike narrows it for a sharp look.
        case B::Pounce: case B::TailPounce:
            return towards(1,window(0,.16f,.36f,.44f))-.50f*window(.40f,.46f,.60f,.80f);
        case B::TailPlay: case B::KeyPlay: case B::MousePlay: case B::TrackMouse:
            return towards(.96f,window(0,.18f,.74f,.95f));
        // Focus on something far away, then take an interest.
        case B::Observe: case B::Look: case B::Explore:
            return towards(.26f,window(0,.14f,.30f,.46f))+.24f*window(.40f,.60f,.78f,1);
        case B::Tilt: case B::WaitPet: case B::Approach: case B::Sniff:
            return towards(.95f,window(0,.22f,.76f,1));
        case B::Puff: return towards(1,window(0,.06f,.40f,1));
        case B::EarsBack: return towards(.10f,window(0,.22f,.72f,1));
        case B::TailFlick: return towards(.28f,window(0,.22f,.72f,1));
        case B::Daydream: return towards(.88f,window(.10f,.45f,.70f,1));
        // Content and half asleep.
        case B::Knead: case B::Rub: case B::SlowBlink:
            return towards(.48f,window(0,.25f,.75f,1));
        default: return rest;
        }
    }
    // Advances one physics step. `lids` is 1 with the eyes shut.
    void tick(float goal,float lids,float step) {
        // Eyes that stay shut adapt to the dark and open with wide pupils.
        // A blink is far too short for that.
        dark+=((lids>.8f?1.f:0.f)-dark)*step*(lids>.8f?.9f:1.6f);
        drift=std::fmod(drift+step,60.f);
        const float unrest=.035f*std::sin(drift*2*pi/5)+.02f*std::sin(drift*2*pi/3);
        goal=std::clamp(goal+unrest+(1-goal)*dark,0.f,1.f);
        // The sphincter closes faster than the dilator opens. A critically
        // damped follower keeps the speed continuous when they change over.
        const float rate=goal<size?15.f:7.f;
        speed+=(rate*rate*(goal-size)-2*rate*speed)*step;
        size=std::clamp(size+speed*step,0.f,1.f);
    }
    float value() const {return size;}
    // Slow enough for the standby frame rate.
    bool still() const {return std::abs(speed)<.12f;}
};
} // namespace paw::npr
