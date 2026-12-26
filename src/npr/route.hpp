#pragma once
#include "../desk_input.hpp"
#include "ik.hpp"
#include "deck.hpp"
#include "arcade.hpp"
#include "gait_adaptation.hpp"
#include "motion_variation.hpp"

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
    static constexpr float keyHeight=14,stroke=2.4f;
    // On the right of the cat, which is the left of the picture. Clear the full
    // pad on the outermost keys.
    static constexpr int mouseHand=0;
    static constexpr Vec mouseRest{-102.5f,19,89};
    // Upper edge of the taskbar, one leap below the desk and in front of it.
    static constexpr Vec rim{0,-260,295};
    const Board* board=&Board::compact();
    static Vec key(Key k,const Board& board=Board::compact()) {
        auto& cap=board.cap(k);
        return {cap.x,keyHeight,cap.z};
    }
    static Vec ledge(int i) {return {i?66.f:-66.f,rim.y,rim.z};}
    Vec mouse=mouseRest;
    float mouseYaw=0;
    struct Press {
        Key key{-1,-1};
        float drop=0;
        const wchar_t* legend=nullptr;
    } press[2];
    float drop(Key k) const {
        for(auto a:press) if(a.key.row==k.row && a.key.col==k.col) return a.drop;
        return 0;
    }
};
struct Scene {
    int cat=0; // index into breeds
    double clock=0; // Seconds of animation, for everything with inertia.
    float give=1;   // How far loose flesh trails behind the bones.
    // A second cat shares the floor and depth buffer during a shift change.
    struct Guest {
        int cat=-1;
        Posture pose;
        Placement root;
    } guest;
    // Camera for the shift change. Zero leaves the desk framing untouched.
    float wide=0,pan=0;
    Posture pose;
    Placement root;
    Bench bench;
    DeckPose deck;
    ArcadePose arcade;
    Point pointer{};
    float depart=0,close=0,grip=0,heart=0,margin=0;
    bool perched=false; // behind the taskbar on a visit
    float speed=1; // of the walk, relative to the tuxedo
    MotionVariation variation;
    // How much of the drawn sway of a walk this one has.
    float sway() const {return GaitAdaptation(speed).sway*variation.sway(clock);}
};

