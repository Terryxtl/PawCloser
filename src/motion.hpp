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
// A paw stays at its last footprint between swings. The same continuous
// route clock can reverse even while a paw is airborne.
struct Footprint {
    Point at;
    double load;
    void step(double t,double start,double end,Point target,double height) {
        if(t<=start) return;
        double u=ramp(t,start,end);
        double air=4*u*(1-u);
        at=mix(at,target,u);
        at.y-=height*air;
        load=lerp(load,1,u)*(1-air);
    }
};
inline Pose interpolate(const Pose& a,const Pose& b,double f) {
    Pose r;
    r.gaze=mix(a.gaze,b.gaze,f);
    r.head=mix(a.head,b.head,f);
    r.spine=mix(a.spine,b.spine,f);
    r.chest=mix(a.chest,b.chest,f);
    for(auto prop:{&Pose::tilt,&Pose::ear,&Pose::blink,&Pose::curiosity,
                   &Pose::near,&Pose::walking,&Pose::probe,&Pose::breath,&Pose::turn,&Pose::whisker})
        r.*prop=lerp(a.*prop,b.*prop,f);
    for(int i=0;i<2;i++) {
        r.hands[i]=mix(a.hands[i],b.hands[i],f);
        r.feet[i]=mix(a.feet[i],b.feet[i],f);
        r.foreLoad[i]=lerp(a.foreLoad[i],b.foreLoad[i],f);
        r.hindLoad[i]=lerp(a.hindLoad[i],b.hindLoad[i],f);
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
    void footfalls(double t,const Stroke (&taps)[2],double look) {
        // Pivot out from the desk, then alternate hind and fore contacts.
        // The far hind paw passes behind the belly during the turn.
        Footprint left{{118,278},.52},right{{282,278},.52};
        right.step(t,1.03,1.33,{147,244},12);
        left.step(t,1.34,1.53,{89,266},13);
        right.step(t,1.56,1.76,{164,263},13);
        left.step(t,1.79,2.01,{111,288},14);
        right.step(t,2.03,2.27,{235,344},10);
        left.step(t,2.28,2.52,{143,349},10);
        current.feet[0]=left.at;
        current.feet[1]=right.at;
        current.hindLoad[0]=left.load;
        current.hindLoad[1]=right.load;

        Footprint front[2]={{{163,249},0},{{237,233},0}};
        front[1].step(t,.86,1.06,{249,252},7);
        front[0].step(t,1.08,1.30,{188,269},9);
        front[0].step(t,1.43,1.66,{222,291},18);
        front[1].step(t,1.69,1.90,{288,279},18);
        front[0].step(t,1.92,2.10,{209,307},13);
        // Only reach over the rim after the last ground step.
        front[0].step(t,2.10,2.38,{118,ledgeY(current)-16.2},27);
        front[1].step(t,2.39,2.55,{282,ledgeY(current)-13.8},16);
        double leaveKeys=std::max(look,ramp(t,.68,.86));
        for(int i=0;i<2;i++) {
            current.contact[i]=taps[i].load;
            current.foreLoad[i]=front[i].load;
            current.hands[i]=mix(taps[i].hand,front[i].at,leaveKeys);
        }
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
        double route=walk.follow(phase,40,dt);
        double run=ramp(route,1.08,2.47);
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
        double low=ramp(route,.94,1.38)*(1-ramp(route,2.01,2.46));
        p.walking=low;
        p.turn=(.135+.11*look)*h.x+.19*low;
        p.curiosity=look;
        double perk=ramp(phase,.02,.14)*(1-ramp(phase,.14,.41));
        p.ear=focus*(.66+.43*perk)+.052*p.breath;
        double cock=ramp(phase,.55,.94)*(1-ramp(phase,1.03,1.40));
        p.tilt=lean.follow((-.35+.065*h.x)*cock+.115*h.x*focus+
                           .042*weight+.018*p.breath-.025*close,17,dt);
        p.whisker=whisker.follow(.035*p.breath+.025*lean.v+.048*weight,12,dt);
        double t=std::fmod(time,8.83);
        auto blink=[](double u) {return ramp(u,0,.071)*(1-ramp(u,.087,.204));};
        p.blink=blink(t-3.41)+blink(t-7.86)+.71*blink(t-8.17);
        footfalls(route,taps,look);
        double x=200+run*h.x*10;
        // The back becomes visible in three-quarter view. The head leads
        // the turn, the pelvis follows and the spine stays nearly level.
        double travel=ramp(route,1.26,1.98);
        double straighten=ramp(route,1.84,2.27);
        double sway=p.foreLoad[0]-p.foreLoad[1];
        double bob=3*(p.foreLoad[0]+p.foreLoad[1]-1.5);
        Point shoulder{209+34*travel-27*straighten+3*sway,177+32*travel+bob};
        Point pelvis{129+15*travel+26*straighten,158+26*travel+2*(p.hindLoad[0]+p.hindLoad[1]-1.5)};
        p.spine=(pelvis-shoulder)*low;
        atEdge=called && route>2.46 ? atEdge+dt : 0;
        double sniff=ramp(atEdge,.08,.55)*(1-ramp(atEdge,.72,1.38));
        double inspect=ramp(atEdge,1.4,2.2)*(.36+.31*h.y);
        p.probe=close*probe.follow(sniff+inspect,15,dt);
        Point upright{x+3.4*weight,214+run*35+12*p.probe+2*dip};
        p.chest=mix(upright,shoulder,low);
        p.chest.y+=1.3*p.breath;
        Point raised{x+2*weight,111+32*run+22*p.probe+std::abs(p.tilt)*(57+35*run)+2.6*dip};
        Point forward{shoulder.x+31-15*straighten,shoulder.y-42+6*straighten};
        p.head=mix(raised,forward,low)+Point{h.x*6,1.25*p.breath+h.y*2.6};
        double signal=std::sin(time*2.42)*10+std::sin(time*4.13)*3+walk.v*7+weight*3;
        for(int i=0;i<5;i++) {
            signal=tail[i].follow(signal,12,dt);
            p.tail[i]=signal*(i+1)*.25;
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
