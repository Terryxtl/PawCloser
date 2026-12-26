#pragma once
#include "settle.hpp"
#include "support_solver.hpp"

namespace paw::npr {
// Watches the scenes a cat plays and counts what no real one does. Jumps and
// the taskbar have contacts of their own and only have to stay finite.
// A planted paw is compared with where it came down, so a slow creep counts
// the same at any frame rate.
class MotionMetrics {
public:
    enum Fault {Broken,Stretched,Slid,Unsupported,Jumped,count};
    static constexpr const char* names[]={"broken","stretched","slid","unsupported","jumped"};
    // Units on the floor, and units per second for any joint.
    static constexpr float slip=.05f,fastest=1900;
    // The weight may leave the paws for a moment within a step.
    static constexpr float tipped=14,patience=.25f;
    struct Report {
        int frames=0,faults[count]{},first[count]{-1,-1,-1,-1,-1};
        float slide=0,speed=0,tip=0;
        double jolt=0,sway=0; // sums of squares
        int jolts=0,steps=0;
        bool clean() const {
            for(int f:faults) if(f) return false;
            return true;
        }
        // RMS acceleration of the trunk, and of the skull during a walk.
        float trunk() const {return jolts?float(std::sqrt(jolt/jolts)):0;}
        float head() const {return steps?float(std::sqrt(sway/steps)):0;}
    };
    // Scenes in the order they are shown, stamped with their clock.
    void add(const Scene& s) {
        State now(s);
        const float dt=float(s.clock-last.clock);
        if(!now.finite) note(Broken);
        for(int i=0;i<4;i++) if(now.watched && now.limited[i]) {note(Stretched);break;}
        const bool follows=report_.frames && last.watched && now.watched && last.cat==s.cat && dt>1.e-5f && dt<.12f;
        if(!follows) {
            seen=0;off=0;
            for(int i=0;i<4;i++) down[i]=now.joint[i*3+2];
        } else {
            bool slid=false;
            for(int i=0;i<4;i++) {
                if(!now.planted[i] || !last.planted[i]) {down[i]=now.joint[i*3+2];continue;}
                const float d=length(now.joint[i*3+2]-down[i]);
                report_.slide=std::max(report_.slide,d);
                slid=slid || d>slip;
            }
            if(slid) note(Slid);
            float v=0;
            for(int i=0;i<State::joints;i++) v=std::max(v,length(now.joint[i]-last.joint[i])/dt);
            report_.speed=std::max(report_.speed,v);
            if(v>fastest) note(Jumped);
            off=now.tip>tipped || now.adrift?off+dt:0;
            report_.tip=std::max(report_.tip,now.tip);
            if(off>patience) note(Unsupported);
            now.speed[0]=(now.trunk-last.trunk)*(1/dt);
            now.speed[1]=(now.joint[State::joints-1]-last.joint[State::joints-1])*(1/dt);
            if(++seen>1) {
                const Vec a=(now.speed[0]-last.speed[0])*(1/dt),h=(now.speed[1]-last.speed[1])*(1/dt);
                report_.jolt+=dot(a,a);++report_.jolts;
                if(s.depart==1) {report_.sway+=dot(h,h);++report_.steps;}
            }
        }
        last=now;
        ++report_.frames;
    }
    const Report& report() const {return report_;}
private:
    struct State {
        static constexpr int joints=13;
        Vec joint[joints],trunk{},speed[2]{};
        bool planted[4]{},limited[4]{},watched=false,finite=true;
        bool adrift=false; // on the floor with nothing to bear the weight
        float tip=0;
        double clock=0;
        int cat=0;
        State()=default;
        explicit State(const Scene& s):clock(s.clock),cat(s.cat) {
            const auto& p=s.pose;
            const bool lying=Settle::active(p);
            // The turntable walks on the spot and keeps the way gone apart.
            const Vec gone{0,0,float(p.distance)};
            auto place=[&](Vec v) {return s.root.world(v+gone);};
            for(int i=0;i<4;i++) {
                const LegIK leg(p,i);
                const Vec local[]={leg.root,leg.bend,leg.sole};
                for(int k=0;k<3;k++) joint[i*3+k]=place(local[k]);
                planted[i]=!lying && clearance(p,i)==0;
                limited[i]=leg.limited;
            }
            const Mass mass(p);
            joint[12]=place(mass.head);
            trunk=place(mass.center());
            // A lying cat is carried onto its flank after the limbs are solved.
            watched=!s.perched && s.root.origin.y==0 && !lying;
            if(watched) {
                const Support support(s);
                tip=length(support.off);
                float borne=0;
                for(float l:support.load) borne+=l;
                adrift=borne<.5f;
            }
            for(auto& v:joint) finite=finite && std::isfinite(dot(v,v));
            finite=finite && sound(p);
        }
    };
    // Many channels never reach a watched joint, and the limits of the legs
    // swallow a NaN, so the pose itself has to be finite.
    static bool sound(const Posture& p) {
        float sum=p.reach+p.hip+p.chest+p.head+p.shoulder+p.drive+p.lean+p.nod+p.balance+p.hipShift+p.phase+
                  p.yaw+p.tilt+p.twist+p.bend+p.arch+p.squash+p.slouch+p.gather+p.coil+p.bodyRoll+
                  p.breath+p.blink+p.gazeX+p.gazeY+p.pupil+p.jaw+p.tongue+p.lick+p.fluff;
        for(float ear:p.ears) sum+=ear;
        for(auto& paw:p.paw) sum+=paw.x+paw.y+paw.z;
        for(auto& j:p.tail) sum+=j.unfold+j.lift+j.sweep+j.curl+j.down+j.up+j.wrap;
        for(auto& a:p.articulation) {
            sum+=a.pitch+a.yaw+a.roll;
            for(auto& toe:a.toe) sum+=toe.curl+toe.splay;
        }
        return std::isfinite(sum);
    }
    static float length(Vec v) {return std::sqrt(dot(v,v));}
    void note(Fault f) {if(!report_.faults[f]++) report_.first[f]=report_.frames;}
    State last;
    Vec down[4]{}; // where each planted paw came down
    Report report_;
    int seen=0;
    float off=0;
};
} // namespace paw::npr
