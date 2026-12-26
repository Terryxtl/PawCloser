#pragma once
#include "spine.hpp"

namespace paw::npr {
// Two links bend at the elbow. The hind limb folds in a Z, so the metatarsus is
// aimed first and the femur and tibia then close the chain onto the hock.
struct Lengths {float upper,lower,distal;};
inline constexpr Lengths forelimb{65,70,0},hindlimb{61,65,33};

// Polynomial maximum and minimum. They touch the plain ones outside the band k.
inline float softMax(float a,float b,float k) {
    float h=std::max(0.f,k-std::abs(a-b));
    return std::max(a,b)+h*h/(4*k);
}
inline float softMin(float a,float b,float k) {return -softMax(-a,-b,k);}

struct PawFrame {
    Vec x,y,z;
    Vec rotate(Vec v) const {return x*v.x+y*v.y+z*v.z;}
    PawFrame()=default;
    PawFrame(const PawControl& a,float lift,float room) {
        // Keep the sole pole pinned. Ease tilt out before a rim can hit
        // the floor. Yaw is independent of the ground normal.
        // A deeply folded leg has less room for wrist rotation.
        float freedom=std::max(.16f+.84f*ease((room-50)/68),a.hang);
        float tilt=ease(lift/12)*freedom;
        // Turn the pad once the wrist can swing back without meeting the belly.
        float present=a.presentPad*ease((lift-18)/44);
        float p=tilt*std::clamp(a.pitch,-.40f,.40f)-1.36f*(1-a.groom)*present+.80f*a.hang*(1-present);
        float r=tilt*std::clamp(a.roll,-.35f,.35f);
        float h=a.anchorYaw+(.5f+.5f*freedom)*std::clamp(a.yaw,-.65f,.65f);
        Vec right{std::cos(h),0,-std::sin(h)},up{0,1,0},ahead{std::sin(h),0,std::cos(h)};
        z=ahead*std::cos(p)-up*std::sin(p);
        Vec normal=up*std::cos(p)+ahead*std::sin(p);
        x=right*std::cos(r)+normal*std::sin(r);
        y=cross(z,x);
        float k=a.groom*present;
        if(k>0) {
            y=unit(blend(y,a.back,k));
            z=blend(z,a.toes,k);
            z=unit(z-y*dot(y,z));
            x=cross(y,z);
        }
    }
    // Level the sole without changing its heading.
    PawFrame level(float k) const {
        PawFrame f;
        f.y=unit(y+(Vec{0,1,0}-y)*k);
        Vec ahead=unit(Vec{z.x,0,z.z}+x*1.e-4f);
        f.z=z+(ahead-z)*k;
        f.z=unit(f.z-f.y*dot(f.y,f.z));
        f.x=cross(f.y,f.z);
        return f;
    }
    // Lean the instep towards the forearm, given from the wrist to the elbow.
    // Beyond a right angle the skin of a raised wrist folds into itself.
    void relax(Vec forearm,float k) {
        float excess=.10f-dot(y,forearm);
        if(excess<=0) return;
        y=unit(y+forearm*(excess*k));
        z=unit(z-y*dot(y,z));
        x=cross(y,z);
    }
    void yaw(float c,float s) {
        for(Vec* v:{&x,&y,&z}) *v={c*v->x+s*v->z,v->y,c*v->z-s*v->x};
    }
};

struct LegIK {
    Vec cap,root,bend,lower,wrist,sole;
    PawFrame frame;
    bool limited=false;
    float slid=0; // how far a long reach drew the shoulder of a foreleg after it
    // Without `whole` it stops once `limited` is known, and the joints beyond
    // are not to be read.
    LegIK(const Posture& p,int i,bool whole=true) {
        if(i<2) fore(p,i,whole);
        else hind(p,i,whole);
    }
private:
    // Swing the elbow or stifle about the line between the two ends of the limb.
    static Vec turned(Vec v,Vec axis,float angle) {
        return angle==0?v:v*std::cos(angle)+cross(axis,v)*std::sin(angle);
    }
    // The socket sits inside the pelvis at every height. A cat that sits or
    // crouches folds its hind legs beneath it and never lifts them over its back.
    static Vec socket(const Posture& p,float side) {
        float ext=p.chest,sway=p.balance+p.drive*2*std::sin(2*pi*p.phase);
        Vec hip{side*(54-33*ext)-sway+p.hipShift,62-5*ext+64*ext*(1-ext)+90*p.hip,-33-45*ext-.32f*p.lean};
        return Spine(p).point(hip,3);
    }
    void hind(const Posture& p,int i,bool whole) {
        const float side=i%2?1.f:-1.f;
        const auto& control=p.articulation[i];
        const float tuck=control.tuck;
        constexpr float reach=hindlimb.upper+hindlimb.lower+hindlimb.distal-5;
        root=socket(p,side);
        cap=root+Vec{0,20,-4};
        // Two folded links and the instep still need this much height.
        float lift=std::clamp(clearance(p,i),0.f,std::clamp(root.y-46,0.f,16+.5f*std::max(0.f,root.y-86)));
        frame=PawFrame(control,lift,(root.y+46-lift)*.69f);
        // A low pelvis brings the heel down. It peels off before the toes do,
        // unless the pelvis is too low for the hock to rise above the hip.
        float flat=ease((98-root.y)/32)*(1-ease(lift/9)*ease((root.y-54)/40));
        Vec offset=frame.rotate({0,15-5*flat,-3});
        Vec origin=root-offset;
        sole={p.paw[i].x,lift,p.paw[i].z};
        // Preserve floor height before lateral reach.
        float dy=origin.y-lift,width=std::sqrt(std::max(0.f,reach*reach-dy*dy));
        // Only the workbench route plans staggered, yawed contacts.
        // Its inside foot can approach the midline during a turn.
        sole.x=side*std::clamp(side*sole.x,std::max(18.f-24*tuck-control.inward,side*root.x-16-2*std::max(0.f,root.y-66)),side*origin.x+std::min(60.f,width));
        float dx=sole.x-origin.x,depth=std::sqrt(std::max(0.f,width*width-dx*dx));
        // A low pelvis cannot trail a paw without driving the stifle down.
        float trail=std::min(depth,2.7f*std::clamp(root.y-61,0.f,20.f)+1.3f*std::max(0.f,root.y-81)-22);
        sole.z=std::clamp(sole.z,origin.z-trail,origin.z+depth);
        Vec error=sole+Vec{0,11,0}-p.paw[i];
        limited=dot(error,error)>.000001f;
        if(!whole) return;
        wrist=sole+offset;

        // Lean of the metatarsus behind the vertical. The heel lands low, rolls
        // up as the hip passes over the foot and folds back in the swing.
        float ahead=std::clamp(sole.z-root.z,-55.f,55.f);
        float lean=.38f+.0070f*ahead+std::clamp(control.hock,-.25f,.25f)+.34f*ease(lift/14);
        lean+=(1.70f-lean)*flat;
        const float heading=control.anchorYaw+.5f*std::clamp(control.yaw,-.65f,.65f);
        const Vec toes{std::sin(heading),0,std::cos(heading)};
        Vec up=root-wrist;
        float d=std::sqrt(dot(up,up));
        up=up*(1/d);
        Vec back=unit(up*dot(toes,up)-toes);
        Vec shin=Vec{0,std::cos(lean),0}-toes*std::sin(lean);
        float angle=std::atan2(dot(shin,back),dot(shin,up));
        // Keep the hock behind the line to the hip and within reach of the
        // folded and the stretched thigh.
        constexpr float foot=hindlimb.distal,near=30,far=hindlimb.upper+hindlimb.lower-2;
        auto swing=[&](float radius) {
            return std::acos(std::clamp((d*d+foot*foot-radius*radius)/(2*foot*d),-1.f,1.f));
        };
        angle=softMax(angle,std::max(.16f,swing(near)),.20f);
        angle=softMin(angle,std::max(.10f,swing(far)),.16f);
        lower=wrist+(up*std::cos(angle)+back*std::sin(angle))*foot;

        Vec axis=lower-root;
        float span=std::sqrt(dot(axis,axis));
        axis=axis*(1/span);
        // The stifle points forward, a little outwards and wider when folded.
        float open=.23f*(1-std::max(tuck,.55f*p.drive))+.03f*tuck;
        Vec pole{side*open,0,1};
        Vec outward=unit(pole-axis*dot(pole,axis));
        constexpr float a=hindlimb.upper,b=hindlimb.lower;
        float along=(a*a-b*b+span*span)/(2*span);
        const Vec middle=root+axis*along;
        const float radius=std::sqrt(std::max(0.f,a*a-along*along));
        // A folded stifle swings up beside the belly instead of below the paw.
        const float rest=std::max(23.f,wrist.y+12);
        Vec beside{side*.5f,1,0};
        beside=beside-axis*dot(beside,axis);
        for(int pass=0;pass<6;pass++) {
            float need=std::max(0.f,rest-middle.y-radius*outward.y)/std::max(1.f,radius);
            outward=unit(outward+beside*need);
        }
        bend=middle+turned(outward,axis,control.swivel)*radius;
    }
    void fore(const Posture& p,int i,bool whole) {
        float side=i%2?1.f:-1.f;
        float tuck=p.articulation[i].tuck;
        float gait=std::max(tuck,p.drive);
        float sway=p.balance+p.drive*2*std::sin(2*pi*p.phase);
        float ext=p.chest;
        cap={side*(38-16*ext-4*gait)+sway,146-64*ext+94*p.shoulder,20+29*ext+.65f*p.lean};
        Spine spine(p);
        cap=spine.point(cap,15);
        auto control=p.articulation[i];
        Vec paw=p.paw[i];
        // In a walking turn the chest yaws ahead of the pelvis. Solve the
        // foreleg in the frame of the chest, or its limits and elbow plane
        // would follow the hips and let the inner leg cross the midline.
        const float girdle=tuck*spine.yaw(15);
        const float gc=std::cos(girdle),gs=std::sin(girdle);
        auto spin=[&](Vec v,float s) {
            float z=v.z-spine.pivot;
            return Vec{gc*v.x+s*z,v.y,spine.pivot+gc*z-s*v.x};
        };
        if(girdle) {
            cap=spin(cap,-gs);paw=spin(paw,-gs);
            control.anchorYaw-=girdle;
        }
        // Slide each shoulder blade with its foreleg as the trunk passes the
        // pad. It also rides up over a loaded leg and drops as the paw swings.
        cap.z+=tuck*std::clamp(.22f*(paw.z-cap.z),-9.f,10.f);
        cap.y+=tuck*6*ease((cap.z+14-paw.z)/62)*(1-ease(clearance(p,i)/9));
        float raised=std::max(control.presentPad,control.hang);
        // A grooming arm hangs from a relaxed shoulder below the cheek.
        // Holding a ledge at chin height leaves it down behind that ledge.
        const float hoist=std::max(control.presentPad,control.hang*ease((paw.y-165)/110));
        const float sunk=control.hang*(1-hoist);
        float overhead=hoist*(1-control.groom);
        cap=cap+Vec{side*13,18,8}*overhead;
        float crouch=ease((125-cap.y)/43);
        cap.y+=.80f*crouch*std::min(clearance(p,i),18.f);
        // Move the socket up within the shoulder as the torso settles.
        root=cap-Vec{0,27-19*ease((151-cap.y)/59),0};
        // Leave room below the socket for the folded links. A prone cat folds deeper.
        // The high five folds forward, not under a weight-bearing shoulder.
        float drop=81-14*(1-ease(ext))-25*crouch-200*raised;
        float lift=std::clamp(clearance(p,i),0.f,std::clamp(root.y-drop,0.f,60+400*raised));
        frame=PawFrame(control,lift,(cap.y-lift)*.72f);
        if(control.groom*raised>0) {
            Vec rest=paw-Vec{0,12,0},elbow=blend(root,rest,.45f)+unit(control.elbow)*45;
            frame.relax(unit(elbow-rest),control.groom*raised);
        }
        // The carpus settles back when prone.
        Vec offset=frame.rotate({0,24-9*crouch,-5-8*crouch});
        constexpr float a=forelimb.upper,b=forelimb.lower;

        // Preserve floor height before lateral reach. The small gap at both
        // ends of the working range keeps the bend plane well-conditioned.
        float farLimit=a+b-2;
        // Include the seated socket shift when checking an overhead reach.
        // The shoulder blades ride high, so the forelegs stand nearly straight.
        // They sink again as the head bends down to a lifted paw.
        float seated=1-ease(ext);
        const float down=raised+p.articulation[i^1].presentPad+2*std::max(0.f,p.nod-.04f);
        Vec slide=Vec{0,(30+8*(1-ease(down/.4f)))*(1-sunk)-26*control.groom*raised,20}*seated;
        slide.y-=17*control.slack*seated;
        Vec origin=root-offset+slide*raised;
        sole=paw-Vec{0,12,0};
        sole.y=lift;
        float dy=origin.y-sole.y;
        float reach=farLimit+22;
        float width=std::sqrt(std::max(0.f,reach*reach-dy*dy));
        // Only the workbench route plans staggered, yawed contacts.
        // Its inside foot can approach the midline during a turn.
        sole.x=side*std::clamp(side*sole.x,18.f-24*tuck-control.inward-18*control.groom*raised,side*origin.x+std::min(60+32*raised+control.outward,width));
        float dx=sole.x-origin.x;
        float depth=std::sqrt(std::max(0.f,width*width-dx*dx));
        // Forepaws have less backward travel as the chest comes down.
        float back=std::max(-depth,42-dy-190*raised);
        sole.z=std::clamp(sole.z,origin.z+back,origin.z+depth);
        // A seated cat carries the shoulders high and forward over the
        // folded haunches. Slide the scapula without moving a planted pad.
        cap.y+=10*seated*(1-sunk);
        root=root+slide;
        Vec delta=sole+offset-root;
        float d=std::sqrt(dot(delta,delta));
        Vec axis=delta*(1/d);
        // The sliding scapula follows long reaches before the toes lose contact.
        if(d>farLimit) {
            slid=d-farLimit;
            root=root+axis*(d-farLimit);
            d=farLimit;
        }
        Vec error=sole+Vec{0,12,0}-paw;
        limited=dot(error,error)>.000001f;
        if(!whole) return;
        wrist=sole+offset;
        // Fold mostly fore and aft once the paws travel under the trunk.
        // A slumped cat rests with its elbows out, clear of the belly.
        // On the narrow track they open just enough to pass one another.
        float open=.07f*(1-std::max(tuck,.55f*p.drive))+.12f*tuck;
        Vec pole{side*open,0,-1};
        pole=blend(pole,{side*.95f,0,-.12f},std::max(.70f*seated*(1-tuck),spine.slouch));
        // Out to the side it would bow the whole arm.
        pole=blend(pole,{side*.1f,-.3f,-1},control.tucked);
        // Keep the elbow below a raised wrist as it passes shoulder height,
        // and behind the ledge that the paw holds on to.
        Vec elbow=blend({side*.52f,-1,-.12f},control.elbow,control.groom);
        elbow=blend(elbow,{side*.10f,-.60f,-1},control.hang*(1-control.presentPad));
        pole=blend(pole,elbow,ease(raised/.75f));
        Vec outward=unit(pole-axis*dot(pole,axis));
        float along=(a*a-b*b+d*d)/(2*d);
        float height=std::sqrt(std::max(0.f,a*a-along*along));
        bend=root+axis*along+turned(outward,axis,control.swivel)*height;
        lower=blend(wrist,bend,.5f);
        if(!girdle) return;
        for(Vec* v:{&cap,&root,&bend,&lower,&wrist,&sole}) *v=spin(*v,gs);
        frame.yaw(gc,gs);
        // Rounding must not creep into a planted contact.
        if(!limited) {sole.x=p.paw[i].x;sole.z=p.paw[i].z;}
    }
};
} // namespace paw::npr
