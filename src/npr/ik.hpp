#pragma once
#include "motion.hpp"

namespace paw::npr {
// One link on either side of the elbow. On the hind limb the femur and
// metatarsus form one virtual edge at a prescribed relative angle.
// Splitting that edge restores the stifle and the backwards pointing hock.
struct Lengths {float upper,lower,distal;};
inline constexpr Lengths forelimb{65,70,0},hindlimb{61,65,33};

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
        float h=a.anchorYaw+(.5f+.5f*freedom)*std::clamp(a.yaw,-.65f,.65f);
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

    // Calibrated for the seated and extended trunk profiles in model.hpp.
    // Both hips follow one pelvis, even when only one hind paw is in swing.
    static Vec pelvisCap(Vec center,const Posture& p) {
        float back=std::min(p.paw[2].z,p.paw[3].z);
        float lift=std::min(18.f,std::max(clearance(p,2),clearance(p,3)));
        float tucked=ease((center.z-back+12)/58);
        float fold=ease((.48f-p.hip)/.48f);
        // In the low crawl, leave space for the hock as the paw tucks
        // under the pelvis. Keep both hip sockets at the same height.
        center.y+=.24f*p.drive*lift;
        center.y+=(1-p.hip)*(11+15*tucked+fold*(7+15*tucked+1.43f*lift));
        center.z+=5-14*tucked;
        // Move towards the support midpoint only for the wide stance
        // between sitting and standing. Bound the response to remote targets.
        float mid=(p.paw[2].z+p.paw[3].z)*.5f;
        float wide=ease((std::abs(p.paw[2].z-p.paw[3].z)-56)/56);
        center.z+=.70f*wide*std::clamp(mid-center.z,-45.f,45.f);
        return center;
    }

    // Open the hock as the paw passes under the body. Fade this bias
    // near full reach and limit folding when the metatarsus is horizontal.
    static float hockAngle(float control,float rise,float reach) {
        float bias=.20f*ease((reach+5)/45)-.45f*ease((5-reach)/40);
        float angle=std::clamp(control,-.20f,.20f)+bias*ease((145-std::hypot(rise,reach))/42);
        float minimum=.18f*ease((reach-12)/18)-.72f*ease((rise-72)/34);
        return std::max(angle,minimum);
    }

    LegIK(const Posture& p,int i) {
        bool fore=i<2;
        float side=i%2?1.f:-1.f;
        float tuck=p.articulation[i].tuck;
        float gait=std::max(tuck,p.drive);
        float sway=p.balance+p.drive*2*std::sin(2*pi*p.phase);
        float ext=p.chest;
        cap=fore?Vec{side*(30-8*ext-4*gait)+sway,166-84*ext+94*p.shoulder,20+29*ext+.65f*p.lean}
                :Vec{side*(42-21*ext-2*gait)-sway,112-31*ext+90*p.hip,-25-53*ext-.32f*p.lean};
        float crouch=ease((125-cap.y)/43);
        if(fore) cap.y+=crouch*(12+.80f*std::min(clearance(p,i),18.f));
        else cap=pelvisCap(cap,p);
        // Move the socket up within the shoulder as the torso settles.
        root=cap-Vec{0,fore?27.f-19*ease((151-cap.y)/59):16.f,0};
        float scale=fore?1.f:11.f/12;
        // Leave room below the socket for the folded links. A trailing
        // hind leg needs more clearance, while a normal swing uses up to 18.
        float drop=81;
        if(!fore) {
            float trail=ease((root.z-p.paw[i].z+11)/60);
            float extra=36*trail+11*ease((root.y-130)/24);
            drop=82+std::min(extra,std::max(0.f,root.y-82-18));
        }
        float lift=std::clamp(clearance(p,i),0.f,std::max(0.f,root.y-drop));
        frame=PawFrame(p.articulation[i],lift,(cap.y-lift)*(fore?.72f:.69f));
        // The carpus settles back when prone. The hind chain terminates
        // closer to the pad at the metatarsophalangeal joint.
        Vec offset=frame.rotate(fore?Vec{0,24-9*crouch,-5-8*crouch}:Vec{0,15,-3});
        Lengths links=fore?forelimb:hindlimb;
        float hock=fore?0:hockAngle(p.articulation[i].hock,root.y-lift-offset.y,
                                    p.paw[i].z+offset.z-root.z);
        float parallel=links.upper+links.distal*std::cos(hock);
        float lateral=links.distal*std::sin(hock);
        float a=std::hypot(parallel,lateral),b=links.lower;

        // Preserve floor height before lateral reach. The small gap at both
        // ends of the working range keeps the bend plane well-conditioned.
        float farLimit=a+b-2;
        Vec origin=root-offset;
        sole=p.paw[i]-Vec{0,12*scale,0};
        sole.y=lift;
        float dy=origin.y-sole.y;
        float reach=farLimit+(fore?22.f:0.f);
        float width=std::sqrt(std::max(0.f,reach*reach-dy*dy));
        // Only the workbench route plans staggered, yawed contacts.
        // Its inside foot can approach the midline during a turn.
        sole.x=side*std::clamp(side*sole.x,18.f-16*tuck,side*origin.x+std::min(60.f,width));
        float dx=sole.x-origin.x;
        float depth=std::sqrt(std::max(0.f,width*width-dx*dx));
        // Forepaws have less backward travel as the chest comes down.
        float back=fore?std::max(-depth,42-dy):-depth;
        sole.z=std::clamp(sole.z,origin.z+back,origin.z+depth);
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
        // Fold mostly fore and aft once the paws travel under the trunk.
        Vec pole{side*(fore?.07f:.18f)*(1-std::max(tuck,.55f*p.drive)),0,fore?-1.f:1.f};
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
