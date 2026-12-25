#pragma once
#include "../motion.hpp"
#include "motion.hpp"
#include "chance.hpp"

namespace paw::npr {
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
    // Dreams come in bursts of small jerks of one paw. They draw from their own
    // stream, so the wakeful channels stay as they are.
    Chance dreams;
    Pulse jerk{4.5f};
    int jerks=0,dreamer=0;
    void dream(bool asleep) {
        if(!asleep) {
            if(jerk.age<jerk.length) jerk.age+=float(dt);
            jerks=0;jerk.wait=std::max(jerk.wait,3.f);
            return;
        }
        if(!jerk.due(float(dt))) return;
        if(!jerks) {jerks=int(dreams(3,7.99f));dreamer=int(dreams(0,3.99f));}
        jerk.start(dreams(.13f,.24f),dreams(.45f,1.f));
        jerk.wait=--jerks?dreams(.02f,.20f):dreams(6,17);
    }
    // Passing moods of the lids and the tiny jumps of an eye that rests on
    // something. Both have streams of their own.
    Chance moods,jumps;
    float moodWait=5,moodLeft=0,jumpWait=.6f;
    EyeShape moodTo;
    Spring lids_[3];
    Point jump{};
    Spring jumpX,jumpY;
    void feel(bool asleep) {
        if(moodLeft>0 && (moodLeft-=float(dt))<=0) moodTo={};
        if(asleep) moodTo={},moodLeft=0;
        else if(moodLeft<=0 && (moodWait-=float(dt))<=0) {
            const float pick=moods();
            if(pick<.40f) {moodTo.smile=moods(.35f,.65f);moodTo.wide=-.10f;moodLeft=moods(1.6f,3.6f);} // content
            else if(pick<.72f) {moodTo.wide=moods(.6f,1.f);moodTo.spark=moods(.3f,.8f);moodLeft=moods(.8f,1.9f);} // curious
            else {moodTo.wide=moods(-.42f,-.25f);moodTo.smile=.10f;moodLeft=moods(2.f,4.5f);} // heavy
            moodWait=moods(4.f,11.f);
        }
        lids_[0].follow(moodTo.wide,moodTo.wide>0?13:5,dt);
        lids_[1].follow(moodTo.smile,6,dt);
        lids_[2].follow(moodTo.spark,6,dt);
        if((jumpWait-=float(dt))<=0) {
            jump={jumps(-.11f,.11f),jumps(-.09f,.09f)};
            jumpWait=jumps(.25f,1.5f);
        }
        jumpX.follow(asleep?0:jump.x,70,dt);
        jumpY.follow(asleep?0:jump.y,70,dt);
    }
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
        else if(pick<.58f) {gazeTo={chance(-.35f,.45f),chance(.62f,.90f)};gazeWait=chance(.9f,2.0f);}
        else if(pick<.66f) {gazeTo={-.72f,.70f};gazeWait=chance(.8f,1.6f);}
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
    explicit Idle(uint32_t seed=0xCA7u):chance(seed),
        dreams(seed^0x5EE9u),
        moods(seed^0xE1Eu),jumps(seed^0x3A7Cu) {}
    void tick(bool asleep) {
        breathe(asleep);blink();wander();settle();listen();dream(asleep);feel(asleep);
    }
    // The lungs fill faster than they empty, then pause.
    float breath() const {
        float u=breathAge/breathLength;
        return 2*breathSize*ease(u/.40f)*(1-ease((u-.42f)/.44f))-1;
    }
    float lids() const {return lid.shape(lid.length>.5f?.42f:.36f);}
    float ears(int i) const {return ear[i].shape(ear[i].length>.5f?.35f:.30f);}
    // The tail shapes both. See TailLife.
    float flick() const {return tip.age==0?tip.size:0;} // on the tick it starts
    float swing() const {return sway;}
    float twitch(int paw) const {return paw==dreamer?jerk.shape(.35f):0;}
    EyeShape mood() const {
        EyeShape e;
        e.wide=float(lids_[0].x);e.smile=float(lids_[1].x);e.spark=float(lids_[2].x);
        return e;
    }
    Point fidget() const {return {jumpX.x,jumpY.x};}
    float shift() const {return float(weight.x);}
    float shifting() const {return float(weight.v);}
    float twist() const {return float(turn.x);}
    Point gaze() const {return gazeTo;}
    // Attention returns to the person after work or a visit.
    void greet() {gazeTo={0,0};gazeWait=chance(1.2f,2.4f);}
};
} // namespace paw::npr
