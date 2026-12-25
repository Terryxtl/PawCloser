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
// A half-cycle starts with the hind paw. The forepaw on that side
// vacates its print before the hind paw lands. Leave a short settle
// before the other side lifts or a pending turn begins.
struct Swing {double lift,land;};
inline constexpr Swing hindStep{0,.62},foreStep{.44,.98};

// Fold the wrist early, then skim forward and settle over a longer arc.
// Horizontal travel stays on the contact clock in both workbenches.
inline double pawLift(double t) {
    double u=ramp(t+.42*t*(1-t),0,1);
    return 4*u*(1-u);
}

// A paw stays at its last footprint between swings. The same continuous
// route clock drives travel and the support transfer before a pivot.
struct Footprint {
    Point at;
    double load;
    void walk(double beat,Swing swing,Point target,double height) {
        if(beat<=swing.lift) return;
        double t=std::min(1.,(beat-swing.lift)/(swing.land-swing.lift));
        double air=pawLift(t);
        at=mix(at,target,ramp(t,0,1));
        at.y-=height*air;
        load=1-air;
    }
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
    Spring shift,nod,probe,shiftShoulders,shiftHips;
    double atEdge=0,pivot=0;
    Spring tapping{1,0},attention,lift,lean,whisker,tail[5];
    Pose prev,current;
    bool typing=true,tracking=false;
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
    // One half-cycle per side. Stretch only the ground walk, leaving the
    // attention, key release and ledge clocks at their authored rates.
    static constexpr double desk=1.42,halfStep=.24,rim=desk+3*halfStep;
    static constexpr double walkRate=halfStep/.44;
    // Keep distance fixed during a pivot, even on a second summons.
    // Beyond the walking interval the same front view handles sitting
    // and releasing the ledge. Turn only after putting the paws down.
    void travel(bool called) {
        // Both sets of tracks have all four feet down at these phases.
        constexpr double stops[]={desk,desk+halfStep,desk+2*halfStep,rim};
        constexpr double turnTime=.80;
        double step=(phase>=desk && phase<rim) ? walkRate*dt : dt;
        if(called && pivot==0) phase=std::min(2.6,phase+step);
        else if(!called && phase>rim) phase=std::max(rim,phase-1.55*dt);
        else if(!called && phase<=desk && pivot==0) phase=std::max(0.,phase-1.55*dt);
        else if(!called && pivot==1 && phase>desk) phase=std::max(desk,phase-walkRate*dt);
        else {
            // Finish an airborne step before turning at the next footprint.
            if(pivot==0 || pivot==1) for(int i=1;i<4;i++) {
                if(phase>stops[i-1] && phase<stops[i]) {
                    phase=called ? std::max(stops[i-1],phase-step) : std::min(stops[i],phase+step);
                    return;
                }
            }
            pivot=std::clamp(pivot+(called || phase<=desk ? -dt : dt)/turnTime,0.,1.);
        }
    }
    void footfalls(double t,double stride,const Stroke (&taps)[2],double look) {
        Footprint rear[2]={{{118,278},.52},{{282,278},.52}};
        Footprint front[2]={{{163,249},0},{{237,233},0}};
        rear[1].step(t,1.00,1.18,{224,226},10);
        rear[0].step(t,1.19,1.36,{176,226},10);
        front[1].step(t,.90,1.09,{218,271},7);
        front[0].step(t,1.10,1.32,{182,267},9);
        // Hind paw leads. Both pairs follow the same narrow lanes
        // under the trunk. All four pads settle at integer beats.
        rear[0].walk(stride,hindStep,{178,252},10);
        front[0].walk(stride,foreStep,{183,288},13);
        rear[1].walk(stride-1,hindStep,{223,260},11);
        front[1].walk(stride-1,foreStep,{218,308},14);
        rear[0].walk(stride-2,hindStep,{177,270},9);
        front[0].walk(stride-2,foreStep,{181,310},11);
        rear[1].step(t,2.11,2.29,{259,344},10);
        rear[0].step(t,2.31,2.52,{141,344},10);
        front[0].step(t,2.10,2.38,{118,ledgeY(current)-16.2},27);
        front[1].step(t,2.39,2.55,{282,ledgeY(current)-13.8},16);

        if(pivot>0) {
            // Rear view has its own tracks. The nearer hind paws lead
            // the silhouette and the forepaws land further up the desk.
            Footprint hind[2]={{{180,314},1},{{220,314},1}};
            Footprint fore[2]={{{179,263},1},{{221,263},1}};
            double home=3-stride;
            hind[1].walk(home,hindStep,{218,285},10);
            fore[1].walk(home,foreStep,{220,241},10);
            hind[0].walk(home-1,hindStep,{182,264},10);
            fore[0].walk(home-1,foreStep,{181,212},11);
            hind[1].walk(home-2,hindStep,{218,264},9);
            fore[1].walk(home-2,foreStep,{219,212},9);
            // Step around the planted diagonal, then exchange support.
            // Each indexed pair stays in screen order throughout the turn.
            double y=245+43*ramp(t,1.37,2.10);
            front[1].step(pivot,0,.23,{263,y-16},12);
            rear[0].step(pivot,0,.23,{131,y+6},11);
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
        double focus=attention.follow(called || tracking?1:0,21,dt);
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
        double stride=std::clamp((phase-desk)/halfStep,0.,3.);
        footfalls(route,stride,taps,look);
        double x=200+run*h.x*10;
        double progress=ramp(route,1.35,2.10);
        // Let the hips shift first, followed by the shoulders. Keep
        // the head steady as the weight rolls onto the next support.
        double wave=std::sin(3.141592653589793*stride)*(1-2*p.away);
        bool stepping=stride>0 && stride<3 && (pivot==0 || pivot==1);
        double fore=stepping?p.foreLoad[1]-p.foreLoad[0]:0;
        double hind=stepping?p.hindLoad[1]-p.hindLoad[0]:0;
        double sway=shiftShoulders.follow(3.7*wave+2*fore,18,dt);
        double hips=shiftHips.follow(2.4*wave+1.8*hind,30,dt);
        double settle=wave*wave;
        double lift=2.8*std::abs(fore);
        Point shoulder{200+35*side+sway,178+39*progress-lift-30*p.away};
        p.spine=Point{-78*side+hips-sway,-29+59*p.away+lift-2.4*std::abs(hind)}*low;
        p.tilt+=.008*sway*low;
        atEdge=called && route>2.46 ? atEdge+dt : 0;
        double sniff=ramp(atEdge,.08,.55)*(1-ramp(atEdge,.72,1.38));
        double inspect=ramp(atEdge,1.4,2.2)*(.36+.31*h.y);
        p.probe=close*probe.follow(sniff+inspect,15,dt);
        Point upright{x+3.4*weight,214+run*35+12*p.probe+2*dip};
        p.chest=mix(upright,shoulder,low);
        p.chest.y+=1.3*p.breath;
        Point raised{x+2*weight,111+32*run+22*p.probe+std::abs(p.tilt)*(57+35*run)+2.6*dip};
        Point forward{shoulder.x+29*side-.65*sway,shoulder.y-45+7*side+.75*lift+.85*settle};
        p.head=mix(raised,forward,low)+Point{h.x*6*(1-p.away),1.25*p.breath+h.y*2.6};
        double signal=std::sin(time*2.42)*10+std::sin(time*4.13)*3+(run-prev.near)*7/dt+weight*3-1.6*hips;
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
    void track(bool active) {tracking=active;}
    void beckon(Point cursor,double duration=6.) { aim(cursor); hold=duration; }
    void retreat() { hold=0; }
    void setTyping(bool on) { typing=on; }
    void resume() { retreat();carry=0;prev=current; }
    bool approaching() const {return hold>0;}
    double focus() const {return attention.x;}
    const Pose& state() const { return current; }
    Pose advance(double elapsed) {
        carry+=std::clamp(elapsed,0.,.1);
        while(carry+1e-12>=dt) { tick(); carry-=dt; }
        return interpolate(prev,current,std::clamp(carry/dt,0.,1.));
    }
};
} // namespace paw
