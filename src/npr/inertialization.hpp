#pragma once
#include "motion.hpp"
#include "quiet.hpp"

namespace paw::npr {
// Where one action takes over from another, the authored curves meet in place
// but not in speed. The old motion carries on as an offset that dies away on
// top of the new one. The new action plays from its first tick, unlike in a
// crossfade. Paws are left out: they land on prints and props.
class Inertialization {
    static constexpr int count=17;
    static constexpr float rate=13; // the offset is gone after about 0.4 s
    static constexpr float Posture::* channels[]={
        &Posture::hip,&Posture::shoulder,&Posture::lean,&Posture::nod,&Posture::balance,&Posture::hipShift,
        &Posture::yaw,&Posture::tilt,&Posture::twist,&Posture::bend,&Posture::arch,&Posture::squash};
    using Pose=std::array<float,count>;
    template<class P,class F> static void each(P& p,F f) {
        int i=0;
        for(auto k:channels) f(p.*k,i++);
        for(auto* v:{&p.neck.x,&p.neck.y,&p.neck.z}) f(*v,i++);
        for(auto& ear:p.ears) f(ear,i++);
    }
    Pose last{},speed{}; // of the authored pose
    std::array<Spring,count> offset;
    int source=0,seen=0;
    bool joined=false; // the new speed is known one tick after a join
public:
    // `from` names the action that authors the pose.
    void tick(const Posture& pose,int from,double dt) {
        const bool join=seen>1 && from!=source;
        each(pose,[&](float now,int i) {
            Spring& s=offset[i];
            const float v=seen?(now-last[i])/float(dt):0;
            if(s.x!=0 || s.v!=0) {s.follow(0,rate,dt);quiet(s);} // most are at rest
            // The step across the join itself belongs to neither side.
            if(join) s.x+=last[i]+speed[i]*dt-now;
            else {
                if(joined) {
                    // This tick has already gone by at the new speed.
                    s.v+=speed[i]-v;
                    s.x+=(speed[i]-v)*dt;
                }
                speed[i]=v;
            }
            last[i]=now;
        });
        joined=join;
        source=from;
        seen=std::min(seen+1,2);
    }
    void apply(Posture& p,float k=1) const {
        // Lift of the hips and shoulders ends at the floor. A seated cat only
        // crouches there, and a limit would stop its trunk short on the way up.
        const float floor=ease(p.chest);
        each(p,[&](float& value,int i) {
            float moved=value+k*float(offset[i].x);
            if(i<2) moved+=floor*(std::max(std::min(value,0.f),moved)-moved);
            value=moved;
        });
    }
    void reset() {*this={};}
};
} // namespace paw::npr
