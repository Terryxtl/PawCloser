#pragma once
#include "../motion.hpp"
#include "motion.hpp"

namespace paw::npr {
// Small seeded generator. It is copied with the workbench, so a replay from
// the same state draws the same life at any refresh rate.
class Chance {
    uint32_t state;
public:
    explicit Chance(uint32_t seed):state(seed*2654435761u|1u) {}
    float operator()() {
        state^=state<<13;state^=state>>17;state^=state<<5;
        return float(state>>8)*(1.f/16777216);
    }
    float operator()(float a,float b) {return a+(b-a)*(*this)();}
};

// What a cat does between actions. Every channel has its own clock and draws
// its next event when the last one ends, so two waits never look the same.
class Idle {
    static constexpr double dt=1./240;
    struct Pulse {
        float wait,length=1,age=1,size=0;
        // Quick out, slower back.
        float shape(float rise) const {
            float u=age/length;
            return u>=1?0.f:size*ease(u/rise)*(1-ease((u-rise)/(1-rise)));
        }
        void start(float seconds,float amount) {length=seconds;age=0;size=amount;}
        bool due(float step) {
            if(age<length) {age+=step;return false;}
            return (wait-=step)<=0;
        }
    };
    Chance chance;
    Pulse lid{1.8f},ear[2]={{2.6f},{4.3f}},tip{3.1f};
    bool again=false;
    float breathAge=0,breathLength=2.4f,breathSize=1;
    int sigh=9;
    float weightWait=3.5f,weightTo=0,turnTo=0;
    Spring weight,turn;
    float gazeWait=1.1f,sway=0,swayRate=2.1f;
    Point gazeTo{0,.05};
    void breathe(bool asleep) {
        breathAge+=float(dt);
        if(breathAge<breathLength) return;
        breathAge=0;
        breathLength=chance(2.1f,2.9f)*(asleep?1.35f:1.f);
        breathSize=chance(.85f,1.15f)*(asleep?1.45f:1.f);
        if(--sigh<=0) {
            // One deep breath that lets the shoulders drop.
            sigh=int(chance(11,19));
            breathSize=2.3f;breathLength=3.4f;
        }
    }
    void blink() {
        if(!lid.due(float(dt))) return;
        float kind=again?1:chance();
        again=!again && kind>.84f;
        if(kind<.13f) lid.start(chance(.75f,1.05f),1); // content, slow
        else lid.start(chance(.19f,.24f),1);
        lid.wait=again?.13f:chance(1.7f,3.6f)+chance(0,3.2f);
    }
    // Most of the time look at the person. Between glances the eyes rest on
    // the keys, the mouse, something to the side or nothing at all.
    void wander() {
        if((gazeWait-=float(dt))>0) return;
        float pick=chance();
        float side=chance()<.5f?-1.f:1.f;
        if(pick<.42f) {gazeTo={chance(-.12f,.12f),chance(-.10f,.12f)};gazeWait=chance(2.2f,4.8f);}
        else if(pick<.58f) {gazeTo={chance(-.45f,.35f),chance(.62f,.90f)};gazeWait=chance(.9f,2.0f);}
        else if(pick<.66f) {gazeTo={.72f,.70f};gazeWait=chance(.8f,1.6f);}
        else if(pick<.88f) {gazeTo={side*chance(.45f,.95f),chance(-.25f,.20f)};gazeWait=chance(1.1f,2.6f);}
        else {gazeTo={side*chance(.10f,.40f),chance(-.70f,-.45f)};gazeWait=chance(1.8f,3.4f);}
        // Large shifts of attention usually come with a blink.
        if(lid.age>=lid.length && lid.wait>.5f && chance()<.30f) lid.wait=.05f;
    }
    void settle() {
        if((weightWait-=float(dt))<=0) {
            weightWait=chance(5.5f,12.f);
            float side=weightTo>0?-1.f:1.f;
            weightTo=chance()<.25f?0.f:side*chance(.45f,1.f);
            turnTo=chance(-1.f,1.f);
        }
        weight.follow(weightTo,2.1,dt);
        turn.follow(turnTo,1.6,dt);
    }
    void listen() {
        for(int i=0;i<2;i++) {
            if(!ear[i].due(float(dt))) continue;
            bool flick=chance()<.55f;
            ear[i].start(flick?chance(.22f,.34f):chance(.9f,1.8f),
                         flick?chance(.8f,1.5f):chance(-.75f,.55f));
            ear[i].wait=chance(2.4f,9.f);
        }
        if(tip.due(float(dt))) {
            tip.start(chance(.45f,.8f),(chance()<.5f?-1.f:1.f)*chance(.5f,1.f));
            tip.wait=chance(1.8f,7.f);
        }
        sway+=float(dt)*swayRate;
        if(sway>2*pi) {sway-=2*pi;swayRate=chance(1.2f,2.5f);}
    }
public:
    explicit Idle(uint32_t seed=0xCA7u):chance(seed) {}
    void tick(bool asleep) {
        breathe(asleep);blink();wander();settle();listen();
    }
    // The lungs fill faster than they empty, then pause.
    float breath() const {
        float u=breathAge/breathLength;
        return 2*breathSize*ease(u/.40f)*(1-ease((u-.42f)/.44f))-1;
    }
    float lids() const {return lid.shape(lid.length>.5f?.42f:.36f);}
    float ears(int i) const {return ear[i].shape(ear[i].length>.5f?.35f:.30f);}
    float flick() const {return tip.shape(.30f);}
    float drift() const {return .11f*std::sin(sway);}
    float shift() const {return float(weight.x);}
    float twist() const {return float(turn.x);}
    Point gaze() const {return gazeTo;}
    // Attention returns to the person after work or a visit.
    void greet() {gazeTo={0,0};gazeWait=chance(1.2f,2.4f);}
};
} // namespace paw::npr
