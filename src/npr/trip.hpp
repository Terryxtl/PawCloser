#pragma once
#include "breeds.hpp"
#include "visit.hpp"

namespace paw::npr {
// A move of the body, stretched or shortened to the pace of the cat.
inline int paced(const Breed& breed,int ticks) {return breed.pace==1?ticks:int(ticks*breed.pace+.5f);}

// The way from the seat to the rim of the taskbar and back.
struct Trip {
    // Only the stand plays in both directions. Walks always advance, joining
    // the other track through a complete turn. A leap always lands behind the
    // taskbar, and the way home starts with another one from there.
    enum class Move { Desk, Rise, Out, Leap, Climb, Rim, Drop, Bound, TurnHome, Home, TurnOut, Sit, Settle };
    Move move=Move::Desk;
    int node=0,elapsedTicks=0;
    // The desktop measures the way down. Changes wait until the next leap.
    float below=Visit::usual,drop=Visit::usual;
    bool toRight=false,right=false;
    int outings=0;
    // Shorter return strides and small turning steps use a quicker cadence.
    static constexpr int pivotStride=Route::pivotTicks,stand=126;
    int duration(const Breed& breed) const {
        switch(move) {
        case Move::Rise: case Move::Sit: return stand;
        case Move::Settle: return paced(breed,Route::settleTicks);
        case Move::Out: case Move::Home: return paced(breed,Route::strideTicks(node,move==Move::Home));
        case Move::Leap: return Visit::leapTicks(drop);
        case Move::Climb: return Visit::climbTicks;
        case Move::Drop: return Visit::dropTicks;
        case Move::Bound: return Visit::boundTicks(drop);
        case Move::TurnHome: case Move::TurnOut: return Route::turnSteps(node)*paced(breed,pivotStride);
        default: return 0;
        }
    }
    // One tick towards the taskbar while `called`, or home otherwise. True at
    // the moment a cat still being called reaches the rim.
    bool travel(bool called,const Breed& breed) {
        bool arrived=false;
        if(elapsedTicks==duration(breed)) {
            // Re-read the latest intent only after the final contact.
            switch(move) {
            case Move::Desk: if(called) {move=Move::Rise;right=toRight;++outings;} break;
            case Move::Sit: case Move::Settle: move=called?Move::Rise:Move::Desk; break;
            case Move::Leap: case Move::Drop: move=called?Move::Climb:Move::Bound; break;
            case Move::Climb:
                move=called?Move::Rim:Move::Drop;
                arrived=called;
                break;
            case Move::Rim: if(!called) move=Move::Drop; break;
            case Move::Out: ++node; [[fallthrough]];
            case Move::Rise: case Move::TurnOut:
                if(called) move=node==Route::count?Move::Leap:Move::Out;
                else move=node==0?Move::Sit:Move::TurnHome;
                break;
            case Move::Bound: move=called?Move::TurnOut:Move::Home; break;
            case Move::Home: --node; [[fallthrough]];
            case Move::TurnHome:
                // Turn into the seat, or stay on all fours to leave again.
                move=called?Move::TurnOut:node==0?Move::Settle:Move::Home;
                break;
            }
            elapsedTicks=0;
            if(move==Move::Leap || move==Move::Bound) drop=below;
        }
        if(move!=Move::Desk && move!=Move::Rim) ++elapsedTicks;
        return arrived;
    }
    float phase(const Breed& breed) const {
        if(move==Move::TurnHome || move==Move::TurnOut) return float(elapsedTicks)/paced(breed,pivotStride);
        if(move==Move::Home || move==Move::Out) return float(elapsedTicks)/duration(breed);
        return 0;
    }
    void pose(Scene& scene,const Breed& breed) const {
        const float clock=float(elapsedTicks);
        float t=clock/std::max(1,duration(breed));
        scene.speed=1/breed.pace;
        scene.variation={7.3f*float(outings%512),1};
        switch(move) {
        case Move::Desk: Route::sample(scene,0); break;
        case Move::Rise: {
            Route::sample(scene,t);
            float gather=16*t*t*(1-t)*(1-t);
            scene.pose.tilt+=.16f*gather;
            scene.pose.nod-=.10f*gather;
            scene.pose.lean+=7*gather;
            break;
        }
        case Move::Sit: Route::sample(scene,1-t,false,true); break;
        case Move::Settle: Route::settle(scene,t*Route::settleTicks/240); break;
        case Move::Out: Route::sample(scene,1+node+t); break;
        case Move::Leap: Visit::leap(scene,clock,drop); break;
        case Move::Climb: Visit::climb(scene,clock); break;
        case Move::Rim: Visit::rim(scene); break;
        case Move::Drop: Visit::drop(scene,clock); break;
        case Move::Bound: Visit::bound(scene,clock,drop); break;
        case Move::Home: Route::sample(scene,1+Route::count-node+t,true); break;
        case Move::TurnHome: case Move::TurnOut:
            Route::pivot(scene,node,phase(breed),move==Move::TurnHome);
            break;
        }
        if(right) {
            mirror(scene.pose);
            scene.root.origin.x=-scene.root.origin.x;
            scene.root.heading=-scene.root.heading;
        }
    }
    // The pose a little later, as far as the move under way is sure to last.
    Scene later(float seconds,const Breed& breed,double now=0) const {
        Trip t=*this;
        t.elapsedTicks=std::min(duration(breed),elapsedTicks+int(240*seconds+.5f));
        Scene scene;
        scene.clock=now+seconds; // the sway of the walk runs on it
        t.pose(scene,breed);
        return scene;
    }
    // Back to the seat at once. The measured taskbar stays.
    void reset() {move=Move::Desk;node=elapsedTicks=0;}
    // Away from the seat, or on the way back to it.
    bool away() const {return move!=Move::Desk;}
    // Off the desk: in the air, behind the taskbar or on it.
    bool aloft() const {return move>=Move::Leap && move<=Move::Bound;}
    bool turning() const {return move==Move::TurnHome || move==Move::TurnOut;}
    bool walking() const {return move==Move::Out || move==Move::Home || turning();}
    bool homeward() const {return move==Move::Home || move==Move::TurnHome;}
    // The head has just come up over the taskbar.
    bool crested() const {return move==Move::Climb && elapsedTicks==Visit::climbTicks;}
    // One on the way out, zero on the way home and smooth in between.
    float outward(const Breed& breed) const {
        float t=ease(float(elapsedTicks)/std::max(1,duration(breed)));
        switch(move) {
        case Move::Rise: return t;
        case Move::Sit: return 1-t;
        // Wait until the head has swung over to the other side.
        case Move::TurnOut: return ease(1.6f*t-.6f);
        case Move::TurnHome: return 1-ease(1.6f*t-.6f);
        case Move::Out: case Move::Leap: return 1;
        default: return 0;
        }
    }
    // What a turn on the floor swings the tail by.
    double whirl(const Breed& breed) const {
        double sweep=0;
        if(turning())
            sweep-=(right?-1.1:1.1)*Route::whirl(node,phase(breed),move==Move::TurnHome);
        if(move==Move::Settle) sweep-=(right?-1.1:1.1)*Route::settleWhirl(float(elapsedTicks)/duration(breed)*Route::settleTicks/240);
        return sweep;
    }
    // Ticks of turning before a call can be answered by leaving.
    int turnDelay(const Breed& breed) const {
        // A call during a turn may need a second turn before it can leave.
        int wait=0;
        if(turning()) wait=duration(breed)-elapsedTicks;
        if(move==Move::TurnHome) wait+=duration(breed);
        if(move==Move::Home) wait=duration(breed)-elapsedTicks+Route::turnSteps(node-1)*paced(breed,pivotStride);
        return wait;
    }
    // And for a longer jump down, or one that has to finish first.
    int jumpDelay(const Breed& breed) const {
        int wait=std::max(0,Visit::leapTicks(below)-Visit::leapTicks(Visit::usual));
        // A call on the way down or up to the desk finishes that jump first.
        if(move==Move::Drop || move==Move::Bound || move==Move::Settle) wait+=duration(breed)-elapsedTicks;
        return wait;
    }
};
} // namespace paw::npr
