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

struct Posture {
    float reach=0,hip=0,chest=0,head=0,tail=0,drive=0;
    double distance=0;
    float phase=0,breath=0,blink=0;
    // Fore left/right, hind left/right, in the travelling turntable frame.
    std::array<Vec,4> paw={Vec{-34,18,82},{34,18,82},{-82,17,39},{82,17,39}};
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
            auto p=blend(from,to,ease(t));
            float arch=4*t*(1-t);
            p.y+=arch*arch*std::min(15.f,.34f*std::sqrt(dot(to-from,to-from)));
            return p;
        }
    };
    Channel reach,hip,chest,head,tail,drive;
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
            return i<2?Vec{side*40,18,z}:Vec{side*62,17,z};
        }
        if(i<2) return {side*40,18,action==Action::Lie?130.f:54.f};
        return {side*62,17,action==Action::Lie?-46.f:-95.f};
    }
    bool planted() const {
        for(int i=0;i<4;i++){
            auto d=current.paw[i]-landing(i,goal);
            if(feet[i].duration>0 || dot(d,d)>.000001f) return false;
        }
        return true;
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
        float height=goal==Action::Stand?1.f:crawl?.48f:0.f;
        p.reach=reach.follow(sit?0.f:1.f,8);
        p.hip=hip.follow(height,8);
        p.chest=chest.follow(p.reach,11);
        p.head=head.follow(p.chest,12);
        p.tail=tail.follow(p.reach,6);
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
        // One cycle advances 78 units. The camera tracks the pelvis in Z.
        float delta=p.drive*float(step)/1.12f;
        p.phase+=delta;
        if(p.phase>=1) p.phase-=1;
        float travel=78*delta;
        p.distance+=travel;
        for(int i=0;i<4;i++){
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
                if(feet[i^1].duration>0 || (i>=2 && !sit && p.reach<.16f)) continue;
                auto d=pos-goalPaw;
                if(dot(d,d)>.000001f) f.move(pos,goalPaw,i<2?.245f:.32f);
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
           previous.tail!=ext || previous.drive!=0 || previous.hip!=(goal==Action::Stand?1.f:0.f)) return true;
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
                    &Posture::tail,&Posture::drive,&Posture::breath,&Posture::blink})
            p.*k+=(current.*k-p.*k)*t;
        p.phase+=std::remainder(current.phase-p.phase,1.f)*t;
        p.distance+=(current.distance-p.distance)*t;
        for(int i=0;i<4;i++) p.paw[i]=blend(previous.paw[i],current.paw[i],t);
        return p;
    }
};
} // namespace paw::npr
