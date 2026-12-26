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
#include "desk_paws.hpp"
#include "gesture_reply.hpp"
#include "trip.hpp"
#include "dynamics.hpp"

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
    bool working=false;
    Point finger{},cursor{};
    Spring pointerX,pointerY;
    int followTicks=0;
    bool summoned=false;
    Reply reply;
    // The cat at the desk, and the one waiting to take over.
    int cat=0,incoming=-1,shiftTick=0;
    Cartoon cartoon;
    bool walkIn=true;
    CatCall voice=CatCall::None;
    int greetTick=0;
    bool greeted=false;
    // The console replaces the keyboard while the cat listens to music.
    DeckPlayer dj;
    Arcade arcade;
    bool music=false;
    int swapTick=0;
    static constexpr int swapTicks=132;
    // Nothing is being played and no paw is near the desk.
    bool pawsClear() const {return !arcade.busy() && !input.striking() && paws.floored() && !paws.keying() && !dj.busy();}
    void swapDesk() {
        int goal=music?swapTicks:0;
        if(swapTick==goal) return;
        // Let the paws finish and clear the props before either one moves.
        bool idle=pawsClear();
        auto now=brain.current();
        bool playing=now==Behavior::KeyPlay || now==Behavior::MousePlay || now==Behavior::Type;
        if((swapTick==0 || swapTick==swapTicks) && (!idle || playing)) return;
        swapTick+=music?1:-1;
    }
    // Something other than the keyboard is on the desk, or on its way.
    bool cleared() const {return music || swapTick || arcade.busy();}
    const Breed& breed() const {return breeds[cat];}
    int greetLength() const {return int(breed().greeting.seconds*240+.5f);}
    // The body is committed to a finite move that no request may cut short.
    bool engaged() const {return incoming>=0 || greetTick;}
    void seat(int next) {
        cat=next;
        incoming=-1;shiftTick=0;greetTick=0;greeted=false;
        dynamics={}; // the offsets were the other cat's
        brain.personality(breed().nature);
        brain.favour(breed().habit);
    }
    void shift() {
        // Wait for the last contact, like any other whole-body request.
        bool free=!trip.away() && !approaching() && brain.current()==Behavior::None && !drag &&
                  reply.response==Gesture::None && pawsClear();
        if(incoming<0 || (!shiftTick && !free)) return;
        if(!walkIn) {seat(incoming);voice=CatCall::Arrive;return;}
        if(++shiftTick==Handoff::Arrive) voice=CatCall::Arrive;
        if(shiftTick==Handoff::Part-60) voice=CatCall::Answer;
        if(shiftTick==Handoff::length) seat(incoming);
    }
    void cancelWaiting() {reply.cancelWaiting();}
    void respond(Cue cue) {reply.respond(cue,onRim());}
    void interact(Scene& scene) const {
        reply.pose(scene,float(signals.focus()),float(look.x),idle,breed().snatch,onRim());
        auto& p=scene.pose;
        float nose=float(sniff.x);
        p.lean+=nose*12;
        p.nod+=.075f*nose;
    }
    static constexpr double dt=1./240;
    double carry=0,time=0;
    Demo demo=Demo::Keys;
    bool live=false;
    DeskInput input;
    DeskPaws paws;
    Trip trip;
    Dynamics dynamics;
    bool onRim() const {return trip.move==Trip::Move::Rim;}
    // Seconds at the taskbar without anyone playing. Counted from the arrival
    // and again from the end of everything done together.
    static constexpr double company=5;
    // Someone answers a cat that came by itself. From now on it stays for them.
    void adopt(bool camera) {
        if(!visiting) return;
        interrupt();
        visiting=false;summoned=camera;
        if(onRim()) signals.within(company);
    }
    void interrupt() {
        if(withdrawing) {brain.withdraw();withdrawing=false;}
        brain.interrupt();
    }
    void schedule() {
        if(!configured) return;
        pointerX.follow(cursor.x,12,dt);
        pointerY.follow(cursor.y,12,dt);
        bool floor=paws.floored();
        if(withdrawing && !floor) return;
        withdrawing=false;
        bool free=!arcade.busy() && !drag && !engaged() && !dj.busy() && !dj.playing() && reply.response==Gesture::None && !reply.pendingTicks && !followTicks && !input.busy();
        bool ready=free && ((!trip.away() && !approaching()) || (visiting && atRim()));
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
    // One step of the contact clock. The order of these stages matters.
    void tick() {
        signals.track(followTicks>0);
        if(followTicks) {signals.aim(finger);--followTicks;}
        signals.tick();
        reply.expire();
        answerWaiting();
        shift();
        swapDesk();
        schedule();
        auto action=brain.current();
        bool occupied=action!=Behavior::None;
        bool anchored=occupied && action!=Behavior::Approach && action!=Behavior::Return;
        time+=dt;
        bool called=signals.approaching();
        holdCall(called,anchored);
        bool striking=operate(called,occupied);
        advanceReply(called,anchored,striking);
        bool leave=called && !striking && paws.mousePhase==0 && incoming<0;
        leave=greet(leave,called,anchored);
        if(!reply.responseTick && !anchored && trip.travel(leave,breed()) && !visiting) {
            signals.within(company);signals.stay(company);
        }
        if(trip.crested()) sniff.v=9;
        sniff.follow(0,5,dt);
        attend(striking,occupied || engaged());
        wag();
        // A shift change holds the offsets as they are and fades them out.
        if(shiftTick) return;
        Scene soon,next;
        Dynamics::Input in{source(),behavior(),trip.walking()};
        if(in.walking) {soon=trip.later(BalanceController::foresight,breed(),time);in.soon=&soon;}
        // Walk a copy of the trip on, over the end of a move too.
        if(trip.away() && !onRim() && dynamics.looking()) {
            Trip ahead=trip;
            for(int i=0;i<ReachGuard::lead;i++) ahead.travel(leave,breed());
            next.clock=time+ReachGuard::lead*dt;
            ahead.pose(next,breed());
            in.next=&next;
        }
        dynamics.tick(authored(),in,dt);
    }
    // Names what authors the pose, so that a change of it can be smoothed.
    int source() const {
        const int response=reply.responseTick?int(reply.response):0;
        return ((int(behavior())*64+int(trip.move))*8+trip.node)*32+response*2+(greetTick>0);
    }
    // Take up the request kept from a walk or from another response.
    void answerWaiting() {
        if(reply.pendingTicks && reply.response==Gesture::None && (atRim() || (!trip.away() && !approaching()))) {
            if(atRim() || reply.pending.action!=Gesture::Pet) respond(reply.pending);
            reply.pending={};reply.pendingTicks=0;
        }
    }
    // A call that has to wait keeps its full time.
    void holdCall(bool called,bool anchored) {
        // A call made during sleep gets its full travel time after waking.
        if(called && !visiting && !trip.away() && (anchored || reply.responseTick))
            signals.beckon(finger,8.);
        // The wait begins when the answer to the last gesture is over.
        if(called && !visiting && onRim() && (anchored || reply.response!=Gesture::None || reply.pendingTicks))
            signals.stay(company+(reply.response==Gesture::Pet?breed().linger:0));
    }
    // Keys, mouse and console for one tick. True while something is struck.
    bool operate(bool called,bool occupied) {
        // Finish a key release even on a mid-stroke call.
        bool start=!occupied && !cleared() && !drag && !engaged() && reply.response==Gesture::None && !trip.away() && !live && demo==Demo::Keys && !called && paws.mousePhase==0 && !input.striking();
        paws.type(start,dt);
        bool strokes=paws.keying();
        if(live || input.striking()) {
            if(called || reply.response!=Gesture::None || trip.away()) input.cancel();
            input.tick(live && !cleared() && !occupied && !engaged() && !strokes,live && paws.liveGrip && paws.mousePhase==1,paws.mousePhase==0);
        }
        dj.tick(music && swapTick==swapTicks && !occupied && !drag && !engaged() && !called &&
                reply.response==Gesture::None && !trip.away() && paws.mousePhase==0);
        bool striking=strokes || input.striking() || dj.busy();
        if(!trip.away()) {
            // The other paw may go on striking keys meanwhile.
            const bool idle=!strokes && !dj.busy() && input.age[Bench::mouseHand]==DeskInput::length;
            bool free=idle && !occupied && !cleared() && !drag && !engaged() && reply.response==Gesture::None && !called;
            paws.reachMouse(free,live?input.wantsMouse():demo==Demo::Mouse,live,input,time,dt);
        }
        paws.trail(input,dj,dt);
        paws.liftKeyboard(striking,called);
        if(called || occupied || drag || engaged() || reply.response!=Gesture::None || trip.away())
            arcade.release();
        arcade.tick(!striking && paws.floored());
        return striking || arcade.busy();
    }
    // A response waits for the paws, and a call or its end cancels one not begun.
    void advanceReply(bool called,bool anchored,bool striking) {
        if(reply.response!=Gesture::None && !reply.responseTick &&
           ((!trip.away() && called) || (onRim() && !called))) reply.cancelWaiting();
        if(reply.response!=Gesture::None && !anchored && !engaged() && !striking && paws.floored()) ++reply.responseTick;
    }
    // Returns whether the cat may leave once any greeting is over.
    bool greet(bool leave,bool called,bool anchored) {
        if(!trip.away() && greetLength() && !reply.responseTick && !anchored) {
            // Each cat answers in its own way before standing up.
            if(greetTick) {
                if(++greetTick>=greetLength()) {greetTick=0;greeted=true;}
            } else if(!called) greeted=false;
            else if(leave && !greeted && !paws.keyboardLift) greetTick=1;
            leave=leave && greeted && !greetTick;
        }
        return leave;
    }
    // Tell the tail what the rest of the cat is up to.
    void wag() {
        double sweep=trip.whirl(breed());
        if(reply.response==Gesture::Pet) sweep+=.32*std::sin(pi*reply.responseTick/Reply::petTicks);
        TailLife::Input in;
        in.drive=float(sweep);
        in.stride=trip.phase(breed());
        in.walking=trip.walking();
        in.swing=idle.swing();
        in.flick=idle.flick();
        in.alert=float(signals.focus());
        in.shift=idle.shifting();
        in.busy=working;
        in.asleep=sleeping();
        in.homeward=trip.homeward();
        in.acting=!keepsTail(behavior()) || reply.responseTick || greetTick || shiftTick || (trip.away() && !in.walking);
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
        bool busyPaws=striking || paws.keyboardLift || paws.mousePhase>0;
        if(working && !busyPaws) idle.greet();
        working=busyPaws;
        double side=0;
        Point to=interest(busyPaws,occupied,side);
        busy.follow(busyPaws?1:0,5,dt);
        rock.follow(side,17,dt);
        turnTo(to);
        pupil.tick(pupilGoal(busyPaws),lids(),float(dt));
    }
    // What the eyes are after. `side` leans towards the paw that is working.
    Point interest(bool busyPaws,bool occupied,double& side) const {
        Point to=idle.gaze();
        if(busyPaws) {
            if(arcade.busy()) return arcade.gaze(side);
            to={eyeX.x,.84};
            for(int i=0;i<2;i++) {
                auto hit=paws.stroke(i,input,dj);
                if(!hit.active) continue;
                side+=(i?1:-1)*hit.aim;
                if(hit.aim>.25f && !hit.drop) to.x=.62*std::clamp((hit.point.x-Board::centerX)/76,-1.f,1.f);
            }
            if(paws.mousePhase>0) to={-.74+.014*paws.mouseOffset.x*paws.mouseGrip(),.80+.008*paws.mouseOffset.z*paws.mouseGrip()};
        } else if(occupied || trip.away()) {
            // Someone who only watches lets the eyes roam. During any other
            // action they still stray a little, as a fixed stare looks lifeless.
            const auto act=brain.current();
            const double roam=act==Behavior::Observe?.75:act==Behavior::Daydream?.4:act==Behavior::TrackMouse?0:.16;
            to={roam*idle.gaze().x,(trip.away()?.1:0)+roam*idle.gaze().y};
        }
        // From the taskbar the whole desktop is worth a look.
        if(onRim() && !occupied) to={1.15*idle.gaze().x,-.25+.5*idle.gaze().y};
        return to;
    }
    void turnTo(Point to) {
        // Eyes jump. Anything slower reads as a doll's.
        eyeX.follow(to.x,38,dt);
        eyeY.follow(to.y,38,dt);
        double focus=signals.focus();
        auto cue=signals.gaze();
        look.follow(lerp(eyeX.x,cue.x,focus),8.5,dt);
        lookY.follow(lerp(eyeY.x,cue.y,focus),8.5,dt);
        torso.follow(look.x,3.6,dt);
    }
    // Someone to look at opens the pupils and close work narrows them.
    float pupilGoal(bool busyPaws) const {
        float goal=Pupil::rest;
        if(greetTick) goal=Pupil::aim(breed().greeting.leaf,float(greetTick)/greetLength());
        else if(behavior()!=Behavior::None) goal=Pupil::aim(behavior(),brain.phase());
        else if(busyPaws) goal-=.16f;
        goal+=(1-goal)*.85f*float(signals.focus());
        if(onRim()) goal+=(1-goal)*.5f;
        if(reply.responseTick) {
            float t=float(reply.responseTick)/reply.length(),hold=ease(t/.15f)*ease((1-t)/.25f);
            goal+=((reply.response==Gesture::Pet?.45f:1.f)-goal)*hold;
        }
        return goal;
    }
    // Lids as the behaviours hold them, without the course of each blink.
    float lids() const {
        auto action=brain.current();
        bool shut=brain.napping() && action>=Behavior::Loaf && action<=Behavior::Curl;
        return shut?1.f:idle.lids();
    }
    // Where the eyes point, on the path or at a hand.
    void gazeEyes(Posture& p,Point gaze,float walking,float path,float focus) const {
        float eyesX=float(lerp(eyeX.x,gaze.x,focus)),eyesY=float(lerp(eyeY.x,gaze.y,focus));
        p.gazeX=std::clamp(eyesX*(1-path)+1.6f*p.yaw,-1.f,1.f);
        p.gazeY=eyesY*(1-walking*.68f)+.32f*walking;
        p.gazeX=std::clamp(p.gazeX+float(idle.fidget().x),-1.f,1.f);p.gazeY+=float(idle.fidget().y);
    }
    void expression(Posture& p,float focus) const {
        // Moods show while nothing else does. A call lights the eyes up, close
        // work narrows them and a tired cat lets the lids hang.
        const float own=(1-focus)*(1-float(busy.x))*(behavior()==Behavior::None && !reply.responseTick?1.f:.3f);
        const auto mood=idle.mood();
        p.eyes.wide=own*(mood.wide-.45f*ease((brain.state().sleepiness-.55f)/.45f))+.6f*p.attention-.10f*float(busy.x);
        p.eyes.smile=own*mood.smile+.14f*float(busy.x);
        p.eyes.spark=own*mood.spark+.75f*focus;
    }
    // The head follows the eyes and is never quite still.
    void holdHead(Posture& p,float walking,float path) const {
        p.yaw+=.38f*float(look.x)*(1-path);
        p.nod+=.145f*float(lookY.x)*(1-walking*.68f)+.05f*walking;
        // Nobody holds a head perfectly still. Asleep it rests on something.
        const float loose=sleeping()?.25f:1-.5f*walking,now=float(std::fmod(time,4096));
        auto drift=[&](uint32_t channel) {return loose*(.7f*murmur(.45f*now,channel)+.3f*murmur(1.3f*now,channel+8));};
        p.yaw+=.020f*drift(0);p.nod+=.015f*drift(1);p.tilt+=.018f*drift(2);
    }
    void shiftWeight(Scene& scene) const {
        auto& p=scene.pose;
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
    }
    // Gaze, mood and the small movements that are there between actions.
    void stir(Scene& scene,Point gaze) const {
        auto& p=scene.pose;
        // Check the path around the keys, then lift the eyes back to the hand.
        float walking=scene.depart*(1-scene.close);
        float path=walking*(1-.68f*p.attention);
        float focus=float(signals.focus());
        gazeEyes(p,gaze,walking,path,focus);
        expression(p,focus);
        holdHead(p,walking,path);
        shiftWeight(scene);
    }
    // What the cat is doing on top of its stance, in the order it applies.
    void act(Scene& scene) const {
        auto& p=scene.pose;
        dj.dance(p);
        if(greetTick) greetingPose(scene,breed().greeting,float(greetTick)/greetLength());
        if(behavior()!=Behavior::None) behaviorPose(scene,behavior(),brain.phase(),brain.style(),cartoon);
        twitch(p);
        interact(scene);
    }
    // Keep the limbs apart, whatever moved them.
    void part(Scene& scene) const {
        // Forepaws on the keys, the mouse, the taskbar or a jump keep their aim.
        const bool aimed=aloft() || (scene.depart<1 && behavior()==Behavior::None);
        Separation::resolve(scene.pose,{aimed,aimed,false,false});
    }
    void twitch(Posture& p) const {
        for(int i=0;i<4;i++) {
            const float jerk=idle.twitch(i);
            p.articulation[i].pitch+=.22f*jerk;
            for(auto& toe:p.articulation[i].toe) toe.curl+=.42f*jerk;
            p.ears[i%2]+=.35f*jerk;
        }
    }
    // The pose as the actions draw it, before anything with inertia. A shift
    // change adds the second cat to it later.
    Scene authored() const {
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
        trip.pose(scene,breed());
        p.squash*=cartoon.squash;
        for(int i=0;i<2;i++) p.ears[i]+=float(signals.ear())+idle.ears(i);
        stir(scene,gaze);
        // Finish withdrawing from the keys during the start of a rise.
        if(!trip.away() || paws.keyboardLift) paws.work(scene,input,dj,live);
        for(int i=0;i<6;i++) p.tail[i]=tail.joint(i,p.chest,p.hip);
        scene.cat=cat;
        scene.deck.swap=float(swapTick)/swapTicks;
        dj.show(scene.deck);
        if(!shiftTick) {
            act(scene);
            paws.carry(scene,input,dj);
            arcade.pose(scene);
        }
        return scene;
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
    Gesture reacting() const {return reply.responseTick?reply.response:Gesture::None;}
    void dragging(bool pressed) {
        if(pressed && !drag) interrupt();
        drag=pressed;
    }
    void recover() {
        brain.reset();
        withdrawing=visiting=summoned=drag=false;
        reply.reset();followTicks=0;
        finger=cursor={};
        signals={};
        look=lookY=eyeX=eyeY=torso=rock=busy=sniff=pointerX=pointerY={};working=false;pupil={};
        tail=TailLife{};
        auto board=input.board;
        input={};input.board=board;carry=0;
        arcade={};
        dj.reset();music=false;swapTick=0;
        if(shiftTick) seat(incoming);
        greetTick=0;greeted=false;voice=CatCall::None;
        trip.reset();
        paws.reset();
        dynamics={};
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
        int wait=trip.turnDelay(breed());
        if(shiftTick) wait+=Handoff::length-shiftTick;
        // A slow walk must not use up the time meant for the visit.
        if(!trip.away()) wait+=greetLength()+std::max(0,paced(breed(),584)-584);
        wait+=trip.jumpDelay(breed());
        signals.beckon(point,onRim()?company:8.+wait*dt);
    }
    bool approaching() const {return signals.approaching();}
    // Where the taskbar is: rig units down from the floor of the desk, and
    // the side to leave by. A trip in progress keeps its side.
    void taskbar(float down,bool byRight) {
        trip.below=std::clamp(down,Visit::shortest,Visit::longest);
        trip.toRight=byRight;
    }
    // Away from the seat, or on the way back to it.
    bool away() const {return trip.away();}
    // Off the desk: in the air, behind the taskbar or on it.
    bool aloft() const {return trip.aloft();}
    bool ontoRight() const {return trip.right;}
    bool unseen(const Scene& scene) const {return aloft() && Visit::unseen(scene,trip.drop);}
    // One on the way out, zero on the way home and smooth in between.
    float outward() const {return trip.outward(breed());}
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
               reply.response==Gesture::None && !reply.pendingTicks && !followTicks &&
               !trip.away() && !approaching() && signals.focus()<.01 &&
               !arcade.busy() && !paws.keying() && paws.floored() &&
               !(swapTick%swapTicks) && dj.still() && !input.busy() && input.perk()<.01 &&
               still(look) && still(lookY) && pupil.still() && std::abs(rock.x)<.01;
    }
    bool atRim() const {return onRim() && approaching();}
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
        if(action==Gesture::Track && (reply.response!=Gesture::None || reply.pendingTicks)) return false;
        if(action!=Gesture::Beckon && action!=Gesture::Track) {
            if(!atRim() && action==Gesture::Pet) return false;
            interrupt();
            adopt(true);
            // Keep one confirmed request through a walk or another response.
            // Recheck its destination on arrival and discard stale requests.
            if(reply.responseTick || (!atRim() && (trip.away() || approaching()))) reply.keep(cue);
            else respond(cue);
            input.cancel();
        }
        finger=cue.target;
        followTicks=action==Gesture::Five?Reply::fiveTicks:action==Gesture::Track?72:180;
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
    void cancelPending() {arcade.release();input.cancel();input.takeSound();}
    void clearIntent() {suppressTyping();cancelPending();}
    bool listening() const {
        return live && !cleared() && !engaged() && reply.response==Gesture::None && !reply.pendingTicks &&
               (visiting || (!trip.away() && !approaching()));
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
    void gamepad(const PadState& state) {
        if(!live || music || swapTick || drag || engaged() || reply.response!=Gesture::None ||
           reply.pendingTicks || (!visiting && (trip.away() || approaching()))) return;
        if(state.active() && !arcade.busy()) {
            if(!activity(false)) return;
            input.cancel();
        }
        arcade.sample(state);
    }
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
        Scene scene=authored();
        if(shiftTick) {
            Handoff::sample(scene,shiftTick,incoming);
            // Gone long before the first mark, so the two cats meet as drawn.
            const float left=1-ease(shiftTick/120.f);
            paws.carry(scene,input,dj,left);
            dynamics.apply(scene,left);
            Separation::resolve(scene.pose);
            Separation::resolve(scene.guest.pose);
            return scene;
        }
        dynamics.apply(scene);
        part(scene);
        return scene;
    }
};
} // namespace paw::npr
