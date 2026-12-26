#pragma once
#include "behavior_pose.hpp"
#include "breeds.hpp"

namespace paw::npr {
// Two cats trade the desk along one line behind the keyboard. The newcomer
// walks in from the left, both touch foreheads, then the resident leaves to
// the right and the newcomer takes the seat. The newcomer
// turns into the seat as after an ordinary trip.
class Handoff : Route {
    // Where the newcomer stops: nose to nose, then out of the turning tail.
    static constexpr float meet=-309,yield=-386,entry=-640;
    static constexpr int enterSteps=4,backSteps=2,exitSteps=8,claimSteps=5;
    // Ticks per stride. Backing away is a short, quicker step.
    static constexpr int enterTicks=212,backTicks=96,claimTicks=186;
    // Ramp over the first and last stride so both ends rest on four paws.
    // The claim keeps a last bit of speed for the turn into the seat, and the
    // exit begins at the speed of getting up.
    static float along(float s,int steps,float from,float to,float left=0,float begun=0) {
        float n=float(steps),speed=(to-from-.5f*(left+begun))/(n-1);
        s=std::clamp(s,0.f,n);
        if(s<1) return from+begun*s+(speed-begun)*s*s*.5f;
        if(s>n-1) return to-left*(n-s)-(speed-left)*(n-s)*(n-s)*.5f;
        return from+.5f*begun+speed*(s-.5f);
    }
    static Placement lane(float s,int steps,float from,float to,float left=0,float begun=0) {
        auto edge=track(float(count),true);
        return {{along(s,steps,from,to,left,begun),0,edge.origin.z},edge.heading};
    }
    static void walk(Scene& scene,float s,int steps,float from,float to,float left=0,float begun=0) {
        auto& p=scene.pose;
        scene.root=lane(s,steps,from,to,left,begun);
        p.chest=p.head=p.reach=scene.depart=1;
        p.hip=p.shoulder=.82f;
        int cycle=std::clamp(int(s),0,steps-1);
        auto print=[&](int i,int landing) {
            float t=(landing==0 && !begun) || landing==steps?float(landing):Step(i).support(landing);
            auto root=lane(t,steps,from,to,left,begun);
            return Print{root.world(stance(i,count,true)),root.heading};
        };
        for(int i=0;i<4;i++) {
            p.articulation[i].tuck=1;
            place(scene,i,s-cycle,print(i,cycle),print(i,cycle+1),i<2?foreLift:hindLift);
        }
        carryWeight(p,s,.85f*gait(s,steps,left?stroll/.85f:0.f,begun?1.f:0.f));
        if(left) lead(p,(s-steps)*claimTicks/240);
    }
public:
    // Physics ticks at 240 Hz.
    enum Mark : int {
        Arrive=enterSteps*enterTicks,
        Touch=Arrive+150,
        Part=Touch+190,
        Turned=Part+leaveTicks,
        Claim=Part+backSteps*backTicks,           // the newcomer steps back while the resident rises
        Advance=Turned-20,        // and waits for the tail to clear
        Reached=Advance+claimSteps*claimTicks,
        Seated=Reached+settleTicks
    };
    static constexpr int length=Seated+30;
    static constexpr double seconds=length/240.;
    static float window(int t,int a,int b,int c,int d) {
        return ease(float(t-a)/(b-a))*ease(float(d-t)/(d-c));
    }
    // Leaves breath, blinks, ears and tail to the caller, which owns the clock.
    static void sample(Scene& scene,int tick,int incoming) {
        Scene other;
        auto& a=scene.pose;
        auto& b=other.pose;
        // The host animates breath, blinks, gaze and the tail for whoever
        // owns the desk. Pass them on while neither cat is being watched.
        const float mine=settled(tick);
        // So are the small shifts of weight. The one who walks off stops
        // leaning on a haunch, and the one who sits down takes that over.
        constexpr float Posture::* sway[]={&Posture::balance,&Posture::hipShift,&Posture::bend,
                                           &Posture::tilt,&Posture::twist,&Posture::shoulder};
        float carried[std::size(sway)];
        for(size_t i=0;i<std::size(sway);i++) {carried[i]=a.*sway[i];a.*sway[i]=0;}
        b.breath=a.breath;
        b.blink=a.blink*mine;
        b.gazeX=a.gazeX*mine;b.gazeY=a.gazeY*mine;
        b.yaw=a.yaw*mine;b.nod=a.nod*mine;
        b.attention=a.attention*mine;
        for(auto k:{&EyeShape::wide,&EyeShape::smile,&EyeShape::wink,&EyeShape::cross,&EyeShape::spark})
            b.eyes.*k=a.eyes.*k*mine;
        b.pupil+=(a.pupil-b.pupil)*mine;
        for(int i=0;i<2;i++) b.ears[i]=a.ears[i]*mine;
        // Resident.
        if(tick<Turned) Route::leave(scene,float(tick-Part)/240);
        else {
            const float from=march(0).origin.x;
            walk(scene,std::min(float(exitSteps),.5f+float(tick-Turned)/marchTicks),exitSteps,
                 from,from+(exitSteps-.5f)*marchStride,0,marchStride);
        }
        // Newcomer.
        if(tick<Arrive) walk(other,float(tick)/enterTicks,enterSteps,entry,meet);
        else if(tick<Part) walk(other,0,enterSteps,meet,meet);
        else if(tick<Claim) walk(other,float(tick-Part)/backTicks,backSteps,meet,yield);
        else if(tick<Advance) walk(other,0,claimSteps,yield,-12,carry*claimTicks);
        else if(tick<Reached) walk(other,float(tick-Advance)/claimTicks,claimSteps,yield,-12,carry*claimTicks);
        else Route::settle(other,float(std::min(tick,int(Seated))-Reached)/240);

        for(size_t i=0;i<std::size(sway);i++) {
            a.*sway[i]+=carried[i]*(1-ease(float(tick-Part)/126));
            b.*sway[i]+=carried[i]*mine;
        }
        // The resident hears steps, looks round, then leans over to meet.
        float notice=window(tick,Arrive-560,Arrive-330,Part-20,Part+110);
        float lean=window(tick,Arrive-40,Touch,Part-90,Part);
        float press=window(tick,Touch-24,Touch+20,Part-100,Part-50);
        // Swing the tail behind, out of the newcomer's way.
        for(auto& link:a.tail) link.sweep-=.95f*window(tick,Arrive-700,Arrive-380,Part+66,Turned);
        a.gazeX-=.9f*notice;
        a.pupil+=(1-a.pupil)*.9f*notice;
        a.yaw-=.85f*notice+.42f*lean;
        a.ears[0]+=.8f*notice-1.5f*press;
        a.ears[1]+=.5f*notice-1.5f*press;
        a.neck=a.neck+Vec{-46,-20,-24}*lean+Vec{-3,0,0}*press;
        a.bend-=.16f*lean;
        a.balance-=7*lean;
        a.nod+=.10f*lean+.05f*press;
        a.blink=std::max(a.blink,.95f*press);
        // A last glance back over the shoulder on the way out.
        float back=window(tick,Turned+20,Turned+120,Turned+230,Turned+330);
        a.yaw-=.55f*back;a.gazeX-=.6f*back;a.blink=std::max(a.blink,.7f*window(tick,Turned+140,Turned+170,Turned+190,Turned+226));

        float greet=window(tick,Arrive-60,Touch,Part-90,Part+20);
        b.neck=b.neck+Vec{0,22,10}*greet;
        b.lean+=9*greet;
        b.nod+=.16f*greet+.05f*press;
        for(auto& ear:b.ears) ear+=.5f*greet-1.5f*press;
        b.blink=std::max(b.blink,.95f*press);
        b.attention+=greet;
        b.pupil+=(1-b.pupil)*.9f*greet;
        // Sit back and watch until the seat is free.
        float wait=window(tick,Claim-30,Claim+50,Advance-30,Advance+90);
        b.nod-=.10f*wait;b.tilt+=.14f*wait;b.gazeX+=.35f*wait;
        for(int i=0;i<6;i++) {
            float sway=std::sin(tick*.0126f-.42f*i);
            a.tail[i].unfold=a.chest;a.tail[i].lift=a.hip;
            b.tail[i]={b.chest,b.hip,a.tail[i].sweep*mine+.12f*sway*b.chest*(1-mine),
                       a.tail[i].curl*mine+.10f*std::sin(tick*.0125f-.4f*i)*(1-mine),
                       a.tail[i].down*mine,a.tail[i].up*mine,a.tail[i].wrap*mine};
        }
        scene.guest={incoming,b,other.root};
        scene.wide=window(tick,60,420,Reached-120,Seated);
        scene.pan=-118*window(tick,60,480,Turned-60,Turned+420);
        scene.close=0;
    }
    // Once the newcomer owns the room, hand over the shared channels.
    static float settled(int tick) {return ease(float(tick-Turned)/(Seated-Turned));}
};
// Played on the seat between a call and standing up.
inline void greetingPose(Scene& scene,const Greeting& greeting,float t) {
    if(!greeting.raisePaw) {behaviorPose(scene,greeting.leaf,t);return;}
    // Lift one paw, hold it as if about to step, then set it down again.
    auto& p=scene.pose;
    float raise=ease(t/.30f)*ease((1-t)/.26f);
    p.paw[1]=p.paw[1]+Vec{-4,46,30}*raise;
    p.articulation[1].pitch=.42f*raise;
    for(auto& toe:p.articulation[1].toe) toe.curl+=.34f*raise;
    p.balance-=8*raise;p.tilt-=.10f*raise;p.nod-=.05f*raise;
    p.ears[0]+=.6f*raise;p.ears[1]+=.6f*raise;p.attention+=.7f*raise;
}
} // namespace paw::npr
