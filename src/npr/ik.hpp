#pragma once
#include "motion.hpp"

namespace paw::npr {
// One link on either side of the elbow. On the hind limb the femur and
// metatarsus form one virtual edge at a prescribed relative angle.
// Splitting that edge restores the stifle and the backwards pointing hock.
struct Lengths {float upper,lower,distal;};
inline constexpr Lengths forelimb{54,83,0},hindlimb{53,70,39};

struct PawFrame {
    Vec x,y,z;
    Vec rotate(Vec v) const {return x*v.x+y*v.y+z*v.z;}
    PawFrame()=default;
    PawFrame(const PawControl& a,float lift,float room) {
        // Keep the sole pole pinned. Ease tilt out before a rim can hit
        // the floor. Yaw is independent of the ground normal.
        // A deeply folded leg has less room for wrist rotation.
        float freedom=.16f+.84f*ease((room-50)/68);
        float tilt=ease(lift/12)*freedom;
        float p=tilt*std::clamp(a.pitch,-.48f,.48f);
        float r=tilt*std::clamp(a.roll,-.35f,.35f);
        float h=(.5f+.5f*freedom)*std::clamp(a.yaw,-.65f,.65f);
        Vec right{std::cos(h),0,-std::sin(h)},up{0,1,0},ahead{std::sin(h),0,std::cos(h)};
        z=ahead*std::cos(p)-up*std::sin(p);
        Vec normal=up*std::cos(p)+ahead*std::sin(p);
        x=right*std::cos(r)+normal*std::sin(r);
        y=cross(z,x);
    }
};

struct LegIK {
    Vec cap,root,bend,lower,wrist,sole;
    PawFrame frame;
    bool limited=false;

    LegIK(const Posture& p,int i) {
        bool fore=i<2;
        float side=i%2?1.f:-1.f;
        float sway=p.balance+p.drive*2*std::sin(2*pi*p.phase);
        float ext=p.chest;
        cap=fore?Vec{side*(30-8*ext)+sway,166-84*ext+94*p.shoulder,20+29*ext+.65f*p.lean}
                :Vec{side*(42-21*ext)-sway,112-31*ext+90*p.hip,-25-53*ext-.32f*p.lean};
        // Move the socket up within the shoulder as the torso settles.
        root=cap-Vec{0,fore?27.f-22*ease((151-cap.y)/69):16.f,0};
        float scale=fore?1.f:11.f/12;
        float lift=std::min(clearance(p,i),root.y-(fore?41.f:47.f));
        frame=PawFrame(p.articulation[i],lift,cap.y-lift);
        Vec offset=frame.rotate(Vec{0,24,-5}*scale);
        Lengths links=fore?forelimb:hindlimb;
        // Stay below the angle that would take the hock across the
        // target axis at maximum extension.
        float hock=fore?0:std::clamp(p.articulation[i].hock,-.20f,.20f);
        float parallel=links.upper+links.distal*std::cos(hock);
        float lateral=links.distal*std::sin(hock);
        float a=std::hypot(parallel,lateral),b=links.lower;

        // Preserve floor height before lateral reach. The small gap at both
        // ends of the working range keeps the bend plane well-conditioned.
        float nearLimit=fore?42.f:31.f,farLimit=a+b-2;
        Vec origin=root-offset;
        sole=p.paw[i]-Vec{0,12*scale,0};
        sole.y=lift;
        float dy=origin.y-sole.y;
        float reach=farLimit+(fore?22.f:0.f);
        float width=std::sqrt(std::max(0.f,reach*reach-dy*dy));
        sole.x=side*std::clamp(side*sole.x,18.f,side*origin.x+std::min(60.f,width));
        float dx=sole.x-origin.x;
        float depth=std::sqrt(std::max(0.f,width*width-dx*dx));
        // When prone, keep the forepaw ahead of its elbow. The rear
        // foot can also step behind the pelvis, lowering in a tight tuck.
        float gap=std::sqrt(std::max(0.f,nearLimit*nearLimit-dx*dx-dy*dy));
        float back=fore?std::max(-depth,gap-std::max(0.f,dy-nearLimit)):-depth;
        sole.z=std::clamp(sole.z,origin.z+back,origin.z+depth);
        if(!fore && gap>0) {
            float dz=sole.z-origin.z;
            sole.y=std::min(sole.y,origin.y-std::sqrt(std::max(0.f,nearLimit*nearLimit-dx*dx-dz*dz)));
        }
        Vec delta=sole+offset-root;
        float d=std::sqrt(dot(delta,delta));
        Vec axis=delta*(1/d);
        // The sliding scapula follows long reaches before the toes lose contact.
        if(fore && d>farLimit) {
            root=root+axis*(d-farLimit);
            d=farLimit;
        }
        Vec error=sole+Vec{0,12*scale,0}-p.paw[i];
        limited=dot(error,error)>.000001f;
        wrist=sole+offset;
        Vec pole{side*(fore?.07f:.18f),0,fore?-1.f:1.f};
        Vec outward=unit(pole-axis*dot(pole,axis));
        float along=(a*a-b*b+d*d)/(2*d);
        float height=std::sqrt(std::max(0.f,a*a-along*along));
        Vec direction=(axis*along+outward*height)*(1/a);
        Vec tangent=(outward*along-axis*height)*(1/a);
        Vec upperDirection=(direction*parallel+tangent*lateral)*(1/a);
        bend=root+upperDirection*links.upper;
        lower=fore?blend(wrist,bend,.5f):wrist-(direction*a-upperDirection*links.upper);
    }
};
} // namespace paw::npr
