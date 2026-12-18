#pragma once
#include "model.hpp"
#include <array>

namespace paw::npr {
enum class Action { Sit, Lie, Crawl, Stand };
inline float ease(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
inline Vec blend(Vec a,Vec b,float t) {return a+(b-a)*t;}

struct TailJoint {
    float unfold=0,lift=0,sweep=0,curl=0;
};
struct Posture {
    float reach=0,hip=0,chest=0,head=0,shoulder=0,drive=0;
    float lean=0,nod=0,balance=0;
    std::array<TailJoint,6> tail{};
    double distance=0;
    float phase=0,breath=0,blink=0;
    // Fore left/right, hind left/right, in the travelling turntable frame.
    std::array<Vec,4> paw={Vec{-21,12,67},{21,12,67},{-56,11,35},{56,11,35}};
};

class Animator {
    static constexpr double step=1./240;
    // Critical damping preserves velocity when an intent is interrupted.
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
        Vec sample() {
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
            p.y+=lift*std::min(17.f,.34f*span);
            p.x+=lift*std::copysign(std::min(5.f,.08f*span),from.x);
            return p;
        }
    };
    Channel reach,hip,chest,head,shoulder,drive,lean,nod,balance;
    struct TailSpring {Channel unfold,lift,sweep,curl;};
    std::array<TailSpring,6> springs{};
    Action playing=Action::Sit;
    float elapsed=2,startReach=0,startHip=0,startShoulder=0;
    Foot feet[4];
    Posture previous,current;
    double carry=0,clock=0,life=0;
    Action goal=Action::Sit;
    bool automatic=true,walking=false;
    // Hind paw leads the forepaw on the same side by 18% of a stride.
    static constexpr float onset[]={.21f,.71f,.03f,.53f};
    static Vec landing(int i,Action action) {
        float side=i%2?1.f:-1.f;
        if(action==Action::Sit) return Posture{}.paw[i];
        if(action==Action::Crawl){
            // Stagger the first four contacts before moving the pelvis.
            float z=(i<2?86.f:-86.f)+78*(onset[i]-.33f);
            return i<2?Vec{side*30,12,z}:Vec{side*34,11,z};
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
    // Timings describe intent. The damped channels retain their velocity
    // across a reversal, including one part-way through a weight shift.
    void shiftWeight() {
        auto& p=current;
        if(goal!=playing) {
            playing=goal;
            elapsed=0;
            startReach=p.reach;
            startHip=p.hip;
            startShoulder=p.shoulder;
        }
        elapsed=std::min(2.f,elapsed+float(step));
        auto ramp=[&](float start,float duration){return ease((elapsed-start)/duration);};
        auto pulse=[&](float start,float peak,float end) {
            return ramp(start,peak-start)*(1-ramp(peak,end-peak));
        };
        bool sit=goal==Action::Sit,lie=goal==Action::Lie,crawl=goal==Action::Crawl;
        float height=sit||lie?0.f:crawl?.48f:1.f;
        float extension=sit?0.f:1.f;
        float fold=sit?ramp(.09f,.58f):ramp(.10f,.52f);
        p.reach=reach.follow(startReach+(extension-startReach)*fold,19);
        p.chest=chest.follow(p.reach,22);
        p.head=head.follow(p.chest,14);

        // Brace the forelegs while sitting. On the way up the shoulders
        // rise first and the hind legs finish the push.
        float pelvic=sit?ramp(.03f,.55f):lie?ramp(.19f,.52f):ramp(.21f,.45f);
        float upper=sit?ramp(.12f,.52f):lie?ramp(.10f,.49f):ramp(.045f,.4f);
        float hips=startHip+(height-startHip)*pelvic;
        float shoulders=startShoulder+(height-startShoulder)*upper;
        p.hip=hip.follow(std::min(p.reach,hips),21);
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
        bool awake=automatic || goal==Action::Crawl;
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
    void tick() {
        previous=current;
        if(automatic) {
            clock+=step;
            if(clock>=12) clock-=12;
            goal=clock<1.1?Action::Sit:clock<4?Action::Lie:clock<8?Action::Crawl:
                 clock<10?Action::Stand:Action::Sit;
        }
        auto& p=current;
        bool sit=goal==Action::Sit,crawl=goal==Action::Crawl;
        shiftWeight();
        // After a reversal, settle the current swing before starting the
        // next cycle. Resuming mid-phase can skip a contact entirely.
        if(!crawl) walking=false;
        else if(p.drive==0 && p.reach>.9f && p.hip>.39f && planted()) walking=true;
        p.drive=drive.follow(walking?1.f:0.f,16);
        if(p.drive==0) p.phase=0;
        // Let held poses settle completely so the host can sleep.
        life=std::fmod(life+step,12.);
        float t=float(life);
        if(automatic || crawl) {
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
        float delta=p.drive*float(step)/1.12f;
        p.phase+=delta;
        if(p.phase>=1) p.phase-=1;
        float travel=78*delta;
        p.distance+=travel;
        // Lead with opposite corners while changing stance.
        for(int i:{0,1,3,2}){
            auto& f=feet[i];
            auto& pos=p.paw[i];
            pos.z-=travel;
            if(f.duration>0) {
                f.from.z-=travel;f.to.z-=travel;
                pos=f.sample();
                continue;
            }
            Vec goalPaw=landing(i,goal);
            if(walking || p.drive>.08f) {
                // Finish the swing in 34% of a cycle. The foot stays fixed
                // in world space for the remaining 66%.
                float age=p.phase-onset[i];
                if(age<0) age+=1;
                if(walking && age<delta && feet[i^1].duration==0) {
                    goalPaw.z+=78*(1-onset[i]);
                    f.move(pos,goalPaw,.38f);
                }
            } else {
                // Replant one foot per pair at a time, even during reversals.
                float delay=i<2?(sit?.22f:.07f):(sit?.04f:(crawl?.14f:.18f));
                if(feet[i^1].duration>0 || elapsed<delay) continue;
                auto d=pos-goalPaw;
                float duration=i<2?.28f:(crawl?.37f:.40f);
                if(dot(d,d)>.000001f) f.move(pos,goalPaw,duration);
            }
        }
    }
public:
    Action target() const {return goal;}
    bool cycling() const {return automatic;}
    void select(Action a) {automatic=false;goal=a;}
    void cycle() {automatic=true;clock=0;}
    bool active() const {
        if(automatic || goal==Action::Crawl || previous.breath!=0 || previous.blink!=0) return true;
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
        p.phase+=std::remainder(current.phase-p.phase,1.f)*t;
        p.distance+=(current.distance-p.distance)*t;
        for(int i=0;i<4;i++) p.paw[i]=blend(previous.paw[i],current.paw[i],t);
        return p;
    }
};
} // namespace paw::npr
