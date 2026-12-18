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
    void step(double t,double start,double end,Point target,double height,double pressure=1) {
        if(t<=start) return;
        double u=ramp(t,start,end);
        double air=4*u*(1-u);
        at=mix(at,target,u);
        at.y-=height*air;
        load=lerp(load,pressure,u)*(1-air);
    }
};
inline Pose interpolate(const Pose& a,const Pose& b,double f) {
    Pose r;
    r.gaze=mix(a.gaze,b.gaze,f);
    r.head=mix(a.head,b.head,f);
    r.spine=mix(a.spine,b.spine,f);
    r.chest=mix(a.chest,b.chest,f);
    for(auto prop:{&Pose::tilt,&Pose::ear,&Pose::blink,&Pose::curiosity,
                   &Pose::near,&Pose::away,&Pose::walking,&Pose::probe,&Pose::breath,&Pose::turn,&Pose::whisker})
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
    double atEdge=0,pivot=0;
    Spring tapping{1,0},attention,lift,lean,whisker,tail[5];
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
    // Keep distance fixed during a pivot, even on a second summons.
    // Beyond the walking interval the same front view handles sitting
    // and releasing the ledge. Turn only after putting the paws down.
    void travel(bool called) {
        // Both sets of tracks have all four feet down at these phases.
        constexpr double stops[]={1.42,1.65,1.89,2.15};
        constexpr double desk=stops[0],rim=stops[3],turnTime=.68;
        if(called && pivot==0) phase=std::min(2.6,phase+dt);
        else if(!called && phase>rim) phase=std::max(rim,phase-1.55*dt);
        else if(!called && phase<=desk && pivot==0) phase=std::max(0.,phase-1.55*dt);
        else if(!called && pivot==1 && phase>desk) phase=std::max(desk,phase-dt);
        else {
            // Finish an airborne step before turning at the next footprint.
            if(pivot==0 || pivot==1) for(int i=1;i<4;i++) {
                if(phase>stops[i-1] && phase<stops[i]) {
                    phase=called ? std::max(stops[i-1],phase-dt) : std::min(stops[i],phase+dt);
                    return;
                }
            }
            pivot=std::clamp(pivot+(called || phase<=desk ? -dt : dt)/turnTime,0.,1.);
        }
    }
    void footfalls(double t,const Stroke (&taps)[2],double look) {
        Footprint rear[2]={{{118,278},.52},{{282,278},.52}};
        Footprint front[2]={{{163,249},0},{{237,233},0}};
        rear[1].step(t,1.00,1.18,{265,229},10);
        rear[0].step(t,1.19,1.36,{135,229},10);
        front[1].step(t,.90,1.09,{233,262},7);
        front[0].step(t,1.10,1.32,{167,262},9);
        rear[0].step(t,1.39,1.55,{130,251},15);
        front[0].step(t,1.43,1.59,{161,287},19);
        rear[1].step(t,1.61,1.78,{270,268},16);
        front[1].step(t,1.67,1.83,{239,305},20);
        rear[0].step(t,1.85,2.02,{130,272},14);
        front[0].step(t,1.91,2.09,{161,307},15);
        rear[1].step(t,2.11,2.29,{259,344},10);
        rear[0].step(t,2.31,2.52,{141,344},10);
        front[0].step(t,2.10,2.38,{118,ledgeY(current)-16.2},27);
        front[1].step(t,2.39,2.55,{282,ledgeY(current)-13.8},16);

        if(pivot>0) {
            // Rear view has its own tracks. The nearer hind paws lead
            // the silhouette and the forepaws land further up the desk.
            Footprint hind[2]={{{147,310},1},{{253,310},1}};
            Footprint fore[2]={{{173,264},1},{{227,264},1}};
            double home=2.10-t;
            hind[1].step(home,.01,.18,{250,285},15);
            fore[1].step(home,.08,.25,{226,241},14);
            hind[0].step(home,.27,.44,{150,265},15);
            fore[0].step(home,.32,.49,{174,217},16);
            hind[1].step(home,.51,.67,{250,265},15);
            fore[1].step(home,.56,.72,{226,217},13);
            // Step around the planted diagonal, then exchange support.
            // Each indexed pair stays in screen order throughout the turn.
            double y=245+43*ramp(t,1.37,2.10);
            front[1].step(pivot,0,.23,{273,y-16},12);
            rear[0].step(pivot,0,.23,{122,y+6},11);
            front[0].step(pivot,.25,.49,{215,y+8},14);
            rear[1].step(pivot,.25,.49,{176,y-16},12);
            front[0].step(pivot,.51,.74,fore[0].at,14,fore[0].load);
            rear[1].step(pivot,.51,.74,hind[1].at,12,hind[1].load);
            front[1].step(pivot,.76,1,fore[1].at,13,fore[1].load);
            rear[0].step(pivot,.76,1,hind[0].at,11,hind[0].load);
        }
        double leaveKeys=std::max(look,ramp(t,.68,.86));
        for(int i=0;i<2;i++) {
            current.feet[i]=rear[i].at;
            current.hindLoad[i]=rear[i].load;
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
        travel(called);
        auto& p=current;
        double focus=attention.follow(called?1:0,21,dt);
        double look=lift.follow(ramp(phase,.18,.65),14,dt);
        double route=phase-.05; // brief delay after the ears react
        double run=ramp(route,1.08,2.47);
        double close=ramp(run,.52,1.);
        p.near=run;
        p.breath=std::sin(time*2.65);
        // A key already in flight gets to release. No queued strikes on return.
        if(typing && phase<.26) beat=std::fmod(beat+dt,Phrase::period);
        double intensity=tapping.follow(typing && !called && phase<.26?1:0,26,dt);
        Stroke taps[]={stroke(0,intensity),stroke(1,intensity)};
        double weight=shift.follow(taps[1].load-taps[0].load,19,dt);
        double dip=nod.follow(taps[0].load+taps[1].load,22,dt);
        Point work={-.27*std::cos(beat*10.6)*intensity,.91};
        Point gaze=mix(work,target,focus);
        p.gaze=eyes.follow(gaze,39,dt);
        Point h=head.follow(gaze,10,dt);
        double low=ramp(route,.94,1.36)*(1-ramp(route,2.10,2.46));
        p.walking=low;
        p.away=ramp(pivot,0,1);
        double side=p.profile();
        p.turn=(.135+.11*look)*h.x*(1-p.away)*(1-side)+side;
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
        double progress=ramp(route,1.35,2.10);
        double sway=p.foreLoad[0]-p.foreLoad[1];
        double bob=3*(p.foreLoad[0]+p.foreLoad[1]-1.5);
        Point shoulder{200+35*side+3*sway,177+39*progress+bob-30*p.away};
        double hips=2*(p.hindLoad[0]+p.hindLoad[1]-1.5);
        p.spine=Point{-78*side-5*sway,-29+59*p.away+hips}*low;
        atEdge=called && route>2.46 ? atEdge+dt : 0;
        double sniff=ramp(atEdge,.08,.55)*(1-ramp(atEdge,.72,1.38));
        double inspect=ramp(atEdge,1.4,2.2)*(.36+.31*h.y);
        p.probe=close*probe.follow(sniff+inspect,15,dt);
        Point upright{x+3.4*weight,214+run*35+12*p.probe+2*dip};
        p.chest=mix(upright,shoulder,low);
        p.chest.y+=1.3*p.breath;
        Point raised{x+2*weight,111+32*run+22*p.probe+std::abs(p.tilt)*(57+35*run)+2.6*dip};
        Point forward{shoulder.x+29*side,shoulder.y-45+7*side};
        p.head=mix(raised,forward,low)+Point{h.x*6*(1-p.away),1.25*p.breath+h.y*2.6};
        double signal=std::sin(time*2.42)*10+std::sin(time*4.13)*3+(run-prev.near)*7/dt+weight*3;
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
