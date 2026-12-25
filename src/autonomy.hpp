#pragma once
#include "behavior.hpp"
#include <algorithm>
#include <array>
#include <random>

namespace paw {
class Autonomy {
    using B=Behavior;
    static constexpr int hz=240, count=int(B::Count);
    enum Need { Body, Rest, Seek, Play, Mood, Bond, Work };
    // Priority selector over sequences. Each sequence exclusively owns the
    // body until its final seated contact or the route controller takes over.
    struct Sequence { Need need; B steps[9]; };
    inline static constexpr Sequence trees[]={
        {Body,{B::Breath}}, {Body,{B::Blink}}, {Body,{B::EarFlick}},
        {Body,{B::Yawn}}, {Body,{B::LickPaw,B::WashFace}},
        {Body,{B::Groom}}, {Body,{B::Shake}}, {Body,{B::Scratch}},
        {Rest,{B::Sit}}, {Rest,{B::Lie,B::Loaf,B::Wake}},
        {Rest,{B::Lie,B::SideRest,B::Roll,B::Wake,B::Stretch}},
        {Rest,{B::Lie,B::Curl,B::Wake,B::Yawn,B::Stretch,B::Resume}},
        {Seek,{B::Look}}, {Seek,{B::Sniff}}, {Seek,{B::TrackMouse}},
        {Seek,{B::EarFlick,B::Look,B::Explore,B::Sniff,B::Crawl}},
        {Play,{B::TailPlay,B::TailPounce}}, {Play,{B::Knead}},
        {Play,{B::KeyPlay}}, {Play,{B::MousePlay}}, {Play,{B::Pounce}},
        {Mood,{B::Tilt}}, {Mood,{B::TailUp}}, {Mood,{B::Shy}},
        {Mood,{B::TailFlick}}, {Mood,{B::EarsBack}}, {Mood,{B::Puff}},
        {Bond,{B::Approach,B::Rub,B::WaitPet,B::SlowBlink,B::Return}},
        {Work,{B::Type,B::Slack,B::Resume}},
        {Work,{B::Daydream,B::Observe,B::Resume}}
    };
    // Nominal milliseconds for one complete cycle (travel uses watchdogs).
    inline static constexpr int duration[]={
        0,3100,360,700,3000,3400,3400,3800,1000,2300,
        2100,2200,5200,4600,4300,3200,1950,5000,
        3000,2300,2200,6200,5400,
        3000,1700,4200,1800,2200,1900,
        2200,2400,2600,1400,1900,1500,
        12000,3500,2400,3600,12000,
        2100,3200,4400,3000,1900
    };
    static_assert(sizeof(duration)/sizeof(int)==count);
    // The least quiet time before a sequence, also after the last input.
    static constexpr int pause=6*hz;
    // Mean rest is a quarter longer. Most of the day belongs to npr::Idle.
    static float rest(const AutonomyOptions& o) {
        return o.quiet?150.f:o.frequency<=0?120.f:o.frequency==1?45.f:12.f;
    }
public:
    // Factors near one. See npr/breeds.hpp for each cat.
    struct Personality {
        float curiosity=1.15f, playfulness=1.1f, affection=1, tempo=1, patience=1;
    };
    struct State {
        float energy=.75f, sleepiness=.25f, curiosity=.6f, activity=.35f,
              boredom=.25f, mood=.65f, affinity=.45f;
    };
private:
    State s;
    Personality cat;
    AutonomyOptions options;
    std::mt19937 rng;
    const Sequence* tree=nullptr;
    const Sequence* rehearsed=nullptr;
    B habit=B::None;
    std::array<int,count> cool{};
    std::array<B,4> recent{};
    B leaf=B::None;
    Style look;
    float speed=1;
    int step=0, elapsed=0, length=1, clock=0, wait=pause, mouse=0, nap=0;
    bool brief=false, cancelled=false, delegated=false, musicMode=false, keyboard=true;
    static float unit(float x){ return std::clamp(x,0.f,1.f); }
    static bool prone(B b){ return b>=B::Lie && b<=B::Roll; }
    static int cooldown(B b){
        if(b==B::Approach || b==B::Return) return 120*hz;
        if(b<=B::EarFlick) return 5*hz;
        return (b==B::Puff ? 90 : 18)*hz;
    }
    void update(){
        for(auto& t:cool) t=std::max(0,t-hz/4);
        const bool asleep=prone(leaf);
        const bool playing=tree && tree->need==Play;
        s.energy=unit(s.energy+(asleep?.012f:playing?-.004f:-.00035f));
        s.sleepiness=unit(s.sleepiness+(asleep?-.016f:.00042f));
        s.curiosity=unit(s.curiosity+(tree && tree->need==Seek?-.018f:.001f));
        s.activity+=((playing || musicMode?.85f:.12f)-s.activity)*.012f;
        s.boredom=unit(s.boredom+(leaf==B::None?.002f:-.003f));
        s.mood+=((playing?.97f:.55f)-s.mood)*.006f;
        s.affinity+=((tree && tree->need==Bond?1.f:.35f)-s.affinity)*.001f;
    }
    static bool usesDesk(const Sequence& t) {
        for(B b:t.steps) if(b==B::Type || b==B::KeyPlay || b==B::MousePlay) return true;
        return false;
    }
    bool allowed(const Sequence& t) const {
        const B first=t.steps[0];
        if(!options.enabled || (options.quiet && (t.need>=Play || first==B::Shake ||
            first==B::EarFlick || first==B::TrackMouse || t.steps[2]==B::Roll)) ||
            (t.need==Bond && !options.approach) ||
            (first==B::TrackMouse && !mouse) ||
            (!keyboard && usesDesk(t)) ||
            (musicMode && (t.need==Work || t.need==Rest))) return 0;
        return true;
    }
    float score(const Sequence& t) const {
        const B first=t.steps[0];
        if(!allowed(t)) return 0;
        for(B b:t.steps) if(cool[int(b)]) return 0;
        float value=0;
        switch(t.need){
        case Body: value=first==B::Yawn?.2f+s.sleepiness:.55f; break;
        case Rest: value=.15f+2*s.sleepiness+1-s.energy; break;
        case Seek: value=cat.curiosity*(.25f+s.curiosity)*(first==B::TrackMouse?12:1); break;
        case Play: value=cat.playfulness*(.12f+s.energy*(s.activity+s.boredom+s.mood)); break;
        case Mood: value=.16f+(first<=B::TailUp?s.mood:1-s.mood)*.65f; break;
        case Bond: value=cat.affection*(.5f+2*s.affinity+s.boredom); break;
        case Work: value=.4f+s.energy+s.activity; break;
        }
        if(habit!=B::None) for(B b:t.steps) if(b==habit) {value*=2.2f;break;}
        for(B b:recent) if(b==first) value*=.12f;
        return value;
    }
    void start(B b){
        leaf=b;
        elapsed=nap=0;
        length=1;
        look={};
        if(b==B::None) return;
        bool travel=b==B::Approach || b==B::Return;
        auto draw=[&]{return (rng()>>8)*(1.f/16777216);};
        // Never play an action twice the same way. Keep the variation small
        // around sleep, where a waiting request depends on its length.
        float spread=travel?0.f:prone(b) || b==B::Wake?.05f:.13f;
        float pace=1+spread*(2*draw()-1);
        look.vigor=.84f+.30f*draw();
        look.sway=.24f*(2*draw()-1);
        look.mirror=draw()<.5f;
        length=int(duration[int(b)]*.24f*pace/(travel?1.f:cat.tempo*speed)+.5f);
        // Stay asleep at the still middle of the pose until something calls.
        if(b==B::Curl || b==B::SideRest) nap=brief?2*hz:int(hz*(40+80*draw()));
    }
    void choose(){
        if(rehearsed){
            tree=rehearsed;
            rehearsed=nullptr;
            brief=true;
            step=0;
            start(tree->steps[0]);
            return;
        }
        float total=0;
        for(auto& t:trees) total+=score(t);
        float draw=(rng()>>8)*(1.f/16777216)*total;
        for(auto& t:trees){
            float weight=score(t);
            if(draw<weight){
                tree=&t;
                step=0;
                // Record history only when the host actually starts the leaf.
                start(t.steps[0]);
                return;
            }
            draw-=weight;
        }
        wait=hz;
    }
    void finish(){
        tree=nullptr;
        brief=cancelled=delegated=false;
        start(B::None);
        wait=std::max(pause,int(hz*rest(options)*cat.patience*(.75f+(rng()%1000)*.001f)));
    }
    friend struct AutonomyTest;
public:
    explicit Autonomy(unsigned seed=0xCA7u):rng(seed){}
    State state() const { return s; }
    void personality(Personality p){
        for(float* v:{&p.curiosity,&p.playfulness,&p.affection,&p.tempo,&p.patience})
            *v=(*v>=.5f && *v<=2.f)?*v:1.f;
        cat=p;
    }
    // Sequences containing this leaf are picked more often.
    void favour(B b){habit=b;}
    void configure(AutonomyOptions o){
        options=o;
        if(tree && (!o.enabled || (tree->need==Bond && !o.approach) ||
            (o.quiet && !allowed(*tree)))) cancelled=true;
    }
    void activity(bool pointer=false){
        interrupt();
        if(pointer) mouse=10*hz;
        s.activity=unit(s.activity+.1f);
        s.curiosity=unit(s.curiosity+.04f);
        s.affinity=unit(s.affinity+.002f);
        s.boredom=unit(s.boredom-.03f);
        s.mood=unit(s.mood+.005f);
        s.sleepiness=unit(s.sleepiness-.01f);
    }
    void forgetPointer(){mouse=0;}
    // For offline review. Play the whole sequence containing a leaf at the
    // next opportunity, with its real entry and exit but only a short nap.
    bool rehearse(B b){
        for(auto& t:trees) for(B s:t.steps) if(s==b && b!=B::None){
            rehearsed=&t;
            wait=0;
            return true;
        }
        return false;
    }
    void withdraw(){
        if(tree && !step && !elapsed){
            tree=nullptr;
            brief=cancelled=delegated=false;
            start(B::None);
            wait=pause;
        }
    }
    // Input may postpone the next sequence but never brings it forward.
    void interrupt(){
        if(tree) cancelled=delegated=true;
        wait=std::max(wait,pause);
    }
    void reset(){
        tree=rehearsed=nullptr;
        brief=cancelled=delegated=musicMode=false;
        start(B::None);
        clock=mouse=step=0;
        wait=pause;
        cool.fill(0);
        recent.fill(B::None);
        s={};
    }
    B current() const { return leaf; }
    float phase() const { return float(elapsed)/length; }
    Style style() const { return look; }
    // Applies from the next leaf on.
    void tempo(float value) { speed=std::clamp(value,.5f,2.f); }
    bool napping() const { return nap && elapsed==length/2; }
    // Without permission to use the desk nothing that touches it may start.
    void tick(bool ready,bool atRim,bool music=false,bool keys=true){
        musicMode=music;
        keyboard=keys;
        if(mouse) --mouse;
        if(++clock==hz/4){
            clock=0;
            if(options.enabled || tree) update();
        }
        if(!tree){
            if(wait) --wait;
            if(!wait && ready && !atRim && options.enabled) choose();
            return;
        }
        if(music && (tree->need==Rest || tree->need==Work)) cancelled=true;
        if(!step && !elapsed){
            std::rotate(recent.begin(),recent.begin()+1,recent.end());
            recent.back()=leaf;
        }
        if(napping()){
            if(cancelled || !ready) nap=0;
            else {--nap;return;}
        }
        ++elapsed;
        // Travel is a request. Workbench owns uninterrupted strides and turns.
        if(leaf==B::Approach){
            if(!cancelled && (!atRim || !ready) && elapsed<length) return;
            if(!atRim) cancelled=true;
        } else if(leaf==B::Return){
            if(!delegated && (!ready || atRim) && elapsed<length) return;
        } else if(elapsed<length) return;

        cool[int(leaf)]=cooldown(leaf)+clock;
        B next=tree->steps[++step];
        if(cancelled || !ready || (tree->need==Bond && !atRim)){
            if(prone(leaf)) next=B::Wake;
            else if(tree->need==Bond && leaf!=B::Return && !delegated) next=B::Return;
            else next=B::None;
            cancelled=true;
        }
        if(next==B::None) finish();
        else start(next);
    }
};
} // namespace paw
