#pragma once
#include "../desk_input.hpp"
#include "deck.hpp"
#include "mouse.hpp"
#include "route.hpp"

namespace paw::npr {
// Key and mouse work of the two forepaws.
struct DeskPaws {
    double beat=0;
    int activeKey[2]={0,-1};
    static constexpr int lowerTicks=36;
    int keyboardLift=lowerTicks,linger=0; // the demo starts mid-stroke
    // A reach and its release are separate complete motions.
    bool reaching=false,liveGrip=false;
    float mousePhase=0;
    Vec mouseOffset{};
    Spring dragX,dragY; // The body trails the mouse.

    bool keying() const {return activeKey[0]>=0 || activeKey[1]>=0;}
    // Both paws have left the desk.
    bool floored() const {return !keyboardLift && mousePhase==0;}
    void reset() {
        activeKey[0]=activeKey[1]=-1;
        keyboardLift=linger=0;mousePhase=0;reaching=false;
    }
    // The demonstration phrase. `start` lets a new stroke begin.
    void type(bool start,double dt) {
        if(start || keying()) {
            beat=std::fmod(beat+dt,Phrase::period);
            for(int j=0;j<8;j++) {
                double offset=std::remainder(beat-Phrase::onset[j],Phrase::period);
                int& active=activeKey[j%2];
                if(start && offset>=-.17 && offset<-.17+dt) active=j;
                if(active==j && offset>=.21) active=-1;
            }
        }
    }
    // Move towards the mouse while it is wanted, and back again otherwise.
    void reachMouse(bool free,bool wanted,bool live,const DeskInput& input,double time,double dt) {
        float delta=float(dt/.42);
        if(mousePhase==0) liveGrip=live;
        if(mousePhase==0 || mousePhase==1)
            reaching=free && liveGrip==live && wanted;
        mousePhase=std::clamp(mousePhase+(reaching?delta:-delta),0.f,1.f);
        if(reaching) {
            auto m=input.movement();
            mouseOffset=liveGrip?Vec{float(m.x),0,float(m.y)}:
                Vec{6*std::sin(float(time)*4)-2,0,9*std::cos(float(time)*3)};
        }
    }
    void trail(double dt) {
        Vec pull=mouseOffset*mouseGrip();
        dragX.follow(pull.x,11,dt);
        dragY.follow(pull.z,11,dt);
    }
    // Bridge short gaps in a burst. Lift faster than the first strike
    // and settle on the same floor anchors used to stand up.
    void liftKeyboard(bool striking,bool called) {
        if(striking) {
            keyboardLift=std::min(lowerTicks,keyboardLift+2);
            linger=12;
        } else if(linger && !called && mousePhase==0) --linger;
        else keyboardLift=std::max(0,keyboardLift-1);
    }
    struct Reach {
        Key key{};
        float aim=0,land=0,drop=0;
        const wchar_t* legend=nullptr;
        bool active=false;
        Vec point{};        // the surface to meet
        bool deck=false;    // a control on the console, held at this angle
        float yaw=0;
    };
    // One paw's trip to a key or a control and back, on the contact clock.
    Reach stroke(int i,const DeskInput& input,const DeckPlayer& dj) const {
        if(dj.paw(i).act!=DeckPlayer::Act::None) {
            auto o=dj.touch(i);
            Reach r;
            r.active=r.deck=true;
            r.point=o.point;r.yaw=o.yaw;
            r.aim=o.aim;r.land=o.land;r.drop=o.drop;
            return r;
        }
        int j=activeKey[i];
        if(j<0 && input.age[i]>=DeskInput::length) return {};
        double t=j>=0?std::remainder(beat-Phrase::onset[j],Phrase::period):input.offset(i);
        auto cue=input.cue(i);
        Reach r;
        r.active=true;
        r.legend=cue.legend;
        auto& board=*input.board;
        r.key=j<0 && cue.legend?cue.key:board.like(j>=0?Phrase::keys[j]:DeskInput::pads[i]);
        r.point=Bench::key(r.key,board);
        r.aim=float(ramp(t,-.17,-.04)*(1-ramp(t,.12,.21)));
        r.land=float(ramp(t,-.11,0)*(1-ramp(t,.10,.19)));
        r.drop=Bench::stroke*float(ramp(t,0,.028)*(1-ramp(t,.062,.10)));
        return r;
    }
    float mouseGrip() const {return ease((mousePhase-.81f)/.19f);}
    void work(Scene& scene,const DeskInput& input,const DeckPlayer& dj,bool live) const {
        auto& p=scene.pose;
        float lift=float(keyboardLift)/lowerTicks;
        float reach=ease((lift-.25f)/.75f);
        Reach hits[]={stroke(0,input,dj),stroke(1,input,dj)};
        for(int i=0;i<2;i++) keyPaw(scene,i,hits[i],hits[1-i],lift,reach);
        if(live) {
            p.ears[0]+=float(input.perk());
            p.ears[1]+=.75f*float(input.perk());
        }
        if(mousePhase!=0) mouseArm(scene,input,live);
    }
private:
    void keyPaw(Scene& scene,int i,const Reach& hit,const Reach& other,float lift,float reach) const {
        auto& p=scene.pose;
        // Draw the free paw up to the chest while the other one works.
        // Raise a paw a little before it comes down.
        float spare=other.aim*(1-hit.aim);
        float windup=4*hit.aim*(1-hit.aim)*(1-hit.land);
        float air=45+15*spare+11*windup;
        Vec hand{(i?1.f:-1.f)*(34-3*spare),air,89-5*spare};
        if(hit.active) {
            Vec cap=hit.point;
            p.articulation[i].anchorYaw+=hit.yaw;
            if(hit.legend || hit.deck) {
                p.articulation[i].inward=18*hit.aim;
                p.lean=std::max(p.lean,12*hit.aim*ease((cap.z-113)/14));
            }
            hand=blend(hand,cap,hit.aim);
            hand.y=air-(air-12-cap.y)*hit.land-hit.drop;
            p.articulation[i].support=cap.y*reach;
            p.articulation[i].travel=hit.drop;
            if(!hit.deck) scene.bench.press[i]={hit.key,hit.drop,hit.legend};
            p.nod+=.011f*hit.drop;
        }
        // Lift vertically before reaching across the near row of keys.
        auto& paw=p.paw[i];
        float y=paw.y+(hand.y-paw.y)*ease(lift/.75f);
        paw=blend(paw,hand,reach);
        paw.y=y;
        // Let the free paw dangle from the wrist while it waits. The toes
        // need room above the caps before they can point down.
        float dangle=ease((paw.y-31)/13)*(1-hit.land)*(i==Bench::mouseHand && mousePhase>0?0.f:1.f);
        p.articulation[i].pitch+=.40f*dangle;
        for(auto& toe:p.articulation[i].toe) toe.curl+=.26f*dangle;
    }
    void mouseArm(Scene& scene,const DeskInput& input,bool live) const {
        auto& p=scene.pose;
        float grip=mouseGrip();
        float follow=ease(mousePhase/.81f);
        scene.grip=grip;
        auto& mouse=scene.bench.mouse;
        mouse=mouse+mouseOffset*grip;
        scene.bench.mouseYaw=MouseShape::swing*mouseOffset.x*grip;
        const float press=live?float(input.push())*grip:0;
        p.nod+=.045f*press;
        constexpr int hand=Bench::mouseHand;
        p.paw[hand]=blend(p.paw[hand],MouseShape::contact(scene.bench)+Vec{0,12,0},follow);
        p.paw[hand].y+=20*4*follow*(1-follow);
        MouseShape::hold(p.articulation[hand],scene.bench,follow,press);
        // Carry the weight over to the working arm so that its elbow can bend.
        const float x=float(dragX.x),z=float(dragY.x);
        p.balance+=-20*follow+.55f*x;
        p.hipShift+=-10*follow+.35f*x;
        p.bend+=-.16f*follow+.004f*x;
        p.twist+=-.22f*follow+.008f*x+.007f*z;
        p.lean+=10*follow+.45f*z;
        p.tilt+=-.05f*follow+.006f*x;
    }
};
} // namespace paw::npr
