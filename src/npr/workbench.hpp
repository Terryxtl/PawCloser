#pragma once
#include "../desk_input.hpp"
#include "ik.hpp"

namespace paw::npr {
inline Vec turn(Vec p,float yaw) {
    float c=std::cos(yaw),s=std::sin(yaw);
    return {c*p.x+s*p.z,p.y,c*p.z-s*p.x};
}
struct Placement {
    Vec origin{};
    float heading=0;
    Vec world(Vec p) const {return origin+turn(p,heading);}
    Vec local(Vec p) const {return turn(p-origin,-heading);}
};

// All distances are in rig units, before framing or rotating the camera.
struct Bench {
    static constexpr float pitch=10.5f,keyHeight=14,stroke=2.4f;
    static constexpr Vec mouseRest{95,19,89};
    static constexpr Vec rim{0,32,463};
    static Vec key(Key k) {
        return {-5+pitch*float(7.5-k.centerUnits()),keyHeight,127-pitch*k.row};
    }
    static Vec ledge(int i) {return {i?45.f:-45.f,rim.y,rim.z};}
    Vec mouse=mouseRest;
    struct Press {
        Key key{-1,-1};
        float drop=0;
    } press[2];
    float drop(Key k) const {
        for(auto a:press) if(a.key.row==k.row && a.key.col==k.col) return a.drop;
        return 0;
    }
};
struct Scene {
    Posture pose;
    Placement root;
    Bench bench;
    float depart=0,close=0,grip=0;
};

// The route knots describe the spine. The paws use a separate four-beat clock.
// Anchor each step in world space, including the heading of the planted pad.
class Route {
    struct Mark {float x,z,yaw;};
    static constexpr Mark marks[]={
        {0,0,0},{0,-24,-0.015f},{-7,-26,-0.712f},{-55,-9,-0.849f},
        {-106,30,-0.834f},{-154,55,-0.785f},{-155,85,-0.132f},{-158,106,0.012f},
        {-156,147,0.068f},{-140,171,0.426f},{-115,202,0.588f},{-70,251,0.616f},
        {-24,296,0.576f},{-3,326,0.429f},{0,334,0.266f},{0,360,0}
    };
    // From the rim towards the desk. One knot per return stride.
    static constexpr Mark home[]={
        {-8,335,-2.61f},{-43,272,-2.48f},{-125,197,-2.56f},{-164,132,-3.03f},
        {-164,51,-3.45f},{-104,-7,-4.02f},{-28,-32,-4.48f},{-12,-32,-4.70f}
    };
    // Cubic tangents keep the body moving across knots. Ease to rest
    // only at the desk and rim.
    static Placement track(float stride,bool returning=false) {
        // Keep the tight turns by the keys. Cover one extra stride of
        // path in the two slower stretches, leaving the long diagonal alone.
        float distance=stride+.4f*ease(stride-3)+.6f*ease(stride-6);
        int segments=returning?count:int(std::size(marks))-1;
        float s=returning?std::clamp(stride,0.f,float(count)):
                          std::clamp(distance/(count+1),0.f,1.f)*segments;
        auto mark=[&](int index) {
            int j=std::clamp(index,0,segments);
            auto m=returning?home[j]:marks[j];
            return Placement{{m.x,0,m.z},m.yaw};
        };
        int k=std::min(int(s),segments-1);
        float t=s-k,u=ease(t);
        auto a=mark(k),b=mark(k+1),prev=mark(k-1),next=mark(k+2);
        float l=k==0?0.f:.5f*t*(1-t)*(1-t);
        float r=k+1==segments?0.f:-.5f*t*t*(1-t);
        return {blend(a.origin,b.origin,u)+(b.origin-prev.origin)*l+(next.origin-a.origin)*r,
                a.heading+(b.heading-a.heading)*u+(b.heading-prev.heading)*l+(next.heading-a.heading)*r};
    }
    static Vec stance(int i,int landing,bool returning=false) {
        if(returning) {
            constexpr float width[][count+1]={
                {18,18,19,18,24,17,18,18},
                {18,20,18,19,20,23,18,18},
                {18,20,18,17,20,18,18,18},
                {18,19,23,20,22,18,22,18},
            };
            constexpr float depth[][count+1]={
                {48,48,48,48,44,32,48,48},
                {48,48,48,48,34,48,48,48},
                {-74,-72,-72,-56,-68,-74,-74,-74},
                {-74,-74,-66,-68,-74,-74,-74,-74},
            };
            return {(i%2?1.f:-1.f)*width[i][landing],i<2?12.f:11.f,depth[i][landing]};
        }
        // Half-width at each landing. Open the outside track on a turn,
        // then narrow both tracks under the body on the straight.
        constexpr float widthAt[][count+1]={
            {18,23,9,18,15,23,21,12},
            {12,30,25,7,15,14,17,17},
            {17,19,22,29,17,17,14,28},
            {18,5,8,26,20,22,23,17}
        };
        // Shorten the stance at the two tight bends beside the keys.
        // The inner paw can then pass the outer one without a wide sidestep.
        constexpr float depthAt[][4]={
            {48,30,52,32},{48,38,34,33},{-74,-59,-76,-59},{-74,-60,-78,-59}
        };
        float width=widthAt[i][landing];
        float depth=depthAt[i][landing<4?landing:0];
        return {i%2?width:-width,i<2?12.f:11.f,depth};
    }
    struct Print { Vec point; float yaw; };
    struct Step {
        float lift,duration;
        explicit Step(int i) {
            auto timing=i<2?foreStep:hindStep;
            lift=.5f*(i%2+float(timing.lift));
            duration=.5f*float(timing.land-timing.lift);
        }
        float support(int landing) const {return landing+lift+.5f*(duration-1);}
    };
    // Aim at the midpoint of the next support interval except at rest.
    static Print footprint(int i,int landing,bool returning) {
        float t=landing==0 || landing==count?float(landing):Step(i).support(landing);
        auto root=track(t,returning);
        return {root.world(stance(i,landing,returning)),root.heading};
    }
    static float lookAhead(float s,bool returning) {
        return .38f*(track(s+.20f,returning).heading-track(s,returning).heading)*ease(s*3);
    }
    static void place(Scene& scene,int i,float phase,Print a,Print b,float height) {
        auto& p=scene.pose;
        auto& control=p.articulation[i];
        Step timing(i);
        float step=ease((phase-timing.lift)/timing.duration);
        float swing=4*step*(1-step);
        Vec goal=blend(a.point,b.point,step);
        goal.y+=height*swing;
        p.paw[i]=scene.root.local(goal);
        control.anchorYaw=a.yaw+(b.yaw-a.yaw)*step-scene.root.heading;
        control.pitch=.32f*swing*(1-2*step);
        for(auto& toe:control.toe) toe.curl=.25f*swing*(1-step);
    }
public:
    static constexpr int count=7;
    static_assert(std::size(home)==count+1);
    // One stride to stand and one to place both paws on the rim.
    static constexpr int end=count+2;
    static float weightShift(float s) {
        return s>0 && s<count?std::sin(2*pi*s):0.f;
    }
    // A node is the number of completed outbound strides. Both tracks
    // share the same eight decision points, in opposite order.
    static int turnSteps(int node) {
        constexpr int cycles[count+1]={4,8,7,7,7,7,7,5};
        return cycles[node];
    }
    static void pivot(Scene& scene,int node,float s,bool toDesk) {
        int steps=turnSteps(node);
        auto out=track(float(node)),back=track(float(count-node),true);
        // Finish the last quarter turn in the same direction as the walk.
        if(!node) out.heading-=2*pi;
        constexpr Vec center{0,0,-13};
        auto pivotAt=[&](float t) {
            // Gather the paws before rotating about the midpoint of the
            // stance. Ramp the angular speed up and down over .4 cycles.
            float length=steps-1.4f;
            float elapsed=std::clamp(t-.7f,0.f,length);
            float d=std::min(elapsed,length-elapsed);
            float travel=d<.4f?d*d/.8f:d-.2f;
            float u=travel/(length-.4f);
            if(elapsed>length*.5f) u=1-u;
            if(!toDesk) u=1-u;
            float yaw=out.heading+(back.heading-out.heading)*u;
            return Placement{blend(out.world(center),back.world(center),u)-turn(center,yaw),yaw};
        };
        scene.root=pivotAt(s);
        auto& p=scene.pose;
        scene.depart=p.head=p.chest=p.reach=1;
        p.hip=p.shoulder=.82f;
        p.balance=2*std::sin(2*pi*s);
        float lead=.55f*(pivotAt(s+.4f).heading-scene.root.heading);
        // Carry the walking head lead across either end of the turn.
        float t=toDesk?s:steps-s;
        lead+=lookAhead(float(node),false)*(1-ease(t));
        lead+=lookAhead(float(count-node),true)*(1-ease(steps-t));
        p.yaw+=lead;
        int cycle=std::min(int(s),steps-1);
        for(int i=0;i<4;i++) {
            p.articulation[i].tuck=1;
            auto anchor=[&](int k) {
                if(k==0 || k==steps) {
                    bool returning=(k==steps)==toDesk;
                    auto pad=footprint(i,returning?count-node:node,returning);
                    if(!node && !returning) pad.yaw-=2*pi;
                    return pad;
                }
                auto root=pivotAt(Step(i).support(k));
                // Stagger in depth so the inside pad can pass its partner.
                // The first two bends by the keys have asymmetric prints.
                Vec foot{i%2?19.f:-19.f,i<2?12.f:11.f,(i<2?22.f:-48.f)+(i%2?17.f:-17.f)};
                if(i==2 && k==1 && toDesk && node<=2) foot.x=-24;
                if(i==3 && k==steps-1 && !toDesk && node==1) foot.x=17;
                if(i==3 && !node) foot.x=21;
                return Print{root.world(foot),root.heading};
            };
            place(scene,i,s-cycle,anchor(cycle),anchor(cycle+1),7);
        }
    }
    static void sample(Scene& scene,float progress,bool returning=false) {
        auto& p=scene.pose;
        float rise=ease(progress),atEdge=ease(progress-count-1);
        scene.depart=rise;
        scene.close=atEdge;
        p.chest=p.head=p.reach=rise;
        p.shoulder=p.hip=.82f*rise-.12f*atEdge;
        float s=std::clamp(progress-1,0.f,float(count));
        scene.root=track(s,returning);
        float wave=weightShift(s);
        p.balance=3.6f*wave;
        p.breath-=.65f*wave*wave;
        p.yaw+=lookAhead(s,returning);
        for(int i=0;i<4;i++) {
            Vec rest=stance(i,progress<1?0:count);
            auto& control=p.articulation[i];
            control.tuck=1;
            if(progress<1) {
                float step=ease((progress-.36f*(i%2))/.64f);
                control.tuck=step;
                Vec home=i<2?Vec{i?34.f:-34.f,44,89}:Posture{}.paw[i];
                p.paw[i]=blend(home,rest,step);
                p.paw[i].y+=(i<2?21:16)*4*step*(1-step);
            } else if(progress>count+1 && i<2) {
                float step=ease((progress-count-1-.31f*i)/.69f);
                Vec edge=scene.root.local(Bench::ledge(i))+Vec{0,12,0};
                p.paw[i]=blend(rest,edge,step);
                p.paw[i].y+=19*4*step*(1-step);
                control.support=Bench::rim.y*step;
            } else {
                int cycle=std::min(int(s),count-1);
                place(scene,i,s-cycle,footprint(i,cycle,returning),
                      footprint(i,cycle+1,returning),i<2?12.f:10.f);
            }
        }
    }
};

class Workbench {
    Motion signals;
    Spring look,tail[6];
    static constexpr double dt=1./240;
    double carry=0,time=0,beat=0;
    bool typing=true,live=false;
    DeskInput input;
    // A reach and its release are separate complete motions.
    bool reaching=false,liveGrip=false;
    Vec mouseOffset{};
    // Only the stand and ledge gestures play in both directions. Walks
    // always advance, joining the other track through a complete turn.
    enum class Move { Desk, Rise, Out, Reach, Rim, Lower, TurnHome, Home, TurnOut, Sit };
    Move move=Move::Desk;
    int node=0,elapsedTicks=0;
    float mousePhase=0;
    // Shorter return strides and small turning steps use a quicker cadence.
    static constexpr int stride=160,homeStride=116,pivotStride=72,stand=126,reach=90;
    int duration() const {
        switch(move) {
        case Move::Rise: case Move::Sit: return stand;
        case Move::Out: return stride;
        case Move::Home: return homeStride;
        case Move::Reach: case Move::Lower: return reach;
        case Move::TurnHome: case Move::TurnOut: return Route::turnSteps(node)*pivotStride;
        default: return 0;
        }
    }
    void travel(bool called) {
        if(elapsedTicks==duration()) {
            // Re-read the latest intent only after the final contact.
            switch(move) {
            case Move::Desk: if(called) move=Move::Rise; break;
            case Move::Sit: move=called?Move::Rise:Move::Desk; break;
            case Move::Rim: if(!called) move=Move::Lower; break;
            case Move::Reach: move=called?Move::Rim:Move::Lower; break;
            case Move::Out: ++node; [[fallthrough]];
            case Move::Rise: case Move::Lower: case Move::TurnOut:
                if(called) move=node==Route::count?Move::Reach:Move::Out;
                else move=node==0?Move::Sit:Move::TurnHome;
                break;
            case Move::Home: --node; [[fallthrough]];
            case Move::TurnHome:
                move=called || node==0?Move::TurnOut:Move::Home;
                break;
            }
            elapsedTicks=0;
        }
        if(move!=Move::Desk && move!=Move::Rim) ++elapsedTicks;
    }
    float phase() const {
        if(move==Move::TurnHome || move==Move::TurnOut) return float(elapsedTicks)/pivotStride;
        if(move==Move::Home) return float(elapsedTicks)/homeStride;
        if(move==Move::Out) return float(elapsedTicks)/stride;
        return 0;
    }
    void pose(Scene& scene) const {
        float t=float(elapsedTicks)/std::max(1,duration());
        switch(move) {
        case Move::Desk: Route::sample(scene,0); break;
        case Move::Rise: Route::sample(scene,t); break;
        case Move::Sit: Route::sample(scene,1-t); break;
        case Move::Out: Route::sample(scene,1+node+t); break;
        case Move::Reach: Route::sample(scene,Route::end-1+t); break;
        case Move::Rim: Route::sample(scene,Route::end); break;
        case Move::Lower: Route::sample(scene,Route::end-t); break;
        case Move::Home: Route::sample(scene,1+Route::count-node+t,true); break;
        case Move::TurnHome: case Move::TurnOut:
            Route::pivot(scene,node,phase(),move==Move::TurnHome);
            break;
        }
    }
    int activeKey[2]={0,-1};
    void tick() {
        signals.advance(dt);
        time+=dt;
        bool called=signals.approaching();
        // Finish a key release even on a mid-stroke call.
        bool start=move==Move::Desk && !live && typing && !called && mousePhase==0 && !input.striking();
        if(start || activeKey[0]>=0 || activeKey[1]>=0) {
            beat=std::fmod(beat+dt,Phrase::period);
            for(int j=0;j<8;j++) {
                double offset=std::remainder(beat-Phrase::onset[j],Phrase::period);
                int& active=activeKey[j%2];
                if(start && offset>=-.17 && offset<-.17+dt) active=j;
                if(active==j && offset>=.21) active=-1;
            }
        }
        bool demo=activeKey[0]>=0 || activeKey[1]>=0;
        if(live || input.striking()) {
            if(called || move!=Move::Desk) input.cancel();
            input.tick(live && !demo && mousePhase==0,live && liveGrip && mousePhase==1);
        }
        bool striking=demo || input.striking();
        if(move==Move::Desk && !striking) {
            float delta=float(dt/.42);
            if(mousePhase==0) liveGrip=live;
            if(mousePhase==0 || mousePhase==1)
                reaching=!called && liveGrip==live && (live?input.wantsMouse():!typing);
            mousePhase=std::clamp(mousePhase+(reaching?delta:-delta),0.f,1.f);
            if(reaching) {
                auto m=input.movement();
                mouseOffset=liveGrip?Vec{float(m.x),0,float(m.y)}:
                    Vec{1.5f*std::sin(float(time)*4),0,9*std::cos(float(time)*3)};
            }
        }
        travel(called && !striking && mousePhase==0);
        // Use the 3D route clock here. The 2D portrait pivots at other
        // times and its projected head turn would snap the skull sideways.
        look.follow(signals.state().gaze.x,12,dt);
        double sweep=.10*std::sin(time*2.42)+.035*std::sin(time*4.13)
                     -.085*std::sin(2*pi*phase());
        for(auto& joint:tail) sweep=joint.follow(sweep,21,dt);
    }
    void work(Scene& scene) const {
        auto& p=scene.pose;
        for(int i=0;i<2;i++) {
            auto& hand=p.paw[i];
            int j=activeKey[i];
            if(j>=0 || input.age[i]<DeskInput::length) {
                double t=j>=0?std::remainder(beat-Phrase::onset[j],Phrase::period):input.offset(i);
                Key key=j>=0?Phrase::keys[j]:DeskInput::pads[i];
                float aim=float(ramp(t,-.17,-.04)*(1-ramp(t,.12,.21)));
                float land=float(ramp(t,-.11,0)*(1-ramp(t,.10,.19)));
                float drop=Bench::stroke*float(ramp(t,0,.028)*(1-ramp(t,.062,.10)));
                Vec cap=Bench::key(key);
                hand=blend(hand,cap,aim);
                hand.y=44-(44-12-cap.y)*land-drop;
                p.articulation[i].support=cap.y;
                p.articulation[i].travel=drop;
                scene.bench.press[i]={key,drop};
                p.nod+=.011f*drop;
            }
        }
        if(live) {
            p.ears[0]+=float(input.perk());
            p.ears[1]+=.75f*float(input.perk());
        }
        if(mousePhase==0) return;
        float grip=ease((mousePhase-.81f)/.19f);
        float follow=ease(mousePhase/.81f);
        scene.grip=grip;
        auto& mouse=scene.bench.mouse;
        mouse=mouse+mouseOffset*grip;
        if(live) p.nod+=.065f*float(input.push())*grip;
        p.paw[1]=blend(p.paw[1],mouse+Vec{0,12,0},follow);
        p.paw[1].y+=12*4*follow*(1-follow);
        p.articulation[1].support=mouse.y*follow;
        p.balance=12*follow;
        p.yaw+=.22f*follow;
    }
public:
    void aim(Point point) {signals.aim(point);}
    // Leave time to look around after the longer route around the keyboard.
    void beckon(Point point) {
        // A call during a turn may need a second turn before it can leave.
        int wait=0;
        if(move==Move::TurnHome || move==Move::TurnOut) wait=duration()-elapsedTicks;
        if(move==Move::TurnHome) wait+=duration();
        if(move==Move::Home) wait=duration()-elapsedTicks+Route::turnSteps(node-1)*pivotStride;
        signals.beckon(point,8.+wait*dt);
    }
    bool approaching() const {return signals.approaching();}
    void retreat() {signals.retreat();}
    void setTyping(bool value) {typing=value;signals.setTyping(!live && typing);}
    void setLive(bool value) {
        live=value;
        clearIntent();
        signals.setTyping(!live && typing);
    }
    void suppressTyping() {input.suppressTyping();}
    void clearIntent() {suppressTyping();input.cancel();input.takeSound();}
    bool listening() const {return live && move==Move::Desk && !approaching();}
    void tap() {if(listening()) input.tap();}
    void mouse(MouseChange m) {if(listening()) input.mouse(m);}
    DeskSound takeSound() {
        auto s=input.takeSound();
        return live?s:DeskSound::Silent;
    }
    Scene advance(double elapsed) {
        carry+=std::clamp(elapsed,0.,.1);
        while(carry+1e-12>=dt) {tick();carry-=dt;}
        auto& cue=signals.state();
        Scene scene;
        auto& p=scene.pose;
        p.breath=float(cue.breath);
        p.blink=float(cue.blink);
        p.attention=float(cue.curiosity);
        p.ears={float(cue.ear),float(cue.ear)};
        p.yaw=.38f*float(look.x);
        p.nod=.145f*float(cue.gaze.y);
        p.gazeX=float(cue.gaze.x);
        p.gazeY=float(cue.gaze.y);
        pose(scene);
        if(move==Move::Desk) work(scene);
        for(int i=0;i<6;i++)
            p.tail[i]={p.chest,p.hip,float(tail[i].x),.10f*std::sin(float(time)*3-.4f*i)};
        return scene;
    }
};
} // namespace paw::npr
