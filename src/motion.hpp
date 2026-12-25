#pragma once
#include "point.hpp"

namespace paw {
inline double lerp(double a,double b,double t){ return a+(b-a)*t; }
inline double ramp(double x,double a,double b) {
    x=std::clamp((x-a)/(b-a),0.,1.);
    return x*x*(3-2*x);
}
// A cap by row and column. See Board for the keyboards.
struct Key {int row,col;};
// The strokes of a cat that types on its own.
struct Phrase {
    static constexpr double period=2.62;
    static constexpr double onset[]={0,.27,.49,.84,1.18,1.39,1.63,1.94};
    static constexpr Key keys[]={{3,8},{2,4},{2,10},{3,3},{1,9},{2,5},{3,9},{1,4}};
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
// A half-cycle starts with the hind paw. The forepaw on that side
// vacates its print before the hind paw lands. Leave a short settle
// before the other side lifts or a pending turn begins.
struct Swing {double lift,land;};
inline constexpr Swing hindStep{0,.62},foreStep{.44,.98};

// Fold the wrist early, then skim forward and settle over a longer arc.
inline double pawLift(double t) {
    double u=ramp(t+.42*t*(1-t),0,1);
    return 4*u*(1-u);
}

// A call and the attention it draws: where the eyes go, how far the interest
// lasts and what the ears do. The route decides on its own when to walk.
class Attention {
    static constexpr double dt=1./240;
    // Seconds to stand up, and what a full visit then takes each way.
    static constexpr double stand=1.42,out=1.78,back=3.22;
    double time=0,hold=0,alert=0,away=0;
    Point target{};
    Spring eyesX,eyesY{.91,0},engaged,lift;
    bool tracking=false;
public:
    void tick() {
        time+=dt;
        hold=std::max(0.,hold-dt);
        const bool called=approaching();
        if(called) {
            if(alert<stand) alert=std::min(stand,alert+dt);
            else away=std::min(1.,away+dt/out);
        } else if(away>0) away=std::max(0.,away-dt/back);
        else alert=std::max(0.,alert-1.55*dt);
        double focus=engaged.follow(called || tracking?1:0,21,dt);
        lift.follow(ramp(alert,.18,.65),14,dt);
        // Without a call the eyes rest on the desk.
        Point to=mix({0,.91},target,focus);
        eyesX.follow(to.x,39,dt);
        eyesY.follow(to.y,39,dt);
    }
    void aim(Point cursor) {
        target={std::clamp(cursor.x,-1.,1.),std::clamp(cursor.y,-1.,1.)};
    }
    void track(bool active) {tracking=active;}
    void beckon(Point cursor,double duration) {aim(cursor);hold=duration;}
    void stay(double duration) {hold=std::max(hold,duration);}
    void within(double duration) {hold=std::min(hold,duration);}
    void retreat() {hold=0;}
    bool approaching() const {return hold>0;}
    double focus() const {return engaged.x;}
    double curiosity() const {return lift.x;}
    Point gaze() const {return {eyesX.x,eyesY.x};}
    double ear() const {
        double perk=ramp(alert,.02,.14)*(1-ramp(alert,.14,.41));
        return focus()*(.66+.43*perk)+.052*std::sin(time*2.65);
    }
};
} // namespace paw
