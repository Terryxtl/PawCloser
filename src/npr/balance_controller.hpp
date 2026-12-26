#pragma once
#include "quiet.hpp"
#include "support_solver.hpp"

namespace paw::npr {
// Moves the trunk over the paws that carry it. It works from the pose a moment
// ahead, so the weight is on its way before a paw lifts. The paws stay where
// they are.
class BalanceController {
    static constexpr float gain=.9f,most=4,rate=14;
    Spring side,along;
    float held[2]{}; // the last goals with the weight fully borne
public:
    // How far ahead the pose should be, in seconds: the lag of the spring.
    static constexpr float foresight=2/rate;
    // The authored pose goes in, without this correction, so there is no loop.
    void tick(const Support& soon,double dt) {
        auto lean=[&](Spring& s,float& last,float off) {
            const float wanted=-most*std::tanh(gain*off/most);
            // With little underfoot the centre of pressure says little, so stay
            // with the last goal. A jump has no use for one.
            const float goal=!soon.grounded?0:soon.borne<1?last+(wanted-last)*soon.borne:wanted;
            if(!soon.grounded || soon.borne>=1) last=goal;
            s.follow(goal,rate,dt);
            quiet(s,goal);
        };
        lean(side,held[0],soon.off.x);
        lean(along,held[1],soon.off.z);
    }
    // `balance` leans the chest and the pelvis apart, so the hips go twice as far.
    void apply(Posture& p,float k=1) const {
        p.balance+=k*float(side.x);
        p.hipShift+=2*k*float(side.x);
        p.lean+=k*float(along.x);
    }
    void reset() {*this={};}
};
} // namespace paw::npr
