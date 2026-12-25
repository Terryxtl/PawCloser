#pragma once
#include "../gestures.hpp"
#include "../autonomy.hpp"
#include "behavior_pose.hpp"
#include "visit.hpp"
#include "idle.hpp"
#include "tail.hpp"
#include "pupil.hpp"
#include "handoff.hpp"
#include "breeds.hpp"
#include "separation.hpp"

namespace paw::npr {
// What the paws do on the desk without live input.
enum class Demo { Rest, Keys, Mouse };
class Workbench {
    Autonomy brain;
    bool configured=false,withdrawing=false,visiting=false,drag=false;
    Attention signals;
    Idle idle;
    TailLife tail;
    Pupil pupil;
    // The eyes jump, the head follows them and the chest turns last.
    Spring look,lookY,eyeX,eyeY,torso,sniff;
    Spring rock,busy;
    Spring dragX,dragY; // The body trails the mouse.
    bool working=false;
    Point finger{},cursor{};
    Spring pointerX,pointerY;
    int followTicks=0;
    bool summoned=false;
    Gesture response=Gesture::None;
    Cue pending{};
    int responseTick=0,pawSide=0,pendingTicks=0;
    static constexpr int fiveTicks=384,petTicks=240;
    int responseLength() const {
        switch(response) {
        case Gesture::Five: return fiveTicks;
        case Gesture::Wave: return 408;
        case Gesture::Pinch: return 300;
        case Gesture::Heart: return 360;
        case Gesture::Pounce: return 336;
        default: return petTicks;
        }
    }
    Vec palm{};
    // The cat at the desk, and the one waiting to take over.
    int cat=0,incoming=-1,shiftTick=0;
    Cartoon cartoon;
    bool walkIn=true;
    CatCall voice=CatCall::None;
    int greetTick=0;
    bool greeted=false;
    // The console replaces the keyboard while the cat listens to music.
    DeckPlayer dj;
    bool music=false;
    int swapTick=0;
    static constexpr int swapTicks=132;
    void swapDesk() {
        int goal=music?swapTicks:0;
        if(swapTick==goal) return;
        // Let the paws finish and clear the props before either one moves.
        bool idle=!input.striking() && !keyboardLift && mousePhase==0 && activeKey[0]<0 && activeKey[1]<0 && !dj.busy();
        auto now=brain.current();
        bool playing=now==Behavior::KeyPlay || now==Behavior::MousePlay || now==Behavior::Type;
        if((swapTick==0 || swapTick==swapTicks) && (!idle || playing)) return;
        swapTick+=music?1:-1;
    }
    // Something other than the keyboard is on the desk, or on its way.
    bool cleared() const {return music || swapTick;}
    const Breed& breed() const {return breeds[cat];}
    int greetLength() const {return int(breed().greeting.seconds*240+.5f);}
    int paced(int ticks) const {return breed().pace==1?ticks:int(ticks*breed().pace+.5f);}
    // The body is committed to a finite move that no request may cut short.
    bool engaged() const {return incoming>=0 || greetTick;}
    void seat(int next) {
        cat=next;
        incoming=-1;shiftTick=0;greetTick=0;greeted=false;
        brain.personality(breed().nature);
        brain.favour(breed().habit);
    }
    void shift() {
        // Wait for the last contact, like any other whole-body request.
        bool free=move==Move::Desk && !approaching() && brain.current()==Behavior::None && !drag &&
                  response==Gesture::None && !input.striking() && !keyboardLift && mousePhase==0 &&
                  activeKey[0]<0 && activeKey[1]<0 && !dj.busy();
        if(incoming<0 || (!shiftTick && !free)) return;
        if(!walkIn) {seat(incoming);voice=CatCall::Arrive;return;}
        if(++shiftTick==Handoff::Arrive) voice=CatCall::Arrive;
        if(shiftTick==Handoff::Part-60) voice=CatCall::Answer;
        if(shiftTick==Handoff::length) seat(incoming);
    }
    void cancelWaiting() {
        pending={};pendingTicks=0;
        if(!responseTick) response=Gesture::None;
    }
    void respond(Cue cue) {
        response=cue.action;
        pawSide=cue.target.x>0;
        // Latch the contact. Later tracking only changes the gaze.
        bool rim=move==Move::Rim;
        palm={(pawSide?82.f:-82.f)+10*float(cue.target.x),
              (rim?267.f:246.f)-(rim?9:12)*float(cue.target.y),rim?132.f:154.f};
    }
    void interact(Scene& scene) const {
        auto& p=scene.pose;
        float t=float(responseTick)/responseLength();
        float sign=pawSide?1.f:-1.f;
        // The near ear picks up a moving finger before the head catches up.
        float press=response==Gesture::Pet?ease(t/.32f)*ease((1-t)/.42f):0;
        float focus=float(signals.focus())*(1-press);
        p.tilt-=.105f*float(look.x)*focus;
        p.ears[0]-=.32f*p.gazeX*focus;
        p.ears[1]+=.32f*p.gazeX*focus;
        if(responseTick && (response==Gesture::Five || response==Gesture::Wave || response==Gesture::Pinch)) {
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
            float rise=move==Move::Rim?lift:lift*(.25f+.75f*lift);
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
                float poke=ease((t-.36f)/.14f)*ease(((breed().snatch?.56f:.75f)-t)/(breed().snatch?.05f:.19f));
                if(breed().snatch) {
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
        } else if(response==Gesture::Pet) {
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
        } else if(responseTick) {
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
        float nose=float(sniff.x);
        p.lean+=nose*12;
        p.nod+=.075f*nose;
    }
    static constexpr double dt=1./240;
    double carry=0,time=0,beat=0;
    Demo demo=Demo::Keys;
    bool live=false;
    DeskInput input;
    // A reach and its release are separate complete motions.
    bool reaching=false,liveGrip=false;
    Vec mouseOffset{};
    // Only the stand plays in both directions. Walks always advance, joining
    // the other track through a complete turn. A leap always lands behind the
    // taskbar, and the way home starts with another one from there.
    enum class Move { Desk, Rise, Out, Leap, Climb, Rim, Drop, Bound, TurnHome, Home, TurnOut, Sit, Settle };
    Move move=Move::Desk;
    int node=0,elapsedTicks=0;
    float mousePhase=0;
    // The desktop measures the way down. Changes wait until the next leap.
    float below=Visit::usual,drop=Visit::usual;
    bool toRight=false,right=false;
    // Shorter return strides and small turning steps use a quicker cadence.
    static constexpr int pivotStride=Route::pivotTicks,stand=126;
    int duration() const {
        switch(move) {
        case Move::Rise: case Move::Sit: return stand;
        case Move::Settle: return paced(Route::settleTicks);
        case Move::Out: case Move::Home: return paced(Route::strideTicks(node,move==Move::Home));
        case Move::Leap: return Visit::leapTicks(drop);
        case Move::Climb: return Visit::climbTicks;
        case Move::Drop: return Visit::dropTicks;
        case Move::Bound: return Visit::boundTicks(drop);
        case Move::TurnHome: case Move::TurnOut: return Route::turnSteps(node)*paced(pivotStride);
        default: return 0;
        }
    }
    // Seconds at the taskbar without anyone playing. Counted from the arrival
    // and again from the end of everything done together.
    static constexpr double company=5;
    // Someone answers a cat that came by itself. From now on it stays for them.
    void adopt(bool camera) {
        if(!visiting) return;
        interrupt();
        visiting=false;summoned=camera;
        if(move==Move::Rim) signals.within(company);
    }
    void travel(bool called) {
        if(elapsedTicks==duration()) {
            // Re-read the latest intent only after the final contact.
            switch(move) {
            case Move::Desk: if(called) {move=Move::Rise;right=toRight;} break;
            case Move::Sit: case Move::Settle: move=called?Move::Rise:Move::Desk; break;
            case Move::Leap: case Move::Drop: move=called?Move::Climb:Move::Bound; break;
            case Move::Climb:
                move=called?Move::Rim:Move::Drop;
                if(called && !visiting) {signals.within(company);signals.stay(company);}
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
    }
    float phase() const {
        if(move==Move::TurnHome || move==Move::TurnOut) return float(elapsedTicks)/paced(pivotStride);
        if(move==Move::Home || move==Move::Out) return float(elapsedTicks)/duration();
        return 0;
    }
    void pose(Scene& scene) const {
        const float clock=float(elapsedTicks);
        float t=clock/std::max(1,duration());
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
            Route::pivot(scene,node,phase(),move==Move::TurnHome);
            break;
        }
        if(right) {
            mirror(scene.pose);
            scene.root.origin.x=-scene.root.origin.x;
            scene.root.heading=-scene.root.heading;
        }
    }
    int activeKey[2]={0,-1};
    static constexpr int lowerTicks=36;
    int keyboardLift=lowerTicks,linger=0; // the demo starts mid-stroke
    void interrupt() {
        if(withdrawing) {brain.withdraw();withdrawing=false;}
        brain.interrupt();
    }
    void schedule() {
        if(!configured) return;
        pointerX.follow(cursor.x,12,dt);
        pointerY.follow(cursor.y,12,dt);
        bool floor=!keyboardLift && mousePhase==0;
        if(withdrawing && !floor) return;
        withdrawing=false;
        bool free=!drag && !engaged() && !dj.busy() && !dj.playing() && response==Gesture::None && !pendingTicks && !followTicks && !input.busy();
        bool ready=free && ((move==Move::Desk && !approaching()) || (visiting && atRim()));
        auto before=brain.current();
        // Keys and the mouse move for the user or for the demonstration, never
        // on the cat's own initiative.
        brain.tick(ready,atRim(),music && dj.playing(),!cleared() && !live && demo==Demo::Keys);
        auto now=brain.current();
        // Reserve the desk before advancing the first leaf. The demonstration
        // can finish a stroke or a mouse reach but cannot start another one.
        if(before==Behavior::None && now!=Behavior::None && !floor) {
            withdrawing=true;
            return;
        }
        if(now==Behavior::Approach && !visiting) {
            visiting=true;
            signals.beckon({},45); // outlasts the longest wait for a pet
        }
        if(visiting && (now==Behavior::Return || now==Behavior::None)) {
            visiting=false;
            signals.retreat();
        }
    }
    void tick() {
        signals.track(followTicks>0);
        if(followTicks) {signals.aim(finger);--followTicks;}
        signals.tick();
        if(responseTick==responseLength()) {
            responseTick=0;response=Gesture::None;
        }
        if(pendingTicks && --pendingTicks==0) pending={};
        if(pendingTicks && response==Gesture::None && (atRim() || (move==Move::Desk && !approaching()))) {
            if(atRim() || pending.action!=Gesture::Pet) respond(pending);
            pending={};pendingTicks=0;
        }
        shift();
        swapDesk();
        schedule();
        auto action=brain.current();
        bool occupied=action!=Behavior::None;
        bool anchored=occupied && action!=Behavior::Approach && action!=Behavior::Return;
        time+=dt;
        bool called=signals.approaching();
        // A call made during sleep gets its full travel time after waking.
        if(called && !visiting && move==Move::Desk && (anchored || responseTick))
            signals.beckon(finger,8.);
        // The wait begins when the answer to the last gesture is over.
        if(called && !visiting && move==Move::Rim && (anchored || response!=Gesture::None || pendingTicks))
            signals.stay(company+(response==Gesture::Pet?breed().linger:0));
        // Finish a key release even on a mid-stroke call.
        bool start=!occupied && !cleared() && !drag && !engaged() && response==Gesture::None && move==Move::Desk && !live && demo==Demo::Keys && !called && mousePhase==0 && !input.striking();
        if(start || activeKey[0]>=0 || activeKey[1]>=0) {
            beat=std::fmod(beat+dt,Phrase::period);
            for(int j=0;j<8;j++) {
                double offset=std::remainder(beat-Phrase::onset[j],Phrase::period);
                int& active=activeKey[j%2];
                if(start && offset>=-.17 && offset<-.17+dt) active=j;
                if(active==j && offset>=.21) active=-1;
            }
        }
        bool strokes=activeKey[0]>=0 || activeKey[1]>=0;
        if(live || input.striking()) {
            if(called || response!=Gesture::None || move!=Move::Desk) input.cancel();
            input.tick(live && !cleared() && !occupied && !engaged() && !strokes && mousePhase==0,live && liveGrip && mousePhase==1);
        }
        dj.tick(music && swapTick==swapTicks && !occupied && !drag && !engaged() && !called &&
                response==Gesture::None && move==Move::Desk && mousePhase==0);
        bool striking=strokes || input.striking() || dj.busy();
        if(move==Move::Desk && !striking) {
            float delta=float(dt/.42);
            if(mousePhase==0) liveGrip=live;
            if(mousePhase==0 || mousePhase==1)
                reaching=!occupied && !cleared() && !drag && !engaged() && response==Gesture::None && !called && liveGrip==live && (live?input.wantsMouse():demo==Demo::Mouse);
            mousePhase=std::clamp(mousePhase+(reaching?delta:-delta),0.f,1.f);
            if(reaching) {
                auto m=input.movement();
                mouseOffset=liveGrip?Vec{float(m.x),0,float(m.y)}:
                    Vec{6*std::sin(float(time)*4)-2,0,9*std::cos(float(time)*3)};
            }
        }
        Vec pull=mouseOffset*mouseGrip();
        dragX.follow(pull.x,11,dt);
        dragY.follow(pull.z,11,dt);
        // Bridge short gaps in a burst. Lift faster than the first strike
        // and settle on the same floor anchors used to stand up.
        if(striking) {
            keyboardLift=std::min(lowerTicks,keyboardLift+2);
            linger=12;
        } else if(linger && !called && mousePhase==0) --linger;
        else keyboardLift=std::max(0,keyboardLift-1);
        if(response!=Gesture::None && !responseTick &&
           ((move==Move::Desk && called) || (move==Move::Rim && !called))) cancelWaiting();
        if(response!=Gesture::None && !anchored && !engaged() && !striking && !keyboardLift && mousePhase==0) ++responseTick;
        bool leave=called && !striking && mousePhase==0 && incoming<0;
        if(move==Move::Desk && greetLength() && !responseTick && !anchored) {
            // Each cat answers in its own way before standing up.
            if(greetTick) {
                if(++greetTick>=greetLength()) {greetTick=0;greeted=true;}
            } else if(!called) greeted=false;
            else if(leave && !greeted && !keyboardLift) greetTick=1;
            leave=leave && greeted && !greetTick;
        }
        if(!responseTick && !anchored) travel(leave);
        if(move==Move::Climb && elapsedTicks==Visit::climbTicks) sniff.v=9;
        sniff.follow(0,5,dt);
        attend(striking,occupied || engaged());
        double sweep=0;
        if(move==Move::TurnHome || move==Move::TurnOut)
            sweep-=(right?-1.1:1.1)*Route::whirl(node,phase(),move==Move::TurnHome);
        if(move==Move::Settle) sweep-=(right?-1.1:1.1)*Route::settleWhirl(float(elapsedTicks)/duration()*Route::settleTicks/240);
        if(response==Gesture::Pet) sweep+=.32*std::sin(pi*responseTick/petTicks);
        TailLife::Input in;
        in.drive=float(sweep);
        in.stride=phase();
        in.walking=move==Move::Out || move==Move::Home || move==Move::TurnOut || move==Move::TurnHome;
        in.swing=idle.swing();
        in.flick=idle.flick();
        in.alert=float(signals.focus());
        in.shift=idle.shifting();
        in.busy=working;
        in.asleep=sleeping();
        in.homeward=move==Move::Home || move==Move::TurnHome;
        in.acting=!keepsTail(behavior()) || responseTick || greetTick || shiftTick || (move!=Move::Desk && !in.walking);
        tail.tick(in);
    }
    // Small moves of the head leave the tail where it lies.
    static bool keepsTail(Behavior b) {
        switch(b) {
        case Behavior::None: case Behavior::Breath: case Behavior::Blink: case Behavior::EarFlick: case Behavior::Yawn:
        case Behavior::Look: case Behavior::Tilt: case Behavior::SlowBlink: case Behavior::Observe:
        case Behavior::Daydream: return true;
        default: return false;
        }
    }
    bool sleeping() const {
        auto action=brain.current();
        return action>=Behavior::Loaf && action<=Behavior::Roll;
    }
    // Follow the working paw or let the attention wander.
    void attend(bool striking,bool occupied) {
        idle.tick(sleeping());
        bool hands=striking || keyboardLift || mousePhase>0;
        if(working && !hands) idle.greet();
        working=hands;
        Point to=idle.gaze();
        double side=0;
        if(hands) {
            to={eyeX.x,.84};
            for(int i=0;i<2;i++) {
                auto hit=stroke(i);
                if(!hit.active) continue;
                side+=(i?1:-1)*hit.aim;
                if(hit.aim>.25f && !hit.drop) to.x=.62*std::clamp((hit.point.x-Board::centerX)/76,-1.f,1.f);
            }
            if(mousePhase>0) to={-.74+.014*mouseOffset.x*mouseGrip(),.80+.008*mouseOffset.z*mouseGrip()};
        } else if(occupied || move!=Move::Desk) {
            // Someone who only watches lets the eyes roam. During any other
            // action they still stray a little, as a fixed stare looks lifeless.
            const auto act=brain.current();
            const double roam=act==Behavior::Observe?.75:act==Behavior::Daydream?.4:act==Behavior::TrackMouse?0:.16;
            to={roam*idle.gaze().x,(move==Move::Desk?0:.1)+roam*idle.gaze().y};
        }
        // From the taskbar the whole desktop is worth a look.
        if(move==Move::Rim && !occupied) to={1.15*idle.gaze().x,-.25+.5*idle.gaze().y};
        busy.follow(hands?1:0,5,dt);
        rock.follow(side,17,dt);
        // Eyes jump. Anything slower reads as a doll's.
        eyeX.follow(to.x,38,dt);
        eyeY.follow(to.y,38,dt);
        double focus=signals.focus();
        auto cue=signals.gaze();
        look.follow(lerp(eyeX.x,cue.x,focus),8.5,dt);
        lookY.follow(lerp(eyeY.x,cue.y,focus),8.5,dt);
        torso.follow(look.x,3.6,dt);
        pupil.tick(pupilGoal(hands),lids(),float(dt));
    }
    // Someone to look at opens the pupils and close work narrows them.
    float pupilGoal(bool hands) const {
        float goal=Pupil::rest;
        if(greetTick) goal=Pupil::aim(breed().greeting.leaf,float(greetTick)/greetLength());
        else if(behavior()!=Behavior::None) goal=Pupil::aim(behavior(),brain.phase());
        else if(hands) goal-=.16f;
        goal+=(1-goal)*.85f*float(signals.focus());
        if(move==Move::Rim) goal+=(1-goal)*.5f;
        if(responseTick) {
            float t=float(responseTick)/responseLength(),hold=ease(t/.15f)*ease((1-t)/.25f);
            goal+=((response==Gesture::Pet?.45f:1.f)-goal)*hold;
        }
        return goal;
    }
    // Lids as the behaviours hold them, without the course of each blink.
    float lids() const {
        auto action=brain.current();
        bool shut=brain.napping() && action>=Behavior::Loaf && action<=Behavior::Curl;
        return shut?1.f:idle.lids();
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
    Reach stroke(int i) const {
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
    void work(Scene& scene) const {
        auto& p=scene.pose;
        float lift=float(keyboardLift)/lowerTicks;
        float reach=ease((lift-.25f)/.75f);
        Reach hits[]={stroke(0),stroke(1)};
        for(int i=0;i<2;i++) {
            auto& hit=hits[i];
            // Draw the free paw up to the chest while the other one works.
            // Raise a paw a little before it comes down.
            float spare=hits[1-i].aim*(1-hit.aim);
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
        if(live) {
            p.ears[0]+=float(input.perk());
            p.ears[1]+=.75f*float(input.perk());
        }
        if(mousePhase==0) return;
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
public:
    Workbench()=default;
    explicit Workbench(unsigned seed):brain(seed) {}
    void configure(AutonomyOptions options) {
        configured=true;
        if(withdrawing) {brain.withdraw();withdrawing=false;}
        brain.configure(options);
    }
    void stylize(const Cartoon& value) {
        cartoon=value;
        brain.tempo(value.tempo);
    }
    TailLife::Carriage tailCarriage() const {return tail.carried();}
    void holdTail(TailLife::Carriage c) {tail.hold(c);}
    bool rehearse(Behavior b) {return configured && brain.rehearse(b);}
    Behavior behavior() const {return withdrawing?Behavior::None:brain.current();}
    float progress() const {return brain.phase();}
    Gesture reacting() const {return responseTick?response:Gesture::None;}
    void dragging(bool pressed) {
        if(pressed && !drag) interrupt();
        drag=pressed;
    }
    void recover() {
        brain.reset();
        withdrawing=visiting=summoned=drag=false;
        pending={};response=Gesture::None;responseTick=followTicks=pendingTicks=0;
        finger=cursor={};
        signals={};
        look=lookY=eyeX=eyeY=torso=rock=busy=sniff=pointerX=pointerY={};working=false;pupil={};
        tail=TailLife{};
        auto board=input.board;
        input={};input.board=board;carry=0;
        dj.reset();music=false;swapTick=0;
        if(shiftTick) seat(incoming);
        greetTick=0;greeted=false;voice=CatCall::None;
        move=Move::Desk;node=elapsedTicks=0;
        activeKey[0]=activeKey[1]=-1;
        keyboardLift=linger=0;mousePhase=0;reaching=false;
    }
    void aim(Point point) {
        cursor={std::clamp(point.x,-1.,1.),std::clamp(point.y,-1.,1.)};
        signals.aim(cursor);
    }
    // Leave time to look around after the longer route around the keyboard.
    void beckon(Point point) {
        interrupt();
        cancelWaiting();
        visiting=summoned=false;
        finger=point;
        // A call during a turn may need a second turn before it can leave.
        int wait=0;
        if(move==Move::TurnHome || move==Move::TurnOut) wait=duration()-elapsedTicks;
        if(move==Move::TurnHome) wait+=duration();
        if(move==Move::Home) wait=duration()-elapsedTicks+Route::turnSteps(node-1)*paced(pivotStride);
        if(shiftTick) wait+=Handoff::length-shiftTick;
        // A slow walk must not use up the time meant for the visit.
        if(move==Move::Desk) wait+=greetLength()+std::max(0,paced(584)-584);
        wait+=std::max(0,Visit::leapTicks(below)-Visit::leapTicks(Visit::usual));
        // A call on the way down or up to the desk finishes that jump first.
        if(move==Move::Drop || move==Move::Bound || move==Move::Settle) wait+=duration()-elapsedTicks;
        signals.beckon(point,move==Move::Rim?company:8.+wait*dt);
    }
    bool approaching() const {return signals.approaching();}
    // Where the taskbar is: rig units down from the floor of the desk, and
    // the side to leave by. A trip in progress keeps its side.
    void taskbar(float down,bool byRight) {
        below=std::clamp(down,Visit::shortest,Visit::longest);
        toRight=byRight;
    }
    // Away from the seat, or on the way back to it.
    bool away() const {return move!=Move::Desk;}
    // Off the desk: in the air, behind the taskbar or on it.
    bool aloft() const {return move>=Move::Leap && move<=Move::Bound;}
    bool ontoRight() const {return right;}
    bool unseen(const Scene& scene) const {return aloft() && Visit::unseen(scene,drop);}
    // One on the way out, zero on the way home and smooth in between.
    float outward() const {
        float t=ease(float(elapsedTicks)/std::max(1,duration()));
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
    // Swap the keyboard. A strike in flight names a cap of the old one.
    void setBoard(const Board& next) {
        if(input.board==&next) return;
        clearIntent();
        input.board=&next;
    }
    const Board& board() const {return *input.board;}
    int resident() const {return cat;}
    // The cat that will own the desk once any requested change is complete.
    int expected() const {return incoming<0?cat:incoming;}
    bool changing() const {return incoming>=0;}
    void seatNow(int next) {if(next>=0 && next<breedCount) seat(next);}
    // Ask for a shift change. A later request replaces one that has not
    // started, and is ignored once the newcomer is walking in.
    bool relieve(int next,bool animated=true) {
        if(next<0 || next>=breedCount || shiftTick) return false;
        if(next==cat) {incoming=-1;return true;}
        interrupt();
        walkIn=animated;
        incoming=next;
        return true;
    }
    CatCall takeVoice() {auto v=voice;voice=CatCall::None;return v;}
    bool followsPointer() const {return live || (approaching() && !summoned && !visiting);}
    // Only breath, blinks, the tail and a settled gaze are still moving.
    bool calm() const {
        auto action=brain.current();
        // The gaze may drift at the standby rate, but not a turn of the head.
        auto still=[](const Spring& s) {return std::abs(s.v)<1.1;};
        return (action==Behavior::None || action==Behavior::Breath || brain.napping()) && !withdrawing && !drag && !engaged() &&
               response==Gesture::None && !pendingTicks && !followTicks &&
               move==Move::Desk && !approaching() && signals.focus()<.01 &&
               activeKey[0]<0 && activeKey[1]<0 && !keyboardLift && mousePhase==0 &&
               !(swapTick%swapTicks) && dj.still() && !input.busy() && input.perk()<.01 &&
               still(look) && still(lookY) && pupil.still() && std::abs(rock.x)<.01;
    }
    bool atRim() const {return move==Move::Rim && approaching();}
    // The pointer moves about next to the peeking cat.
    void play() {
        if(!atRim()) return;
        adopt(false);
        summoned=false;
        signals.stay(company);
    }
    void retreat() {interrupt();cancelWaiting();visiting=summoned=false;signals.retreat();}
    void clearVision(bool revoke=true) {
        followTicks=0;finger={};signals.track(false);signals.aim(cursor);
        cancelWaiting();
        if(revoke && summoned) retreat();
    }
    // A desk high five waits for both the key rebound and the floor rest.
    // Once lifted, a paw must land before even a push can start the return.
    bool gesture(Cue cue) {
        auto action=cue.action;
        if(action<=Gesture::None || action>=Gesture::Count) return false;
        if(action==Gesture::Push) {
            if(!approaching()) return false;
            followTicks=0;retreat();return true;
        }
        // Following a fingertip never disturbs an answer.
        if(action==Gesture::Track && (response!=Gesture::None || pendingTicks)) return false;
        if(action!=Gesture::Beckon && action!=Gesture::Track) {
            if(!atRim() && action==Gesture::Pet) return false;
            interrupt();
            adopt(true);
            // Keep one confirmed request through a walk or another response.
            // Recheck its destination on arrival and discard stale requests.
            if(responseTick || (!atRim() && (move!=Move::Desk || approaching()))) {
                pending=cue;
                pendingTicks=10*240;
            } else respond(cue);
            input.cancel();
        }
        finger=cue.target;
        followTicks=action==Gesture::Five?fiveTicks:action==Gesture::Track?72:180;
        if(action==Gesture::Beckon) {
            if(atRim()) sniff.v=13;
            beckon(finger);
            summoned=true;
        } else if(atRim()) {
            adopt(true);
            signals.aim(finger);
            signals.stay(company);
        }
        return true;
    }
    // Swap the desk over and stop listening to the keyboard and mouse.
    void setMusic(bool value) {
        if(music==value) return;
        interrupt();
        music=value;
        clearIntent();
        if(!music) dj.hear({});
    }
    bool musical() const {return music;}
    bool performing() const {return music && dj.playing();}
    const DeckPlayer& player() const {return dj;}
    void hear(const Music& sample) {if(music) dj.hear(sample);}
    void show(Demo value) {demo=value;}
    // The scripted performance alternates between the keys and the mouse.
    void setTyping(bool value) {show(value?Demo::Keys:Demo::Mouse);}
    void setLive(bool value) {
        if(live!=value) {
            interrupt();
            brain.forgetPointer();
            cursor={};pointerX=pointerY={};
            signals.aim({});
        }
        live=value;
        clearIntent();
    }
    void suppressTyping() {input.suppressTyping();}
    void cancelPending() {input.cancel();input.takeSound();}
    void clearIntent() {suppressTyping();cancelPending();}
    bool listening() const {
        return live && !cleared() && !engaged() && response==Gesture::None && !pendingTicks &&
               (visiting || (move==Move::Desk && !approaching()));
    }
private:
    bool activity(bool mouse) {
        if(withdrawing) {brain.withdraw();withdrawing=false;}
        brain.activity(mouse);
        if(!visiting) return true;
        // A key ends an autonomous visit. Never replay a stale key
        // after a multi-second return journey.
        retreat();
        return false;
    }
public:
    void tap(KeyCue cue={}) {
        if(!listening() || !activity(false)) return;
        // Never retain a named landing across a long sleep/wake sequence.
        input.tap(behavior()==Behavior::None?cue:KeyCue{});
    }
    void mouse(MouseChange m) {
        // The desk is empty during a visit. Reaching for the cat must not send
        // it home, so only a key does.
        if(!listening() || visiting) return;
        if((m.dx || m.dy || m.down || m.wheel) && !activity(true)) return;
        input.mouse(m);
    }
    DeskSound takeSound() {
        auto s=input.takeSound();
        return live?s:DeskSound::Silent;
    }
    Scene advance(double elapsed) {
        carry+=std::clamp(elapsed,0.,.1);
        while(carry+1e-12>=dt) {tick();carry-=dt;}
        const auto gaze=signals.gaze();
        Scene scene;
        scene.clock=time;
        scene.give=cartoon.follow;
        scene.pointer={pointerX.x,pointerY.x};
        scene.bench.board=input.board;
        auto& p=scene.pose;
        p.breath=idle.breath();
        p.blink=idle.lids();
        p.attention=float(signals.curiosity());
        p.pupil=pupil.value();
        pose(scene);
        p.squash*=cartoon.squash;
        for(int i=0;i<2;i++) p.ears[i]+=float(signals.ear())+idle.ears(i);
        // Check the path around the keys, then lift the eyes back to the hand.
        float walking=scene.depart*(1-scene.close);
        float path=walking*(1-.68f*p.attention);
        float focus=float(signals.focus());
        float eyesX=float(lerp(eyeX.x,gaze.x,focus)),eyesY=float(lerp(eyeY.x,gaze.y,focus));
        p.gazeX=std::clamp(eyesX*(1-path)+1.6f*p.yaw,-1.f,1.f);
        p.gazeY=eyesY*(1-walking*.68f)+.32f*walking;
        p.gazeX=std::clamp(p.gazeX+float(idle.fidget().x),-1.f,1.f);p.gazeY+=float(idle.fidget().y);
        // Moods show while nothing else does. A call lights the eyes up, close
        // work narrows them and a tired cat lets the lids hang.
        const float own=(1-focus)*(1-float(busy.x))*(behavior()==Behavior::None && !responseTick?1.f:.3f);
        const auto mood=idle.mood();
        p.eyes.wide=own*(mood.wide-.45f*ease((brain.state().sleepiness-.55f)/.45f))+.6f*p.attention-.10f*float(busy.x);
        p.eyes.smile=own*mood.smile+.14f*float(busy.x);
        p.eyes.spark=own*mood.spark+.75f*focus;
        p.yaw+=.38f*float(look.x)*(1-path);
        p.nod+=.145f*float(lookY.x)*(1-walking*.68f)+.05f*walking;
        // Nobody holds a head perfectly still. Asleep it rests on something.
        const float loose=sleeping()?.25f:1-.5f*walking,now=float(std::fmod(time,4096));
        auto drift=[&](uint32_t channel) {return loose*(.7f*murmur(.45f*now,channel)+.3f*murmur(1.3f*now,channel+8));};
        p.yaw+=.020f*drift(0);p.nod+=.015f*drift(1);p.tilt+=.018f*drift(2);
        // Lean on one haunch, then the other. The spine bends with the
        // weight and the head stays level.
        float still=(1-.65f*float(busy.x))*(1-scene.depart)+.45f*scene.close;
        float weight=still*idle.shift(),press=float(rock.x);
        p.balance+=5.5f*weight-3.4f*press;
        p.hipShift-=3*weight;
        p.bend+=(.075f*weight-.020f*press)*(1-scene.depart);
        p.tilt-=.045f*weight+.030f*press;
        p.twist+=(.12f*float(torso.x)+.045f*idle.twist()*still-.055f*press)*(1-scene.depart);
        p.shoulder+=.012f*float(busy.x)*(1-scene.depart);
        // Finish withdrawing from the keys during the start of a rise.
        if(move==Move::Desk || keyboardLift) work(scene);
        for(int i=0;i<6;i++) p.tail[i]=tail.joint(i,p.chest,p.hip);
        scene.cat=cat;
        scene.deck.swap=float(swapTick)/swapTicks;
        dj.show(scene.deck);
        if(shiftTick) {
            Handoff::sample(scene,shiftTick,incoming);
            Separation::resolve(p);
            Separation::resolve(scene.guest.pose);
            return scene;
        }
        dj.dance(p);
        if(greetTick) greetingPose(scene,breed().greeting,float(greetTick)/greetLength());
        if(behavior()!=Behavior::None) behaviorPose(scene,behavior(),brain.phase(),brain.style(),cartoon);
        for(int i=0;i<4;i++) {
            const float jerk=idle.twitch(i);
            p.articulation[i].pitch+=.22f*jerk;
            for(auto& toe:p.articulation[i].toe) toe.curl+=.42f*jerk;
            p.ears[i%2]+=.35f*jerk;
        }
        interact(scene);
        // Forepaws on the keys, the mouse, the taskbar or a jump keep their aim.
        const bool aimed=aloft() || (scene.depart<1 && behavior()==Behavior::None);
        Separation::resolve(p,{aimed,aimed,false,false});
        return scene;
    }
};
} // namespace paw::npr
