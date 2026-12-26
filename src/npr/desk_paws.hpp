#pragma once
#include "../desk_input.hpp"
#include "deck.hpp"
#include "mouse.hpp"
#include "quiet.hpp"
#include "route.hpp"
#include <algorithm>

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
    // A seated cat takes its shoulders to a far key, so that the foreleg keeps
    // its length. In units of arm: how far, and for each paw how much of that
    // lies to the side.
    Spring over,aside[2];
    Spring both; // how far the weight is shared between the mouse and the keys
    Spring toMouse; // how far the body has gone over to the mouse, 0 to 1
    static constexpr float comfort=131; // shoulder to wrist, from the seat

    bool keying() const {return activeKey[0]>=0 || activeKey[1]>=0;}
    // Both paws have left the desk.
    bool floored() const {return !keyboardLift && mousePhase==0;}
    void reset() {
        activeKey[0]=activeKey[1]=-1;
        keyboardLift=linger=0;mousePhase=0;reaching=false;
        over=aside[0]=aside[1]=toMouse=both={};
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
    void trail(const DeskInput& input,const DeckPlayer& dj,double dt) {
        Vec pull=mouseOffset*mouseGrip();
        dragX.follow(pull.x,11,dt);
        dragY.follow(pull.z,11,dt);
        quiet(dragX,pull.x);
        quiet(dragY,pull.z);
        // Set off with a paw and arrive before it lands. Come back slowly, so
        // that a run of keys does not rock the body. One spring for the two
        // paws takes the corner out of the point where one outreaches the other.
        float far=0;
        for(int i=0;i<2;i++) {
            const auto hit=stroke(i,input,dj);
            float want=0,way=0;
            if(hit.active && !hit.deck && hit.time<.10f) {
                // The weight over the mouse takes the shoulders away from here.
                want=(shortfall(i,hit.point)+.3f*float(toMouse.x)*std::max(0.f,hit.point.x))*float(ramp(hit.time,-.17,-.02));
                way=want*std::clamp((hit.point.x-(i?38.f:-38.f))/40,-1.f,1.f);
            }
            far=std::max(far,want);
            // Sideways is slower: the paws take turns on either side.
            aside[i].follow(way,std::abs(way)>std::abs(aside[i].x)?18:5,dt);
            quiet(aside[i],way);
        }
        const float shared=mousePhase>0 && stroke(1-Bench::mouseHand,input,dj).active?1.f:0.f;
        both.follow(shared,shared>both.x?14:3,dt);
        quiet(both,shared);
        over.follow(far,far>over.x?60-25*toMouse.x:5,dt);
        quiet(over,far);
        // The paw turns back the instant the mouse is wanted or not. A body
        // cannot.
        const float mouse=ease(mousePhase/.81f);
        toMouse.follow(mouse,24,dt);
        quiet(toMouse,mouse);
    }
    // Bridge short gaps in a burst. Lift faster than the first strike
    // and settle on the same floor anchors used to stand up.
    void liftKeyboard(bool striking,bool called) {
        if(striking) {
            keyboardLift=std::min(lowerTicks,keyboardLift+2);
            linger=12;
        } else if(linger && !called) --linger;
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
        float time=0;       // seconds from the landing of a key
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
        r.time=float(t);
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
    // What the body does for the paws. It has its own inertia and goes on top
    // of every other action, on each frame: a paw lift or a mouse reach may
    // turn round or end at any tick, and the trunk must not turn with it. It
    // fades as the cat leaves its seat.
    void carry(Scene& scene,const DeskInput& input,const DeckPlayer& dj,float strength=1) const {
        const float on=strength*(1-scene.depart)*(1-ease(scene.pose.chest));
        if(on<=0) return;
        const float down=mouseStance(scene.pose,on)+stoop(scene.pose,on);
        for(int i=0;i<2;i++) scene.pose.articulation[i].outward=22*on*float(toMouse.x);
        scene.pose.articulation[1-Bench::mouseHand].tucked=on*float(both.x);
        // Raised over the keys or the console the arms are folded. Further
        // back the elbows would sink into the trunk.
        const float raised=.35f*on*ease(float(keyboardLift)/lowerTicks);
        for(int i=0;i<2;i++) {
            float& tucked=scene.pose.articulation[i].tucked;
            tucked=std::max(tucked,raised);
        }
        // A paw in the air comes down with the chest, or it would not fold
        // under the lower shoulder. Landings stay where they are.
        if(down>0) for(int i=0;i<2;i++) {
            const float follow=i==Bench::mouseHand?ease(mousePhase/.81f):0;
            float& y=scene.pose.paw[i].y;
            if(y>30) {
                // Stay above the caps however low the chest is.
                const float room=y-26,fall=94*down*(1-follow*follow*follow)*(1-stroke(i,input,dj).land)*ease((y-30)/20);
                y-=room*(1-std::exp(-fall/room));
            }
        }
    }
private:
    // How much longer than comfortable the foreleg would be from the seat,
    // from the shoulder to the wrist.
    static float shortfall(int i,Vec cap) {
        Posture p;
        p.paw[i]=cap+Vec{0,12,0};
        p.articulation[i].inward=18;
        const LegIK arm(p,i);
        const Vec d=arm.wrist-arm.cap;
        return std::max(0.f,std::sqrt(dot(d,d))-comfort);
    }
    // Carry the weight over to the working arm so that its elbow can bend, and
    // only half way while the other one is at the keys. The
    // chest comes down to the mouse, further when it is pushed away.
    float mouseStance(Posture& p,float on) const {
        if(toMouse.x==0 && dragX.x==0 && dragY.x==0) return 0;
        const float follow=on*float(toMouse.x);
        const float x=on*float(dragX.x),z=on*float(dragY.x);
        const float down=(.115f+.002f*float(dragY.x))*follow;
        lower(p,down,[]{});
        p.balance+=-(20-10*float(both.x))*follow+.55f*(1-float(both.x))*x;
        p.hipShift+=-10*follow+.35f*x;
        p.bend+=-.16f*follow+.004f*x;
        p.twist+=-.08f*follow+.008f*x+.007f*z;
        p.lean+=12*follow+.5f*z;
        p.tilt+=-.05f*follow+.006f*x;
        return down;
    }
    // Lean the chest towards the keys and let it down.
    float stoop(Posture& p,float on) const {
        const float far=on*float(over.x);
        const float side=on*(.38f+.45f*float(toMouse.x))*float(aside[0].x+aside[1].x);
        if(far==0 && side==0) return 0;
        const float down=.0068f*far;
        lower(p,down,[&] {
            p.lean+=1.1f*far;
            p.balance+=side;
            p.hipShift+=side; // the haunches stay put
        });
        return down;
    }
    // Let the chest down by `down` and make the other moves of a reach. The
    // head keeps its aim and goes forward with the chest, or the shoulders
    // would come in front of the face. Down and aside it follows less than
    // half way.
    template<class F> static void lower(Posture& p,float down,F moves) {
        const Vec head=HeadFrame(p).origin;
        p.shoulder-=down;
        p.nod-=.16f*down; // a lower chest would tip the face down
        moves();
        const Vec moved=HeadFrame(p).origin-head;
        p.neck=p.neck-Vec{moved.x,moved.y,0}*.6f;
    }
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
            if(hit.legend || hit.deck) p.articulation[i].inward=18*hit.aim;
            if(hit.deck) p.lean=std::max(p.lean,12*hit.aim*ease((cap.z-113)/14));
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
        float dangle=ease((paw.y-31)/13)*(1-hit.land)*(i==Bench::mouseHand?1-ease(mousePhase/.81f):1.f);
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
        // A paw that waits over the keys is high enough already.
        const float high=ease((p.paw[hand].y-30)/20);
        p.paw[hand]=blend(p.paw[hand],MouseShape::contact(scene.bench)+Vec{0,12,0},follow);
        p.paw[hand].y+=(20-15*high)*4*follow*(1-follow);
        MouseShape::hold(p.articulation[hand],scene.bench,follow,press);
    }
};
} // namespace paw::npr
