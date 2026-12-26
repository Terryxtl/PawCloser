#pragma once
#include "model.hpp"
#include <array>

namespace paw::npr {
enum class Action { Sit, Lie, Crawl, Stand };
enum class Segment { Hold, Transition, Stride, Brake };
inline Vec blend(Vec a,Vec b,float t) {return a+(b-a)*t;}

struct TailJoint {
    float unfold=0,lift=0,sweep=0,curl=0;
    // Carriage, weights that add up to 1 at most. All zero is the bind pose with
    // the end standing up beside the cat. A walking tail only knows down.
    float down=0,up=0,wrap=0;
};
// Radians in the paw frame. Toes run from -X to +X on both feet.
struct ToeControl {float curl=0,splay=0;};
struct PawControl {
    float pitch=0,yaw=0,roll=0;
    float tuck=0; // Blend to the narrow workbench stance during this paw's first swing.
    float presentPad=0; // High five: rotate the lifted sole towards the viewer.
    float hang=0; // Hook the toes over a ledge, with the forearm coming up from below.
    // Grooming turns a lifted paw to these axes instead of presenting the pad.
    // The elbow points away from the line between the shoulder and the wrist.
    float groom=0;
    Vec back{0,1,0},toes{0,0,1},elbow{0,-1,0};
    float anchorYaw=0; // World-space stance correction, independent of wrist flexion.
    float support=0; // Height of the current contact surface.
    float travel=0;  // Clearance needed over neighbouring keys.
    float inward=0;  // Allow one forepaw to reach a central key.
    float outward=0; // Fore only: spread wider while both arms work far apart.
    float slack=0;  // Fore only: drop the shoulder of a seated reach, out of view of the face.
    float tucked=0; // Fore only: the elbow of a sideways reach points back, not out.
    float hock=0; // Hind only: angle between the femur and metatarsus.
    float swivel=0; // Turns the elbow or stifle about the line from the socket to the paw.
    std::array<ToeControl,4> toe{};
};
// Expression of the eyes on top of blink, pupil and gaze. All zero is the
// plain open eye.
struct EyeShape {
    float wide=0;  // + lifts the upper lids, - lowers them flat over the iris
    float smile=0; // the lower lids push up, and shut eyes arch the other way
    float wink=0;  // closes one eye further, + the one at +X
    float cross=0; // both pupils turn towards the nose
    float spark=0; // larger lights
};
struct Posture {
    float reach=0,hip=0,chest=0,head=0,shoulder=0,drive=0;
    float lean=0,nod=0,balance=0,hipShift=0;
    std::array<TailJoint,6> tail{};
    std::array<float,2> ears{};
    float attention=0;
    float pupil=.70f; // See pupil.hpp. 0 is a slit, 1 is wide open.
    float yaw=0,tilt=0,gazeX=0,gazeY=0;
    double distance=0;
    float phase=0,breath=0,blink=0;
    EyeShape eyes;
    std::array<PawControl,4> articulation{};
    // Fore left/right, hind left/right, in the travelling turntable frame.
    std::array<Vec,4> paw={Vec{-21,12,67},{21,12,67},{-56,11,35},{56,11,35}};
    float bodyRoll=0,fluff=0,jaw=0;
    float tongue=0; // Length out of the mouth, 0 to 1.
    float lick=0;   // -1 hangs down onto the fur, +1 flicks up at the end of a stroke.
    // Flexion of the trunk (see spine.hpp). The bind profile sits upright.
    float slouch=0; // Seated only. Lower the back into the hips.
    float twist=0,bend=0,arch=0; // Turn, lean sideways and round the back, radians.
    float squash=0; // Positive values shorten and widen the trunk.
    float gather=0; // Prone only. Draw the chest back towards the hips.
    float coil=0; // Prone only. Close the trunk into a ring on the left side.
    Vec neck{0,0,0}; // Carry of the skull relative to the shoulders.
};

inline float clearance(const Posture& pose,int foot) {
    return std::max(0.f,pose.paw[foot].y-(foot<2?12.f:11.f));
}

class Animator {
    static constexpr int hz=240;
    static constexpr double step=1./hz;
    // Critical damping carries the actual velocity across segment boundaries.
    struct Channel {
        float value=0,speed=0;
        float follow(float target,float rate) {
            float dt=float(step),b=speed+rate*(value-target),k=std::exp(-rate*dt);
            value=target+(value-target+b*dt)*k;
            speed=(speed-rate*b*dt)*k;
            if(std::abs(value-target)<.0001f && std::abs(speed)<.001f) {
                value=target;
                speed=0;
            }
            return value;
        }
    };
    struct Foot {
        Vec from{},to{};
        float elapsed=0,duration=0;
        void move(Vec start,Vec goal,float seconds) {
            from=start;to=goal;elapsed=0;duration=seconds;
        }
        Vec sample(float height=17) {
            elapsed+=float(step);
            if(elapsed>=duration) { duration=0; return to; }
            float t=elapsed/duration;
            // Lift before reaching forward, then brake into contact.
            float progress=.7f*t+.3f*t*t;
            float travel=ease(.6f*progress+.4f*ease(progress));
            auto p=blend(from,to,travel);
            float arch=4*t*(1-t);
            float span=std::sqrt(dot(to-from,to-from));
            float lift=arch*arch*(1.3f-.6f*t);
            p.y+=lift*std::min(height,.34f*span);
            float arc=std::abs(to.x)<=20?1.5f:5.f;
            p.x+=lift*std::copysign(std::min(arc,.08f*span),from.x);
            return p;
        }
    };
    Channel reach,hip,chest,head,shoulder,drive,lean,nod,balance;
    Channel ear[2],eyes;
    static constexpr int cueEnd=96;
    int cueTick=cueEnd;
    // Acknowledgement is independent of dispatch, including during braking.
    // Restart the cue on a new request, preserving each spring's velocity.
    void acknowledge() {
        current.attention=eyes.follow(cueTick<36?1.f:0.f,55);
        current.ears[0]=ear[0].follow(cueTick<40?1.f:0.f,38);
        current.ears[1]=ear[1].follow(cueTick>=7 && cueTick<46?.88f:0.f,34);
        if(cueTick<cueEnd) ++cueTick;
    }
    struct TailSpring {Channel unfold,lift,sweep,curl;};
    std::array<TailSpring,6> springs{};
    float elapsed=2,startReach=0,startHip=0,startShoulder=0;
    Foot feet[4];
    Posture previous,current;
    double carry=0,life=0;
    // Only dispatch() may change the full-body goal. The menu can replace
    // the pending choice any number of times, even between physics ticks.
    Action requested=Action::Sit,goal=Action::Sit;
    Segment segment=Segment::Hold;
    bool finished=false,automatic=true,restarting=false;
    // Breathing, blinks and tail accents keep their original mode until dispatch.
    bool demo=true;
    int clock=0,ticks=0;
    static constexpr int transitionTicks=300,brakeTicks=48;
    // A one-second stride starts with a hind paw and ends with four
    // contacts. Even the last swing (.67 + .32) lands before the wrap.
    static constexpr float onset[]={.17f,.67f,.03f,.53f};
    static Vec landing(int i,Action action) {
        float side=i%2?1.f:-1.f;
        if(action==Action::Sit) return Posture{}.paw[i];
        if(action==Action::Crawl){
            // Stagger the first four contacts before moving the pelvis.
            float z=(i<2?86.f:-86.f)+78*(onset[i]-.33f);
            return i<2?Vec{side*18,12,z}:Vec{side*19,11,z};
        }
        if(i<2) return {side*30,12,action==Action::Lie?133.f:63.f};
        return {side*34,11,action==Action::Lie?-39.f:-85.f};
    }
    bool planted() const {
        for(int i=0;i<4;i++){
            auto d=current.paw[i]-landing(i,goal);
            if(feet[i].duration>0 || dot(d,d)>.000001f) return false;
        }
        return true;
    }
    float targetHeight() const {
        return goal==Action::Stand?1.f:goal==Action::Crawl?.48f:0.f;
    }
    bool arrived() const {
        float height=targetHeight();
        float extension=goal==Action::Sit?0.f:1.f;
        return std::abs(current.hip-height)<.001f && std::abs(current.shoulder-height)<.001f &&
               std::abs(current.head-extension)<.005f && std::abs(current.lean)<.05f &&
               std::abs(current.nod)<.001f && planted();
    }
    bool grounded() const {
        for(const auto& foot:feet) if(foot.duration>0) return false;
        return true;
    }
    void dispatch() {
        // A completed segment is observable for one physics tick. Resolve
        // its successor only now, using the newest request at this boundary.
        if(segment!=Segment::Hold && !finished) return;
        finished=false;
        ticks=0;
        demo=automatic;
        if(segment==Segment::Stride && requested!=Action::Crawl) {
            segment=Segment::Brake;
        } else if(requested!=goal) {
            segment=Segment::Transition;
            goal=requested;
            elapsed=0;
            startReach=current.reach;
            startHip=current.hip;
            startShoulder=current.shoulder;
        } else {
            segment=goal==Action::Crawl?Segment::Stride:Segment::Hold;
        }
    }
    void shiftWeight() {
        auto& p=current;
        elapsed=std::min(2.f,elapsed+float(step));
        auto ramp=[&](float start,float duration){return ease((elapsed-start)/duration);};
        auto pulse=[&](float start,float peak,float end) {
            return ramp(start,peak-start)*(1-ramp(peak,end-peak));
        };
        bool sit=goal==Action::Sit,lie=goal==Action::Lie;
        float height=targetHeight();
        float extension=sit?0.f:1.f;
        float fold=sit?ramp(.09f,.58f):ramp(.10f,.52f);
        // Lower the pelvis onto hind paws which have already stepped under it.
        // A paw left behind would push the stifle into the floor.
        float trailing=0;
        if(sit || lie) for(int i=2;i<4;i++)
            trailing=std::max(trailing,ease((landing(i,goal).z-p.paw[i].z-(sit?72:45))/75));
        float extend=startReach+(extension-startReach)*fold;
        p.reach=reach.follow(std::max(extend,.45f*trailing*startReach),19);
        p.chest=chest.follow(p.reach,22);
        p.head=head.follow(p.chest,14);

        // Brace the forelegs while sitting. On the way up the shoulders
        // rise first and the hind legs finish the push.
        float pelvic=sit?ramp(.03f,.55f):lie?ramp(.19f,.52f):ramp(.21f,.45f);
        float upper=sit?ramp(.12f,.52f):lie?ramp(.10f,.49f):ramp(.045f,.4f);
        float hips=startHip+(height-startHip)*pelvic;
        float shoulders=startShoulder+(height-startShoulder)*upper;
        p.hip=hip.follow(std::min(p.reach,std::max(hips,trailing*std::min(startHip,.46f))),21);
        p.shoulder=shoulder.follow(std::min(p.reach,shoulders),21);

        float prepare=pulse(0,.12f,.29f);
        float push=pulse(.12f,.42f,.74f);
        float settle=pulse(.53f,.75f,1.10f);
        float rock=sit?8*prepare-13*push+3*settle:
                   lie?-7*prepare+15*push-3*settle:
                       -4*prepare+11*push-4*settle;
        float pitch=lie?.17f*prepare-.06f*push+.13f*settle:
                    sit?.12f*prepare-.13f*push+.08f*settle:
                        -.17f*prepare-.055f*push+.075f*settle;
        p.lean=lean.follow(rock,25);
        p.nod=nod.follow(pitch,26);
        // Carry weight over the planted paw, not over the lifting paw.
        float weight=(p.paw[0].y-p.paw[1].y)*.42f+(p.paw[2].y-p.paw[3].y)*.17f;
        p.balance=balance.follow(weight,26);
    }
    void swingTail(float time) {
        auto& p=current;
        bool awake=demo || goal==Action::Crawl;
        float phase=2*pi*p.phase;
        float sway=awake?.19f*std::sin(2*pi*time/3)+.08f*std::sin(2*pi*time/2):0;
        float curl=awake?.15f*std::sin(2*pi*time/2):0;
        // Occasional independent tip flick, with a smaller return stroke.
        auto flickAt=[&](float start) {
            float u=time-start;
            return ease(u/.14f)-1.45f*ease((u-.14f)/.21f)+.45f*ease((u-.35f)/.28f);
        };
        float flick=awake?flickAt(.45f)-.8f*flickAt(2.78f)+.52f*flickAt(3.25f)
                        +.7f*flickAt(6.13f)-flickAt(8.91f)+.75f*flickAt(10.84f):0;
        sway+=.24f*p.drive*std::sin(phase)-.012f*p.balance;
        curl+=.17f*p.drive*std::cos(phase)+.08f*hip.speed-.06f*reach.speed;
        // Each link follows its neighbour with inertia. The tail base
        // stays attached to the pelvis even if a swing is interrupted.
        TailJoint target{p.chest,p.hip,sway,curl};
        for(size_t i=0;i<springs.size();++i){
            auto& s=springs[i];
            auto& joint=p.tail[i];
            joint.unfold=s.unfold.follow(target.unfold,36);
            joint.lift=s.lift.follow(target.lift,38);
            joint.sweep=s.sweep.follow(target.sweep,28);
            joint.curl=s.curl.follow(target.curl+(i>=4?.3f*flick:0),31);
            target=joint;
        }
    }
    void articulate() {
        for(int i=0;i<4;i++) {
            auto& a=current.articulation[i];
            const Foot& f=feet[i];
            float t=f.duration>0?f.elapsed/f.duration:0;
            float lift=ease(clearance(current,i)/10);
            float side=i%2?1.f:-1.f;
            // Peel off, tuck the toes, then open them before landing.
            a.pitch=lift*(.30f-.49f*ease(t));
            a.yaw=side*.13f*lift;
            a.roll=side*.11f*lift;
            if(i>=2) a.hock=.18f*lift;
            for(int j=0;j<4;j++) {
                float lane=(j-1.5f)/1.5f;
                a.toe[j].curl=lift*(.38f-.52f*ease((t-.45f)/.5f))*(1-.2f*lane*lane);
                a.toe[j].splay=lane*(-.09f*lift);
            }
        }
    }
    void tick() {
        previous=current;
        // Restart the demo clock only after returning to a seated hold.
        // Manual selection disables the producer, so old cues cannot win.
        if(automatic && !restarting) {
            clock=(clock+1)%(12*hz);
            requested=clock<11*hz/10?Action::Sit:clock<4*hz?Action::Lie:
                      clock<8*hz?Action::Crawl:clock<10*hz?Action::Stand:Action::Sit;
        }
        acknowledge();
        dispatch();
        if(segment==Segment::Hold) restarting=false;
        else ++ticks;
        auto& p=current;
        bool sit=goal==Action::Sit,crawl=goal==Action::Crawl;
        shiftWeight();
        if(segment==Segment::Stride) p.drive=drive.follow(1,16);
        if(segment==Segment::Brake) {
            // No new swings. All four feet stay fixed in world space while
            // the pelvis coasts to rest. A new crawl also waits for the stop.
            p.drive=1-ease(float(ticks)/brakeTicks);
            if(ticks==brakeTicks) drive={};
        }
        if(p.drive==0) p.phase=0;
        // Let held poses settle completely so the host can sleep.
        life=std::fmod(life+step,12.);
        float t=float(life);
        if(demo || crawl) {
            float breathing=std::sin(t*2*pi/3);
            p.breath+=std::clamp(breathing-p.breath,-.012f,.012f);
            auto close=[&](float start,float hold){
                float u=t-start;
                return ease(u/.095f)*(1-ease((u-.095f-hold)/.155f));
            };
            float blink=close(1.72f,.03f)+close(3.22f,.19f)+close(7.69f,.03f)+close(10.55f,.045f);
            p.blink+=std::clamp(blink-p.blink,-.07f,.07f);
        } else {
            p.breath*=.97f;
            if(std::abs(p.breath)<.001f) p.breath=0;
            p.blink=std::max(0.f,p.blink-float(step)*6);
        }
        swingTail(t);
        // One cycle advances 78 units. The camera tracks the pelvis in Z.
        float delta=p.drive*float(step);
        float oldPhase=p.phase;
        p.phase+=delta;
        bool wrapped=p.phase>=1;
        if(wrapped) p.phase-=1;
        float travel=78*delta;
        p.distance+=travel;
        // Lead with opposite corners while changing stance.
        for(int i:{0,1,3,2}){
            auto& f=feet[i];
            auto& pos=p.paw[i];
            pos.z-=travel;
            if(f.duration>0) {
                f.from.z-=travel;f.to.z-=travel;
                // A folded hind leg has little room to lift below a low pelvis.
                pos=f.sample(i<2?17:5+12*ease((p.hip-.12f)/.34f));
                continue;
            }
            Vec goalPaw=landing(i,goal);
            if(segment==Segment::Stride) {
                // The support paw stays fixed in world space.
                if(oldPhase<onset[i] && p.phase>=onset[i] && feet[i^1].duration==0) {
                    goalPaw.z+=78*(1-onset[i]);
                    f.move(pos,goalPaw,.32f);
                }
            } else if(segment==Segment::Transition) {
                // Replant one foot per pair at a time.
                float delay=i<2?(sit?.22f:.07f):(sit?.04f:(goal==Action::Lie?.20f-.14f*startReach:crawl?.26f:.16f+.08f*startReach));
                if(feet[i^1].duration>0 || elapsed<delay) continue;
                auto d=pos-goalPaw;
                float duration=i<2?.28f:(crawl?.37f:.34f);
                if(dot(d,d)>.000001f) f.move(pos,goalPaw,duration);
            }
        }
        articulate();
        // The last weight-shift cue ends at 1.10 s. Allow at least 150 ms of
        // follow-through and require all four actual destination contacts.
        switch(segment) {
        case Segment::Hold: break;
        case Segment::Transition: finished=ticks>=transitionTicks && arrived(); break;
        case Segment::Stride: finished=wrapped && grounded(); break;
        case Segment::Brake: finished=ticks==brakeTicks && grounded(); break;
        }
    }
public:
    Action target() const {return requested;}
    Action playing() const {return goal;}
    Segment currentSegment() const {return segment;}
    bool completed() const {return finished;}
    bool cycling() const {return automatic;}
    void select(Action a) {
        if(a!=requested || automatic) cueTick=0;
        automatic=restarting=false;
        requested=a;
    }
    void cycle() {
        if(!automatic || requested!=Action::Sit) cueTick=0;
        automatic=restarting=true;
        requested=Action::Sit;
        clock=0;
    }
    bool active() const {
        if(automatic || requested!=goal || segment!=Segment::Hold) return true;
        if(cueTick<cueEnd || previous.attention || previous.ears[0] || previous.ears[1]) return true;
        if(previous.breath!=0 || previous.blink!=0) return true;
        float ext=goal==Action::Sit?0.f:1.f;
        if(previous.reach!=ext || previous.chest!=ext || previous.head!=ext ||
           previous.drive!=0 || previous.hip!=(goal==Action::Stand?1.f:0.f) ||
           previous.shoulder!=previous.hip || previous.lean!=0 || previous.nod!=0 ||
           previous.balance!=0) return true;
        for(auto j:previous.tail)
            if(j.unfold!=ext || j.lift!=previous.hip || j.sweep!=0 || j.curl!=0) return true;
        if(!planted()) return true;
        for(int i=0;i<4;i++){
            auto d=previous.paw[i]-current.paw[i];
            if(dot(d,d)>0) return true;
        }
        return false;
    }
    Posture advance(double dt) {
        carry+=std::clamp(dt,0.,.1);
        while(carry+1.e-12>=step) {tick();carry-=step;}
        float t=float(std::max(0.,carry/step));
        Posture p=previous;
        for(auto k:{&Posture::reach,&Posture::hip,&Posture::chest,&Posture::head,
                    &Posture::shoulder,&Posture::lean,&Posture::nod,&Posture::balance,
                    &Posture::drive,&Posture::breath,&Posture::blink})
            p.*k+=(current.*k-p.*k)*t;
        for(size_t i=0;i<p.tail.size();i++)
            for(auto k:{&TailJoint::unfold,&TailJoint::lift,&TailJoint::sweep,&TailJoint::curl})
                p.tail[i].*k+=(current.tail[i].*k-p.tail[i].*k)*t;
        p.attention+=(current.attention-p.attention)*t;
        p.pupil+=.28f*p.attention;
        for(int i=0;i<2;i++) p.ears[i]+=(current.ears[i]-p.ears[i])*t;
        p.phase+=std::remainder(current.phase-p.phase,1.f)*t;
        p.distance+=(current.distance-p.distance)*t;
        for(int i=0;i<4;i++) {
            p.paw[i]=blend(previous.paw[i],current.paw[i],t);
            auto& a=p.articulation[i];
            const auto& b=current.articulation[i];
            for(auto k:{&PawControl::pitch,&PawControl::yaw,&PawControl::roll,&PawControl::hock})
                a.*k+=(b.*k-a.*k)*t;
            for(int j=0;j<4;j++)
                for(auto k:{&ToeControl::curl,&ToeControl::splay})
                    a.toe[j].*k+=(b.toe[j].*k-a.toe[j].*k)*t;
        }
        return p;
    }
};
} // namespace paw::npr
