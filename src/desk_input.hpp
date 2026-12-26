#pragma once
#include "motion.hpp"
#include "board.hpp"

namespace paw {
enum class DeskSound { Silent, Tap, Click, Wheel };
struct MouseChange {
    int dx=0,dy=0;
    unsigned down=0,up=0; // left, right, middle, X1, X2
    int wheel=0;
};

class DeskInput {
    static constexpr double dt=1./240;
    bool pending=false;
    KeyCue targetKey{},stroke[2]{};
    int next=0,cooldown=0;
    bool audible[2]{};
    int mouseTicks=0,cueTicks=0;
    unsigned held=0;
    int clicks=0,debounce=0;
    int wheel=0;
    double drift=0; // recent movement during keystrokes, in counts
    double dx=0,dy=0;
    Point target{};
    Spring horizontal,depth,pressure,ear;
    DeskSound sound=DeskSound::Silent;
    bool pointing() const {return mouseTicks || held || clicks || wheel;}
    // A named key on the mouse side that the free paw cannot take over. The
    // mouse finishes its clicks before it is let go for one.
    bool recalled() const {
        return pending && targetKey.legend && board->cap(targetKey.key).x<=crossing && !clicks && !wheel;
    }
public:
    const Board* board=&Board::compact();
    // In private mode the real key cannot influence the landing.
    static constexpr Key pads[2]={{3,8},{2,4}};
    static constexpr int length=64;
    // How far the mouse slides away from the keyboard and towards it.
    static constexpr double slideOut=9,slideIn=5;
    // Counts of movement during keystrokes that tell a hand from a shaken desk.
    static constexpr double deliberate=24;
    // While one paw holds the mouse, the other takes the keys down to here.
    static constexpr float crossing=0;
    int age[2]={length,length};
    bool striking() const {return age[0]<length || age[1]<length;}
    bool busy() const {return pending || striking() || pointing();}
    bool wantsMouse() const {return pointing() && !recalled();}
    KeyCue cue(int i) const {return stroke[i];}
    void tap(KeyCue cue={}) {
        targetKey=cue;
        pending=true;
        cueTicks=22;
        // Both hands are at the keyboard. A held button brings the paw back.
        if(recalled()) mouseTicks=0;
    }
    void mouse(MouseChange m) {
        held=(held|m.down)&~m.up;
        if(!m.dx && !m.dy && !m.down && !m.wheel) return;
        // Typing may shake the mouse. That does not call a paw to it.
        if(!m.down && !m.wheel && !pointing() && (pending || cooldown)) {
            drift+=std::abs(double(m.dx))+std::abs(double(m.dy));
            if(drift<deliberate) return;
        }
        drift=0;
        if(m.down || m.wheel) {
            for(unsigned bits=m.down;bits;bits&=bits-1)
                clicks=std::min(4,clicks+1);
            if(m.wheel) wheel=m.wheel>0?1:-1;
        }
        cueTicks=22;
        mouseTicks=300;
        dx=std::clamp(dx+m.dx,-160.,160.);
        dy=std::clamp(dy+m.dy,-160.,160.);
    }
    void suppressTyping() {
        pending=false;
        targetKey={};
        // Revocation must also remove a visible landing and its legend.
        for(int i=0;i<2;++i) if(stroke[i].legend) {
            stroke[i]={};
            age[i]=length;
        }
        audible[0]=audible[1]=false;
        if(sound==DeskSound::Tap) sound=DeskSound::Silent;
    }
    void cancel() {
        pending=false;
        targetKey={};
        held=0;
        clicks=0;
        wheel=mouseTicks=cueTicks=0;
        dx=dy=drift=0;
        debounce=0;
    }
    // `spare` says that the paw of the mouse is back and may strike too.
    void tick(bool ready,bool gripping,bool spare) {
        if(cooldown) --cooldown;
        drift=std::max(0.,drift-1);
        for(int i=0;i<2;i++) {
            if(age[i]==length) continue;
            if(++age[i]==29 && audible[i]) sound=DeskSound::Tap;
            if(age[i]==length) stroke[i]={};
        }
        if(ready && pending && !cooldown) {
            const bool oneHanded=pointing() || !spare;
            int hand=targetKey.legend?int(board->cap(targetKey.key).x>(oneHanded?crossing:0)):
                     oneHanded?1:next;
            // Adjacent central keys must not bring both paws together.
            auto other=stroke[1-hand];
            bool crowded=targetKey.legend && other.legend &&
                         std::abs(board->cap(targetKey.key).x-board->cap(other.key).x)<36;
            if(age[hand]==length && !crowded && (hand || spare)) {
                age[hand]=0;
                stroke[hand]=targetKey;
                targetKey={};
                audible[hand]=true;
                next=1-hand;
                pending=false;
                cooldown=length/2;
            }
        }
        if(mouseTicks && gripping) --mouseTicks;
        // Keep even a down/up pair between two frames until the paw lands.
        if(debounce) --debounce;
        if(gripping && !debounce && (clicks || wheel)) {
            sound=clicks?DeskSound::Click:DeskSound::Wheel;
            pressure.v=clicks?85:45;
            if(clicks) --clicks;
            else {dy+=wheel*65;wheel=0;}
            debounce=16;
        }
        pressure.follow(held?.6:0,36,dt);
        // The keyboard is close on one side. The other side is open desk.
        target.x=std::clamp(target.x+dx*.11,-slideOut,slideIn);
        target.y=std::clamp(target.y+dy*.18,-7.,7.);
        if(!wantsMouse()) target={};
        horizontal.follow(target.x,38,dt);
        depth.follow(target.y,38,dt);
        dx=dy=0;
        ear.follow(cueTicks?.65:0,50,dt);
        if(cueTicks) --cueTicks;
    }
    double offset(int i) const {return -.17+.38*age[i]/length;}
    Point movement() const {
        return {std::clamp(horizontal.x,-slideOut,slideIn),std::clamp(depth.x,-9.,9.)};
    }
    double push() const {return std::clamp(pressure.x,0.,1.);}
    double perk() const {return ear.x;}
    DeskSound takeSound() {
        auto s=sound;
        sound=DeskSound::Silent;
        return s;
    }
};
} // namespace paw
