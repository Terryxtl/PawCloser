#pragma once
#include "../gestures.hpp"
#include "behavior_pose.hpp"
#include "idle.hpp"

namespace paw::npr {
// The answer to a gesture: the one in progress, the one kept waiting and how
// either of them looks.
struct Reply {
    static constexpr int fiveTicks=384,petTicks=240;
    Gesture response=Gesture::None;
    Cue pending{};
    int responseTick=0,pawSide=0,pendingTicks=0;
    Vec palm{};

    int length() const {
        switch(response) {
        case Gesture::Five: return fiveTicks;
        case Gesture::Wave: return 408;
        case Gesture::Pinch: return 300;
        case Gesture::Heart: return 360;
        case Gesture::Pounce: return 336;
        default: return petTicks;
        }
    }
    void respond(Cue cue,bool rim) {
        response=cue.action;
        pawSide=cue.target.x>0;
        // Latch the contact. Later tracking only changes the gaze.
        palm={(pawSide?82.f:-82.f)+10*float(cue.target.x),
              (rim?267.f:246.f)-(rim?9:12)*float(cue.target.y),rim?132.f:154.f};
    }
    // Keep a confirmed request for ten seconds.
    void keep(Cue cue) {pending=cue;pendingTicks=10*240;}
    // End a finished response and drop a request that waited too long.
    void expire() {
        if(responseTick==length()) {
            responseTick=0;response=Gesture::None;
        }
        if(pendingTicks && --pendingTicks==0) pending={};
    }
    void cancelWaiting() {
        pending={};pendingTicks=0;
        if(!responseTick) response=Gesture::None;
    }
    void reset() {pending={};response=Gesture::None;responseTick=pendingTicks=0;}
    // `focus` is how closely the cat watches and `lookX` where its head points.
    void pose(Scene& scene,float focus,float lookX,const Idle& idle,bool snatch,bool onRim) const {
        auto& p=scene.pose;
        float t=float(responseTick)/length();
        float sign=pawSide?1.f:-1.f;
        // The near ear picks up a moving finger before the head catches up.
        float press=response==Gesture::Pet?ease(t/.32f)*ease((1-t)/.42f):0;
        focus*=1-press;
        p.tilt-=.105f*lookX*focus;
        p.ears[0]-=.32f*p.gazeX*focus;
        p.ears[1]+=.32f*p.gazeX*focus;
        if(responseTick && (response==Gesture::Five || response==Gesture::Wave || response==Gesture::Pinch))
            raisePaw(p,t,sign,snatch,onRim);
        else if(response==Gesture::Pet) enjoy(p,t,sign,press,idle);
        else if(responseTick) react(scene,t,sign);
    }
private:
    // A high five, a wave or a poke at a finger.
    void raisePaw(Posture& p,float t,float sign,bool snatch,bool onRim) const {
        auto& paw=p.paw[pawSide];
        // Gather beside the cheek, then strike a fixed palm plane.
        // The elbow gives slightly on contact before the wrist folds.
        float brace=ease(t/.16f)*ease((1-t)/.18f);
        // Leave and return slowly, so the forearm clears the folded thigh.
        float lift=ease(std::pow(t/.38f,1.5f))*ease(std::pow((1-t)/.33f,1.5f));
        float open=ease((t-.16f)/.19f)*ease((.87f-t)/.23f);
        float hit=ease((t-.30f)/.11f)*ease((.72f-t)/.135f);
        float snap=ease((t-.31f)/.10f)*ease((.49f-t)/.08f);
        bool wave=response==Gesture::Wave,probe=response==Gesture::Pinch;
        if(wave || probe) hit=snap=0;
        // Eager on the way up, pleased at the touch and wary of a finger.
        p.eyes.wide+=.7f*brace;p.eyes.spark+=.5f*brace;
        p.eyes.smile+=.75f*(wave?open:probe?0.f:hit);
        p.eyes.cross+=.9f*(probe?open:0.f);
        float forward=ease((t-.148f)/.12f)*ease((.90f-t)/.16f);
        // The seated paw travels farther. Clear the chest before passing the shoulder.
        float rise=onRim?lift:lift*(.25f+.75f*lift);
        paw.x+=(palm.x-paw.x)*lift-sign*9*(open-hit);
        paw.y+=(palm.y-30-paw.y)*rise+30*hit+4*snap;
        paw.z+=(palm.z-paw.z-34)*forward+29*hit+5*snap-5*(lift-open);
        auto& wrist=p.articulation[pawSide];
        wrist.presentPad=lift;
        wrist.tuck*=1-hit;
        wrist.pitch=.46f*(lift-open);
        wrist.roll=-sign*.16f*open;
        if(wave) {
            float sweep=open*std::sin(4*pi*ease((t-.22f)/.56f));
            paw.x+=sign*16*sweep;
            paw.y+=9*open;
            wrist.roll+=.32f*sweep;
        }
        if(probe) {
            float poke=ease((t-.36f)/.14f)*ease(((snatch?.56f:.75f)-t)/(snatch?.05f:.19f));
            if(snatch) {
                // Touch, think better of it and lean away from the finger.
                float recoil=ease((t-.50f)/.08f)*ease((1-t)/.34f);
                p.lean-=11*recoil;p.nod-=.09f*recoil;
                for(auto& ear:p.ears) ear-=.9f*recoil;
                paw.z-=16*recoil*open;
            }
            paw.y-=28*open;
            paw.z+=31*poke;
            wrist.pitch+=.35f*open;
        }
        for(int i=0;i<4;i++) {
            wrist.toe[i].curl=.5f*(lift-open)+(probe && i!=1?.42f*open:0);
            wrist.toe[i].splay=(i-1.5f)*.13f*(wave?open:hit);
        }
        p.balance-=sign*11*brace;
        p.lean+=12*hit-6*brace;
        p.tilt+=sign*.21f*brace;
        p.nod+=.06f*brace-.16f*open+.07f*hit+.035f*snap;
        p.ears[pawSide]+=.42f*brace;
        p.gazeX+=.65f*brace*(sign*.8f-p.gazeX);
        p.gazeY+=.65f*brace*(-.34f-p.gazeY);
    }
    void enjoy(Posture& p,float t,float sign,float press,const Idle& idle) const {
        float rub=sign*press*(1-1.6f*ease((t-.29f)/.45f));
        p.blink=std::max(p.blink,ease(t/.19f)*ease((1-t)/.37f));
        p.eyes.smile+=press;
        p.nod-=.16f*press;
        p.lean+=10*press;
        p.tilt-=.32f*rub;
        p.yaw+=.23f*rub;
        // Too content to listen to the room.
        for(int i=0;i<2;i++) p.ears[i]-=idle.ears(i)*press;
        p.ears[pawSide]-=1.12f*press;
        p.ears[1-pawSide]-=.70f*press;
    }
    // The answers that keep the paws where they are, or move both.
    void react(Scene& scene,float t,float sign) const {
        auto& p=scene.pose;
        float amount=ease(t/.32f)*ease((1-t)/.31f);
        switch(response) {
        case Gesture::ThumbsUp:
            // Smile with the eyes, chin up, and let the tail stand and quiver.
            p.blink=std::max(p.blink,ease((t-.06f)/.22f)*ease((.94f-t)/.26f));
            p.eyes.smile+=amount;
            p.nod-=.16f*amount;p.tilt+=sign*.10f*amount;p.squash-=.035f*amount;
            raiseTail(p,amount);
            for(int i=2;i<6;i++) p.tail[i].sweep+=.09f*std::sin(2*pi*(9*t-.03f*i))*amount*amount;
            break;
        case Gesture::Peace: {
            p.tilt+=sign*.34f*amount;p.bend+=sign*.08f*amount;
            p.ears[pawSide]+=.55f*amount;
            p.gazeY-=.30f*amount;
            // A wink with the eye on the side of the hand.
            const float wink=ease((t-.34f)/.09f)*ease((.70f-t)/.10f);
            p.eyes.wide+=.6f*amount;p.eyes.smile+=.25f*amount+.60f*wink;p.eyes.spark+=.6f*amount;
            p.eyes.wink+=sign*wink;
            break;
        }
        case Gesture::Heart:
            p.blink=std::max(p.blink,ease((t-.04f)/.24f)*ease((.96f-t)/.24f));
            p.eyes.smile+=amount;
            // Keep the face above the taskbar.
            p.nod+=(.24f-.17f*scene.close)*amount;p.bend-=sign*.07f*amount;
            p.tilt-=sign*.15f*amount;
            scene.heart=ease((t-.2f)/.18f)*ease((1-t)/.24f);
            break;
        case Gesture::Fist: case Gesture::Pounce: {
            float spring=response==Gesture::Pounce?ease((t-.46f)/.12f)*ease((.91f-t)/.32f):0;
            float crouch=amount*(1-spring);
            p.chest+=.23f*crouch*(1-p.chest);
            p.head+=.32f*crouch*(1-p.head);
            p.shoulder-=(scene.close?.075f:.14f)*crouch;
            p.lean+=5*crouch+19*spring;
            // Shuffle the haunches before the leap.
            if(response==Gesture::Pounce)
                p.hipShift+=(scene.close?3:5)*std::sin(2*pi*7*t)*ease((t-.10f)/.10f)*ease((.46f-t)/.10f);
            p.eyes.wide+=-.35f*crouch+spring;p.eyes.smile+=.35f*crouch;p.eyes.spark+=.6f*spring;
            p.nod+=.18f*crouch-.13f*spring;
            for(auto& ear:p.ears) ear-=1.10f*crouch;
            for(int i=0;i<2;i++) {
                p.paw[i].y+=39*spring;
                p.paw[i].z+=35*spring*spring;
                p.articulation[i].presentPad+=.26f*spring*scene.close;
                p.articulation[i].pitch+=.32f*spring;
            }
            break;
        }
        default: break;
        }
    }
};
} // namespace paw::npr
