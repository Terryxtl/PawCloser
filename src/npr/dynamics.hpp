#pragma once
#include "balance_controller.hpp"
#include "body_dynamics.hpp"
#include "head_stabilizer.hpp"
#include "inertialization.hpp"
#include "muscle_tension.hpp"
#include "reach_guard.hpp"

namespace paw::npr {
// Everything with a memory between the authored pose and the bones. It runs on
// the contact clock and only moves the trunk and the neck, so planted and
// working paws keep their contacts. Drawing a frame reads it without changing it.
class Dynamics {
    Inertialization blend_;
    BalanceController balance;
    BodyDynamics body;
    HeadStabilizer head;
    MuscleTension tension;
    ReachGuard guard;
    bool perched=false;
    void move(Posture& p,float k) const {
        blend_.apply(p,k);
        balance.apply(p,k);
        body.apply(p,k);
        head.apply(p,k);
    }
public:
    struct Input {
        int source=0; // names the action that authors the pose
        Behavior action=Behavior::None;
        bool walking=false;
        const Scene* soon=nullptr; // the pose BalanceController::foresight ahead, if known
        const Scene* next=nullptr; // the pose ReachGuard::lead ticks ahead, if known
    };
    void tick(Scene scene,const Input& in,double dt) {
        // The picture cuts between the jump and the taskbar. Nothing carries over.
        if(scene.perched!=perched) {reset();perched=scene.perched;}
        auto& p=scene.pose;
        const Posture drawn=p;
        const bool lying=Settle::active(p);
        blend_.tick(p,in.source,dt);
        blend_.apply(p);
        const Support support(scene);
        balance.tick(in.soon?Support(*in.soon):support,dt);
        tension.tick(support,in.action,std::clamp(p.attention,0.f,1.f),in.walking,dt);
        balance.apply(p);
        body.tick(scene,support.grounded && !lying,tension.chest(),tension.pelvis(),float(dt));
        body.apply(p);
        head.tick(p,in.walking,tension.neck(),float(dt));
        Posture moved=drawn;
        move(moved,1);
        guard.tick(drawn,moved,in.next?&in.next->pose:nullptr);
    }
    void apply(Scene& scene,float strength=1) const {
        if(strength<=0) return;
        const Posture authored=scene.pose;
        move(scene.pose,strength);
        guard.apply(scene.pose,strength);
        // Only for what the guard did not foresee.
        ReachGuard::fit(authored,scene.pose);
        scene.give*=1+(tension.slack()-1)*strength;
    }
    const MuscleTension& muscles() const {return tension;}
    bool looking() const {return guard.looking();} // whether the next tick reads Input::next
    void reset() {
        blend_.reset();balance.reset();body.reset();head.reset();guard.reset();
    }
};
} // namespace paw::npr
