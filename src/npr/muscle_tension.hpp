#pragma once
#include "quiet.hpp"
#include "support_solver.hpp"
#include <algorithm>

namespace paw::npr {
// One measure of how hard the cat is working, from 0 asleep to 1 at full
// strain. The springs of the body, the hold of the neck and the looseness of
// the flesh all read it, so they stiffen and give way together.
class MuscleTension {
    Spring trunk_,neck_,legs_[2];
    // Muscles set at once and let go slowly.
    static void pull(Spring& s,float goal,double dt) {s.follow(goal,goal>s.x?16:4.5,dt);quiet(s,goal);}
public:
    static constexpr float rest=.40f; // an awake cat that does nothing
    MuscleTension() {for(Spring* s:{&trunk_,&neck_,&legs_[0],&legs_[1]}) s->x=rest;}
    static float effort(Behavior b) {
        using B=Behavior;
        switch(b) {
        case B::Loaf: case B::SideRest: case B::Curl: case B::Roll: return .05f;
        case B::Lie: case B::Daydream: case B::Slack: case B::SlowBlink: return .25f;
        case B::Puff: return 1;
        case B::Pounce: case B::TailPounce: case B::Shake: return .9f;
        case B::Stretch: case B::Scratch: case B::EarsBack: return .7f;
        default: return rest;
        }
    }
    void tick(const Support& support,Behavior action,float attention,bool walking,double dt) {
        const float air=support.grounded?0.f:.95f;
        const float work=std::max({effort(action),air,walking?.55f:0.f});
        pull(trunk_,work,dt);
        pull(neck_,std::min(1.f,work+.45f*attention),dt);
        // A pair of legs that carries more than half of the weight strains.
        pull(legs_[0],std::max(air,std::min(1.f,.5f*work+.55f*support.fore())),dt);
        pull(legs_[1],std::max(air,std::min(1.f,.5f*work+.55f*support.hind())),dt);
    }
    float trunk() const {return float(trunk_.x);}
    float neck() const {return float(neck_.x);}
    float chest() const {return .5f*float(trunk_.x+legs_[0].x);}
    float pelvis() const {return .5f*float(trunk_.x+legs_[1].x);}
    // How far loose flesh trails, relative to a cat at rest.
    float slack() const {return std::clamp(1+.6f*(rest-trunk()),.6f,1.25f);}
};
} // namespace paw::npr