// The route knots describe the spine. The paws use a separate four-beat clock.
// Anchor each step in world space, including the heading of the planted pad.
class Route {
public:
    // Strides between the desk and the side it leaps from, each a little longer
    // than the legs.
    static constexpr int count=2;
protected: // The shift change walks its own line with the same gait.
    struct Mark {float x,z,yaw;};
    // Out from behind the keyboard to the side of the desk.
    static constexpr Mark marks[]={
        {0,0,0},{8,-25,.28f},{-22,-28,-.48f},{-58,-3,-.78f},{-103,20,-.9f},{-160,39,-.78f}
    };
    // From the landing beside the desk to the seat.
    static constexpr Mark home[]={
        {-164,42,-3.65f},{-105,-7,-4.1f},{-52,-33,-4.48f},{-12,-32,-4.7f}
    };
    // The knot below the hips at the end of each stride, outbound and homeward.
    // Slow down over the last one and gather for the leap.
    static constexpr float pace[2][count+1]={
        {0,2.2f,5},
        {0,1.25f,3}
    };
    static float knot(float stride,bool returning) {
        const auto& at=pace[returning];
        stride=std::clamp(stride,0.f,float(count));
        int k=std::min(int(stride),count-1);
        float t=stride-k,step=at[k+1]-at[k];
        float a=k?.5f*(at[k+1]-at[k-1]):step,b=k+1<count?.5f*(at[k+2]-at[k]):step;
        return at[k]+step*ease(t)+t*(1-t)*((1-t)*a-t*b);
    }
    // Units per tick at the end of the walk home. The cat does not stop before
    // it turns into the seat.
    static constexpr float carry=.45f;
    // Cubic tangents keep the body moving across knots. Ease to rest
    // only at the side it leaps from, and rise from rest.
    static Placement track(float stride,bool returning=false) {
        const int segments=int(returning?std::size(home):std::size(marks))-1;
        const float s=knot(stride,returning);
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
        Vec onward{};
        if(returning && k+1==segments) {
            const float knots=pace[1][count]-pace[1][count-1];
            onward=turn({0,0,-carry*strideTicks(1,true)/knots},b.heading)*(t*t*(1-t));
        }
        return {blend(a.origin,b.origin,u)+(b.origin-prev.origin)*l+(next.origin-a.origin)*r+onward,
                a.heading+(b.heading-a.heading)*u+(b.heading-prev.heading)*l+(next.heading-a.heading)*r};
    }
    // Half-width and depth of each paw at every landing, outbound and homeward.
    // Both tracks run under the body on the straight. The outside one opens in a
    // turn, and the inner paw lands short of the outer one to pass it.
    static constexpr float trackWidth[2][4][count+1]={
        {{18,14,15},{18,7,13},{18,15,13},{18,7,20}},
        {{16,15,18},{13,14,18},{18,14,18},{19,23,18}}
    };
    static constexpr float trackDepth[2][4][count+1]={
        {{48,9,48},{48,43,28},{-74,-75,-85},{-74,-56,-64}},
        {{44,22,48},{54,32,48},{-70,-51,-74},{-74,-73,-74}}
    };
    static Vec stance(int i,int landing,bool returning=false) {
        float width=trackWidth[returning][i][landing];
        return {i%2?width:-width,i<2?12.f:11.f,trackDepth[returning][i][landing]};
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
    // The landings between follow the speed of the cat and the bend.
    static Print footprint(int i,int landing,bool returning,float speed=1) {
        const auto& root=under(i,landing,returning).root;
        Vec foot=stance(i,landing,returning);
        if(landing && landing<count) foot.z+=adapted(i,landing,returning,speed).reach;
        return {root.world(foot),root.heading};
    }
    // The stride that ends at a landing.
    static GaitAdaptation adapted(int i,int landing,bool returning,float speed) {
        return {speed,under(i,landing,returning).turn,i%2?1.f:-1.f,i<2};
    }
    // The spine under a landing and the bend of the stride to it. Neither
    // depends on the cat, and a walk asks for them all the time.
    struct Landing { Placement root; float turn=0; };
    static const Landing& under(int i,int landing,bool returning) {
        using Table=std::array<std::array<std::array<Landing,count+1>,4>,2>;
        static const Table table=[] {
            Table made{};
            for(int way=0;way<2;way++) for(int paw=0;paw<4;paw++) for(int k=0;k<=count;k++) {
                const float t=k==0 || k==count?float(k):Step(paw).support(k);
                made[way][paw][k]={track(t,way),track(float(k),way).heading-track(float(k-1),way).heading};
            }
            return made;
        }();
        return table[returning][i][landing];
    }
    static float lookAhead(float s,bool returning) {
        return .68f*(track(s+.38f,returning).heading-track(s,returning).heading)*ease(s*3);
    }
    static constexpr float foreLift=14,hindLift=12;
    static void place(Scene& scene,int i,float phase,Print a,Print b,float height) {
        Step timing(i);
        swing(scene,i,(phase-timing.lift)/timing.duration,a,b,height);
    }
    // Carry a paw from one print to the next, t running from lift to landing.
    static void swing(Scene& scene,int i,float t,Print a,Print b,float height) {
        auto& p=scene.pose;
        auto& control=p.articulation[i];
        t=std::clamp(t,0.f,1.f);
        float step=ease(t);
        Vec goal=blend(a.point,b.point,step);
        Vec stride=b.point-a.point;
        float air=float(pawLift(t));
        // Swing a little outwards, clear of the leg that carries the weight.
        float yaw=a.yaw+(b.yaw-a.yaw)*step;
        goal=goal+turn({(i%2?1.f:-1.f)*(i<2?2.f:4.5f)*air,0,0},yaw);
        // A gathering step at a turn barely leaves the floor.
        goal.y+=height*air*(.60f+.40f*ease(dot(stride,stride)/3600));
        p.paw[i]=scene.root.local(goal);
        control.anchorYaw=yaw-scene.root.heading;
        float fold=air*(1-step);
        control.pitch=.48f*fold-.28f*air*step;
        control.roll=(i%2?-.11f:.11f)*fold;
        // The hock folds behind the hind leg and opens before it lands.
        control.hock=.20f*fold-.06f*air*step;
        for(auto& toe:control.toe) toe.curl=.38f*fold-.10f*air*step;
    }
    // A walk in one place. Every wave follows the footfalls of the stride: the
    // left paws swing in the first half, hind before fore, then the right ones.
    // `sway` scales all but what the reach of the forelegs rests on: the rise
    // of the shoulders, the lean and the twist.
    static void carryWeight(Posture& p,float s,float strength,float sway=1) {
        auto wave=[&](float peak,float beats=1) {return sway*strength*std::cos(2*pi*beats*(s-peak));};
        auto carried=[&](float peak,float beats=1) {return strength*std::cos(2*pi*beats*(s-peak));};
        // Each girdle vaults over its supporting leg, shoulders after hips,
        // and shifts across to it.
        float rise=wave(.355f,2);
        p.shoulder+=.034f*carried(.355f,2); // as drawn, unlike `rise` below
        p.hip+=.038f*wave(.155f,2);
        p.balance+=4.6f*wave(.33f);
        p.hipShift+=4.6f*wave(.33f)+5.4f*wave(.14f);
        p.lean+=2.2f*carried(.23f,2);
        p.squash+=.014f*wave(.40f,2);
        // The back curves towards the hind paw that lands ahead, and the
        // shoulders turn with the foreleg that reaches.
        float reach=wave(.60f);
        p.bend-=.32f*wave(.29f);
        p.twist+=.105f*carried(.60f);
        // The neck gives, so the head rides level and drifts far less than
        // the chest. It dips a little after each forepaw lands.
        p.neck.x-=10*reach;
        p.neck.y-=1.8f*rise;p.neck.z-=1.4f*wave(.23f,2);
        p.nod+=.026f*wave(.52f,2);
        p.tilt+=.026f*wave(.45f);
        p.yaw+=.040f*wave(.36f);
    }
    // Pick the gait up over the first strides and let it settle at a stop.
    // On the way to the seat some of it is left.
    static constexpr float stroll=.5f;
    static float gait(float s,int strides,float left=0,float begun=0) {
        return (begun+(1-begun)*ease(s/.7f))*(left+(1-left)*ease((strides-s)/.7f));
    }
public:
    // One stride to stand and then the walk to the side of the desk.
    static constexpr int end=count+1;
    // A node is the number of completed outbound strides. Both tracks
    // share the same three decision points, in opposite order.
    static int strideTicks(int node,bool returning) {
        // Linger at the keyboard bend, then gather before the leap.
        constexpr int out[]={220,228};
        constexpr int homeward[]={180,184};
        return returning?homeward[count-node]:out[node];
    }
    // A few long steps rather than a shuffle on the spot, at a steady cadence.
    static constexpr int pivotTicks=124;
    static int turnSteps(int node) {
        constexpr int cycles[count+1]={3,5,5};
        return cycles[node];
    }
    // Share of the turn done after s steps. The hips wait for the first paws
    // to gather, wind up over one step and arrive just before the last contact.
    // To the left that is the third paw, to the right the last one.
    static float turned(int node,float s,bool toDesk) {
        constexpr float rest=.42f,ramp=1.25f;
        const float wait=toDesk!=(node==0)?.30f:.70f;
        float length=turnSteps(node)-wait-rest;
        float x=std::clamp(s-wait,0.f,length);
        auto run=[&](float d) {
            float t=std::min(1.f,d/ramp);
            return ramp*t*t*t*(1-.5f*t)+std::max(0.f,d-ramp);
        };
        float half=run(length*.5f);
        return .5f+.5f*(x<length*.5f?run(x)-half:half-run(length-x))/half;
    }
    // Angle the hips cover in half a step. The tail trails behind them.
    static float whirl(int node,float s,bool toDesk) {
        float span=track(float(count-node),true).heading-track(float(node)).heading+(node?0.f:2*pi);
        return (toDesk?span:-span)*(turned(node,s,toDesk)-turned(node,s-.5f,toDesk));
    }
    // Where the first, the middle and the last steps of a turn land, turning
    // right and left. The two sides are staggered so the inside pad can pass.
    static constexpr Vec pivotFoot[2][3][4]={
        {{{-9,0,8},{24,0,11},{-20,0,-42},{17,0,-38}},
         {{-26,0,-3},{19,0,19},{-24,0,-29},{19,0,-17}},
         {{-20,0,17},{19,0,21},{-20,0,-33},{16,0,-38}}},
        {{{-4,0,-13},{21,0,26},{-18,0,-47},{20,0,-27}},
         {{-19,0,8},{26,0,14},{-25,0,-47},{15,0,-11}},
         {{-18,0,8},{19,0,20},{-25,0,-44},{15,0,-34}}}
    };
    static void pivot(Scene& scene,int node,float s,bool toDesk) {
        const int steps=turnSteps(node);
        const bool left=toDesk!=(node==0);
        auto out=track(float(node)),back=track(float(count-node),true);
        // Finish the last quarter turn in the same direction as the walk.
        if(!node) out.heading-=2*pi;
        // Step round the haunches rather than the middle of the back.
        constexpr Vec center{0,0,-22};
        auto pivotAt=[&](float t) {
            float u=turned(node,t,toDesk);
            if(!toDesk) u=1-u;
            float yaw=out.heading+(back.heading-out.heading)*u;
            return Placement{blend(out.world(center),back.world(center),u)-turn(center,yaw),yaw};
        };
        // The chest leads the hips into the turn and the head leads the chest.
        constexpr float chest=.36f,face=.74f; // steps ahead of the hips
        auto twistAt=[&](float t) {return ease(t*3)*(pivotAt(t+chest).heading-pivotAt(t).heading);};
        auto& p=scene.pose;
        scene.root=pivotAt(s);
        // Carry the speed of the walk into the turn and out of it again.
        // At the desk it only serves a cat called back at the end of its walk.
        const bool homecoming=node==0;
        if(node!=count) {
            constexpr float h=.02f;
            auto glide=[&](bool returning,float left,float sign) {
                float n=float(returning?count-node:node);
                auto a=track(sign>0?n-h:n,returning),b=track(sign>0?n:n+h,returning);
                int from=node-(sign>0)*(returning?-1:1);
                float k=sign*left*std::exp(-3.2f*left)*ease(steps-left)*pivotTicks/(h*strideTicks(from,returning));
                scene.root.origin=scene.root.origin+(b.origin-a.origin)*k;
                scene.root.heading+=(b.heading-a.heading)*k;
            };
            glide(!toDesk,s,1);
            if(!homecoming) glide(toDesk,steps-s,-1);
        }
        scene.depart=p.head=p.chest=p.reach=1;
        p.hip=p.shoulder=.82f;
        float twist=twistAt(s);
        // Carry the walking lead of the head and chest across either end.
        const float t=toDesk?s:steps-s;
        const float join=lookAhead(float(node),false)*(1-ease(t))+
                         lookAhead(float(count-node),true)*(1-ease(steps-t));
        p.twist+=twist+.35f*join;
        p.bend+=.45f*twist;
        p.balance+=9*twist;
        p.tilt-=.16f*twist;
        p.yaw+=twist+join+ease(s*1.6f)*(pivotAt(s+face).heading-pivotAt(s+chest).heading);
        if(homecoming) lead(p,0,1-ease(s));
        int cycle=std::min(int(s),steps-1);
        for(int i=0;i<4;i++) {
            p.articulation[i].tuck=1;
            auto anchor=[&](int k) {
                if(k==0 || k==steps) {
                    bool returning=(k==steps)==toDesk;
                    auto pad=footprint(i,returning?count-node:node,returning,scene.speed);
                    if(!node && !returning) pad.yaw-=2*pi;
                    return pad;
                }
                float at=Step(i).support(k);
                auto root=pivotAt(at);
                const Vec& print=pivotFoot[left][k==1?0:k==steps-1?2:1][i];
                Vec foot{print.x,i<2?12.f:11.f,print.z};
                if(i>=2) return Print{root.world(foot),root.heading};
                // Forepaws land under the chest, which is already further round.
                Vec hinge{0,0,Spine::hinge};
                float ahead=twistAt(at);
                return Print{root.world(turn(foot-hinge,ahead)+hinge),root.heading+ahead};
            };
            place(scene,i,s-cycle,anchor(cycle),anchor(cycle+1),8.5f);
        }
        // Both ends of the route come to rest. The turns between them join a walk.
        float moving=homecoming?(s<1?stroll:0.f):node==0 || node==count?0.f:1.f;
        float strength=.55f+(moving-.55f)*(1-ease(std::min(s,steps-s)/.8f));
        carryWeight(p,s,strength,scene.sway());
    }
    // The last quarter turn at the desk runs into the seat. The forepaws land
    // first and carry the chest round, the hind paws step straight to where a
    // seated cat keeps them, and the rump sinks while the hips still turn.
    static constexpr int settleTicks=372;
    struct Hop {float lift,land;};
    // Seconds of the first and the last step of each paw.
    static constexpr Hop settleHops[4][2]={
        {{.126f,.326f},{.988f,1.155f}},{{.326f,.551f},{1.161f,1.322f}},
        {{.016f,.187f},{.664f,.823f}},{{.245f,.485f},{.823f,1.048f}}
    };
    struct Rest {float x,z,yaw;};
    // Prints between the walk and the seat, on the floor of the desk.
    static constexpr Rest settlePrints[4]={
        {-4.6f,56.3f,-5.67f},{31,57,-6.1f},{-83,-9.9f,-5.27f},{32,-60.1f,-5.97f}
    };
    struct Seating {float turnFrom,turnTo,moveTo,sinkFrom,sinkTo;};
    static constexpr Seating seating={.035f,1.002f,1.144f,.243f,1.194f};
    static Vec rest(int i) {return i<2?Vec{i?26.f:-26.f,12,56}:Posture{}.paw[i];}
    static float settled(float t) {return ease((t-seating.sinkFrom)/(seating.sinkTo-seating.sinkFrom));}
    static Placement settling(float t) {
        // The rump travels to its place on the floor and the body turns over it.
        auto rump=[](float ext) {return Vec{0,0,-33-45*ext};};
        auto from=track(float(count),true);
        const float turned=ease((t-seating.turnFrom)/(seating.turnTo-seating.turnFrom));
        const float yaw=from.heading+(-2*pi-from.heading)*turned;
        const float x=std::clamp(t/seating.moveTo,0.f,1.f);
        Vec at=blend(from.world(rump(1)),rump(0),ease(x))+
               turn({0,0,carry*240*seating.moveTo*x*(1-x)*(1-x)},from.heading);
        return {at-turn(rump(1-settled(t)),yaw),yaw};
    }
    static float settleWhirl(float t) {return settling(t).heading-settling(t-.25f).heading;}
    // The head finds the keyboard first, then the chest, then the hips. Both
    // start during the last steps of the walk, at a negative time.
    static void lead(Posture& p,float t,float k=1,Placement (*body)(float)=settling) {
        auto ahead=[&](float by) {return k*(body(t+by).heading-body(t).heading);};
        const float twist=ahead(.15f);
        p.twist+=twist;
        p.bend+=.45f*twist*p.chest;
        p.balance+=9*twist*p.chest;
        p.tilt-=.16f*twist;
        p.yaw+=ahead(.31f);
    }
    static void settle(Scene& scene,float t) {
        auto& p=scene.pose;
        const float sit=settled(t),up=1-sit;
        scene.root=settling(t);
        // The rump leads the way down. The forelegs hold the chest up.
        const float low=ease((t-seating.sinkFrom+.04f)/(seating.sinkTo-seating.sinkFrom-.04f));
        scene.depart=p.chest=p.head=p.reach=up;
        p.hip=.82f*(1-low);
        p.shoulder=.82f*up;
        lead(p,t);
        for(int i=0;i<4;i++) {
            auto& control=p.articulation[i];
            const auto& hop=settleHops[i];
            const auto& mid=settlePrints[i];
            Print a=footprint(i,count,true),b{{mid.x,i<2?12.f:11.f,mid.z},mid.yaw},c{rest(i),-2*pi};
            control.tuck=1;
            if(t<hop[1].lift) swing(scene,i,(t-hop[0].lift)/(hop[0].land-hop[0].lift),a,b,i<2?10.f:9.f);
            else {
                const float s=(t-hop[1].lift)/(hop[1].land-hop[1].lift);
                control.tuck=1-ease(s);
                swing(scene,i,s,b,c,i<2?10.f:9.f);
            }
        }
        // Carry the weight of the walk into the first steps, then rock back
        // over the haunches and nod as they meet the floor.
        carryWeight(p,t/.62f,stroll*ease((seating.sinkFrom+.1f-t)/.35f),scene.sway());
        const float give=ease((t-seating.sinkTo+.22f)/.20f)*ease((settleTicks/240.f-t)/.28f);
        p.squash+=.045f*give;
        p.nod+=.07f*give-.05f*ease((t-seating.sinkFrom)/.25f)*ease((seating.sinkTo-t)/.3f);
        p.lean-=4*give;
    }
    // The way out of the seat to the right, for the cat that ends its shift.
    // It turns while it gets up and walks off without a stop. The inside paws
    // go first and the walk takes over half a stride later.
    static constexpr int leaveTicks=348,marchTicks=200;
    static constexpr Hop leaveHops[4][2]={
        {{.322f,.566f},{1.106f,1.355f}},{{.099f,.323f},{.566f,.82f}},
        {{.469f,.657f},{1.024f,1.254f}},{{.178f,.428f},{.667f,.913f}}
    };
    static constexpr Rest leavePrints[4]={
        {91.1f,41.2f,-5.24f},{31.6f,6.8f,-5.52f},{-42.9f,-16.3f,-4.88f},{54.1f,-90.1f,-5.88f}
    };
    struct Leaving {float turnFrom,turnTo,riseFrom,riseTo,away,bow;};
    static constexpr Leaving leaving={.013f,1.148f,.129f,.915f,118.3f,5.8f};
    static constexpr float marchStride=89.8f;
    // The straight line behind the keyboard, s strides into the walk.
    static Placement march(float s) {
        auto edge=track(float(count),true);
        return {{leaving.away+marchStride*(s-.5f),0,edge.origin.z},edge.heading};
    }
    static float risen(float t) {return ease((t-leaving.riseFrom)/(leaving.riseTo-leaving.riseFrom));}
    static Placement departing(float t) {
        constexpr float length=leaveTicks/240.f;
        auto rump=[](float ext) {return Vec{0,0,-33-45*ext};};
        auto to=march(.5f);
        const float yaw=-2*pi+(to.heading+2*pi)*ease((t-leaving.turnFrom)/(leaving.turnTo-leaving.turnFrom));
        const float x=std::clamp(t/length,0.f,1.f);
        Vec at=blend(rump(0),to.world(rump(1)),ease(x))-
               turn({0,0,marchStride*leaveTicks/marchTicks*x*x*(1-x)},to.heading);
        at.z+=leaving.bow*4*x*(1-x);
        return {at-turn(rump(risen(t)),yaw),yaw};
    }
    static void leave(Scene& scene,float t) {
        auto& p=scene.pose;
        const float up=risen(t);
        scene.root=departing(t);
        scene.depart=p.chest=p.head=p.reach=up;
        // The hind legs push first. The forelegs already carry the chest.
        p.hip=.82f*ease((t-leaving.riseFrom+.03f)/(leaving.riseTo-leaving.riseFrom-.02f));
        p.shoulder=.82f*up;
        lead(p,t,1,departing);
        for(int i=0;i<4;i++) {
            auto& control=p.articulation[i];
            const auto& hop=leaveHops[i];
            const auto& mid=leavePrints[i];
            // Land where the walk expects each paw at its half stride.
            const auto root=march(Step(i).support(i%2?0:1));
            Print a{rest(i),-2*pi},b{{mid.x,i<2?12.f:11.f,mid.z},mid.yaw},
                  c{root.world(stance(i,count,true)),root.heading};
            const float s=(t-hop[0].lift)/(hop[0].land-hop[0].lift);
            control.tuck=ease(s);
            if(t<hop[1].lift) swing(scene,i,s,a,b,i<2?10.f:9.f);
            else swing(scene,i,(t-hop[1].lift)/(hop[1].land-hop[1].lift),b,c,i<2?foreLift:hindLift);
        }
        // Lean into the push, then pick up the sway of the walk.
        const float push=ease((t+.10f)/.30f)*ease((leaving.riseTo-t)/.45f);
        p.lean+=6*push;p.nod+=.05f*push;
        carryWeight(p,.5f+(t-leaveTicks/240.f)*240/marchTicks,.85f*ease((t-.65f*leaving.riseTo)/.6f));
    }
    // At the desk the walk home runs on into a turn.
    static void sample(Scene& scene,float progress,bool returning=false,bool sitting=false) {
        auto& p=scene.pose;
        float rise=ease(progress);
        scene.depart=rise;
        p.chest=p.head=p.reach=rise;
        // The rump leads either way: first up when it rises, first down when it
        // sits. Level all through, the cat goes up and down like a lift.
        const float on=std::clamp(progress,0.f,1.f),lag=(sitting?-1:1)*on*(1-on);
        p.hip=.82f*ease(on+.40f*lag);
        p.shoulder=.82f*ease(on-.30f*lag);
        float s=std::clamp(progress-1,0.f,float(count));
        scene.root=track(s,returning);
        // The head turns into a bend first and the chest follows it.
        float ahead=lookAhead(s,returning);
        p.yaw+=ahead;p.twist+=.35f*ahead;
        for(int i=0;i<4;i++) {
            Vec stand=stance(i,0);
            auto& control=p.articulation[i];
            control.tuck=1;
            if(progress<1) {
                float step=ease((progress-.36f*(i%2))/.64f);
                control.tuck=step;
                // The toes must fit between the seated cat and the keyboard case.
                p.paw[i]=blend(rest(i),stand,step);
                p.paw[i].y+=(i<2?21:16)*4*step*(1-step);
            } else {
                int cycle=std::min(int(s),count-1);
                const float lift=adapted(i,cycle+1,returning,scene.speed).lift*
                                 scene.variation.lift(cycle+(returning?count:0),i);
                place(scene,i,s-cycle,footprint(i,cycle,returning,scene.speed),
                      footprint(i,cycle+1,returning,scene.speed),(i<2?foreLift:hindLift)*lift);
            }
        }
        if(returning) lead(p,(s-count)*strideTicks(1,true)/240);
        if(progress>=1) carryWeight(p,s,gait(s,count,returning?stroll:0.f),scene.sway());
    }
};
} // namespace paw::npr
