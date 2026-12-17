#pragma once
#include "desk.hpp"

namespace paw {
inline double lerp(double a,double b,double t){ return a+(b-a)*t; }
inline double ramp(double x,double a,double b) {
    x=std::clamp((x-a)/(b-a),0.,1.);
    return x*x*(3-2*x);
}
struct Spring {
    double x=0,v=0;
    // Exact critically damped solution for a target held over dt.
    double follow(double target,double rate,double dt) {
        double d=x-target,b=v+rate*d,k=std::exp(-rate*dt);
        v=(v-rate*b*dt)*k;
        return x=target+(d+b*dt)*k;
    }
};
struct Tracker {
    Spring x,y;
    Point follow(Point p,double rate,double dt) {
        return {x.follow(p.x,rate,dt),y.follow(p.y,rate,dt)};
    }
};
struct Stride {
    int swing=-1,last=1;
    double progress=0;
    Point start,end;
    void step(Point (&feet)[2],Point left,Point right,double dt) {
        if(swing<0) {
            double dl=length(feet[0]-left),dr=length(feet[1]-right);
            if(std::max(dl,dr)<.1) return;
            swing=dl<.1?1:dr<.1?0:1-last;
            start=feet[swing];
            end=swing?right:left;
            progress=0;
        }
        // A planted foot never follows a moving target. Replan on the next stride.
        progress=std::min(1.,progress+dt/.145);
        feet[swing]=mix(start,end,ramp(progress,0,1));
        feet[swing].y-=std::min(18.,length(end-start)*.7)*std::pow(std::sin(3.14159265*progress),2);
        if(progress>=1) {last=swing;swing=-1;}
    }
};
inline Pose interpolate(const Pose& a,const Pose& b,double f) {
    Pose r;
    r.gaze=mix(a.gaze,b.gaze,f);
    r.head=mix(a.head,b.head,f);
    r.chest=mix(a.chest,b.chest,f);
    for(auto prop:{&Pose::tilt,&Pose::ear,&Pose::blink,&Pose::curiosity,
                   &Pose::near,&Pose::breath,&Pose::turn,&Pose::whisker})
        r.*prop=lerp(a.*prop,b.*prop,f);
    for(int i=0;i<2;i++) {
        r.hands[i]=mix(a.hands[i],b.hands[i],f);
        r.feet[i]=mix(a.feet[i],b.feet[i],f);
        r.contact[i]=lerp(a.contact[i],b.contact[i],f);
    }
    for(int i=0;i<5;i++) r.tail[i]=lerp(a.tail[i],b.tail[i],f);
    return r;
}
class Motion {
    static constexpr double dt=1./240;
    double carry=0,time=0,phase=0,hold=0;
    Point target{};
    Tracker eyes,head;
    Spring tapping{1,0},attention,lift,lean,walk,whisker,tail[5];
    Stride stride;
    Pose prev,current;
    bool typing=true;
    double beat=0;
    void tick() {
        prev=current;
        time+=dt;
        hold=std::max(0.,hold-dt);
        bool called=hold>0;
        phase=std::clamp(phase+(called?1.:-1.55)*dt,0.,2.6);
        auto& p=current;
        double focus=attention.follow(called?1:0,21,dt);
        double look=lift.follow(ramp(phase,.18,.65),14,dt);
        double run=walk.follow(ramp(phase,1.12,2.48),30,dt);
        double close=ramp(run,.52,1.);
        p.near=run;
        p.breath=std::sin(time*2.65);
        if(typing && !called && phase<.12) beat+=dt;
        Point work={std::sin(beat*4.2)*.46,.8};
        Point gaze=mix(work,target,focus);
        p.gaze=eyes.follow(gaze,39,dt);
        Point h=head.follow(gaze,10,dt);
        p.turn=.31*h.x;
        p.curiosity=look;
        p.ear=focus;
        p.tilt=lean.follow((-.23+.08*h.x)*ramp(phase,.55,.93)*(1-run)+.1*h.x,16,dt);
        p.whisker=whisker.follow(.04*p.breath+.014*lean.v,12,dt);
        double t=std::fmod(time,4.7);
        p.blink=ramp(t,3.47,3.56)*(1-ramp(t,3.56,3.68));
        double arc=std::sin(run*3.14159265);
        double x=200+run*h.x*14+arc*36;
        double bob=arc*4*std::sin(time*21);
        p.chest={x,214+close*52+run*32+bob+1.7*p.breath};
        p.head={x+h.x*8,119+49*run+std::abs(p.tilt)*46+1.6*p.breath+bob+h.y*3};
        double signal=std::sin(time*2.7)*15+walk.v*12;
        for(int i=0;i<5;i++) {
            signal=tail[i].follow(signal,12,dt);
            p.tail[i]=signal*(i+1)*.27;
        }
        Point floor{x,278+run*98};
        stride.step(p.feet,floor-Point{82,0},floor+Point{82,0},dt);
        double intensity=tapping.follow(typing?1:0,28,dt);
        for(int i=0;i<2;i++) {
            double side=i?1.:-1.;
            // Stop accepting taps while lifting, then release the current key.
            double tap=intensity*std::pow(std::max(0.,std::cos(beat*9.5)*side),2);
            double tapWeight=1-ramp(phase,0,.27);
            Point key=keyPosition(1,i?8:2);
            Point rest={200+side*50,234+2*p.breath};
            Point type=mix(rest,key-Point{0,15},tap*tapWeight);
            p.contact[i]=tapWeight*ramp(tap,.78,1.);
            Point tucked={x+side*(49+25*arc),231+run*62+side*14*std::sin(time*21)*arc+bob};
            Point ledge={200+side*82+h.x*12,300+side*p.tilt*12};
            p.hands[i]=mix(mix(type,tucked,look),ledge,ramp(run,.53,.94));
        }
    }
public:
    Motion() {
        current.hands[0]={150,234}; current.hands[1]={247,269};
        prev=current;
    }
    void aim(Point cursor) {
        target={std::clamp(cursor.x,-1.,1.),std::clamp(cursor.y,-1.,1.)};
    }
    void beckon(Point cursor) { aim(cursor); hold=6.; }
    void retreat() { hold=0; }
    void setTyping(bool on) { typing=on; }
    void resume() { retreat();carry=0;prev=current; }
    bool approaching() const {return hold>0;}
    const Pose& state() const { return current; }
    Pose advance(double elapsed) {
        carry+=std::clamp(elapsed,0.,.1);
        while(carry+1e-12>=dt) { tick(); carry-=dt; }
        return interpolate(prev,current,std::clamp(carry/dt,0.,1.));
    }
};
} // namespace paw
