#pragma once
#include "desk.hpp"

namespace paw {
inline double lerp(double a,double b,double t){ return a+(b-a)*t; }
inline double ramp(double x,double a,double b) {
    x=std::clamp((x-a)/(b-a),0.,1.);
    return x*x*(3-2*x);
}
// Shared demonstration input. Both renderers choose contacts from this phrase.
struct Phrase {
    static constexpr double period=2.62;
    static constexpr double onset[]={0,.27,.49,.84,1.18,1.39,1.63,1.94};
    static constexpr Key keys[]={{3,7},{2,3},{2,9},{3,2},{1,8},{2,4},{3,8},{1,3}};
};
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
                   &Pose::near,&Pose::probe,&Pose::breath,&Pose::turn,&Pose::whisker})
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
    Tracker eyes{{-.27,0},{.91,0}},head{{-.27,0},{.91,0}};
    Spring shift,nod,probe;
    double atEdge=0;
    Spring tapping{1,0},attention,lift,lean,walk,whisker,tail[5];
    Stride stride;
    Pose prev,current;
    bool typing=true;
    double beat=0;
    struct Stroke {
        Point hand;
        double load;
    };
    // A few short phrases with a longer break. The wrist travels in an arc
    // to a projected key, rests on it, then releases along a different path.
    Stroke stroke(int i,double strength) const {
        double side=i?1.:-1.;
        Point rest={200+side*(37+1.6*std::sin(time*2.65+i)),230+2*std::cos(time*2.65+i)};
        for(int j=i;j<8;j+=2) {
            double t=std::remainder(beat-Phrase::onset[j],Phrase::period);
            if(t<-.17 || t>.21) continue;
            double swing=ramp(t,-.17,-.012)*(1-ramp(t,.08,.21));
            double push=ramp(t,-.016,.025)*(1-ramp(t,.057,.099));
            double land=ramp(t,-.116,0)*(1-ramp(t,.069,.201));
            Point dest=Phrase::keys[j].top();
            double x=lerp(rest.x,dest.x,swing);
            double y=lerp(rest.y,dest.y-17,land)+push*4.3;
            double recoil=ramp(t,-.17,-.112)*(1-ramp(t,-.112,-.04))+
                        ramp(t,.09,.174)*(1-ramp(t,.174,.21));
            return {mix(rest,{x+side*1.8*recoil,y-4*recoil},strength),push*strength};
        }
        return {rest,0};
    }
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
        // A key already in flight gets to release. No queued strikes on return.
        if(typing && phase<.26) beat=std::fmod(beat+dt,Phrase::period);
        double intensity=tapping.follow(typing && !called?1:0,26,dt);
        Stroke taps[]={stroke(0,intensity),stroke(1,intensity)};
        double weight=shift.follow(taps[1].load-taps[0].load,19,dt);
        double dip=nod.follow(taps[0].load+taps[1].load,22,dt);
        Point work={-.27*std::cos(beat*10.6)*intensity,.91};
        Point gaze=mix(work,target,focus);
        p.gaze=eyes.follow(gaze,39,dt);
        Point h=head.follow(gaze,10,dt);
        p.turn=(.135+.11*look)*h.x;
        p.curiosity=look;
        double perk=ramp(phase,.02,.14)*(1-ramp(phase,.14,.41));
        p.ear=focus*(.66+.43*perk)+.052*p.breath;
        double cock=ramp(phase,.55,.94)*(1-ramp(phase,1.15,1.63));
        p.tilt=lean.follow((-.35+.065*h.x)*cock+.115*h.x*focus+
                           .042*weight+.018*p.breath-.025*close,17,dt);
        p.whisker=whisker.follow(.035*p.breath+.025*lean.v+.048*weight,12,dt);
        double t=std::fmod(time,8.83);
        auto blink=[](double u) {return ramp(u,0,.071)*(1-ramp(u,.087,.204));};
        p.blink=blink(t-3.41)+blink(t-7.86)+.71*blink(t-8.17);
        double arc=std::sin(run*3.14159265);
        double x=200+run*h.x*10+arc*26;
        // Tie the shoulder swing to travel, including mid-step reversals.
        double strideAngle=run*6*3.14159265;
        double sway=arc*std::sin(strideAngle);
        double bob=arc*2.3*std::cos(2*strideAngle);
        // Push up from the brief crouch. After both paws land, bring the
        // nose forward independently of the planted paws and the desk.
        double gather=ramp(phase,.94,1.18)*(1-ramp(phase,1.18,1.49));
        double rise=ramp(phase,1.18,1.56)*(1-ramp(run,.46,.88));
        atEdge=called && run>.94 ? atEdge+dt : 0;
        double sniff=ramp(atEdge,.08,.55)*(1-ramp(atEdge,.72,1.38));
        double inspect=ramp(atEdge,1.4,2.2)*(.36+.31*h.y);
        p.probe=close*probe.follow(sniff+inspect,15,dt);
        double settle=ramp(run,.75,.93)*(1-ramp(run,.93,1.));
        p.chest={x+3.4*weight+3*sway,214+run*35-13*rise+12*p.probe+
                 bob+1.3*p.breath+2*dip+5*gather+6*settle};
        p.head={x+h.x*6+2*weight+1.6*sway,
                111+32*run+22*p.probe+std::abs(p.tilt)*(57+35*run)+1.25*p.breath+
                .57*bob+h.y*2.6+2.6*dip+4*gather+5*settle};
        double signal=std::sin(time*2.42)*10+std::sin(time*4.13)*3+walk.v*7+weight*3;
        for(int i=0;i<5;i++) {
            signal=tail[i].follow(signal,12,dt);
            p.tail[i]=signal*(i+1)*.25;
        }
        // Aim where the hips will be at touchdown. On retreat this pulls
        // the trailing foot clear of the desk before the camera pulls back.
        double landing=std::clamp(run+.18*walk.v,0.,1.);
        double curve=std::sin(landing*3.14159265);
        Point floor{200+26*curve,278+landing*98};
        Point stance{82+8*curve,0};
        stride.step(p.feet,floor-stance,floor+stance,dt);
        double extend=ramp(phase,1.19,1.61);
        // Keep the forepaws inside the wider hind stance through the turn.
        double pawCenter=200+20*arc;
        for(int i=0;i<2;i++) {
            double side=i?1.:-1.;
            p.contact[i]=taps[i].load;
            // Alternate long reaches, then hook one paw over the edge
            // before transferring weight to the other.
            double shoulder=side*sway;
            Point stridePaw={pawCenter+side*(37+6*extend+2*arc)+4*shoulder,
                             241+run*46+16*extend+side*(-8+8*run)+18*shoulder+bob};
            Point ledge={200+side*82,ledgeY(p)-15+side*1.2};
            double support=ramp(run,.57+.09*side,.90+.08*side);
            Point step=mix(stridePaw,ledge,support);
            step.y-=std::sin(support*3.14159265)*23;
            p.hands[i]=mix(taps[i].hand,step,look);
        }
    }
public:
    Motion() {
        // Start with the left paw resting on the first key.
        tick();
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
