#pragma once
#include "rig.hpp"

namespace paw::npr {
// Keep the limbs, the head and the trunk out of one another. A contact turns
// the elbow or stifle about the line from the socket to the paw, moves a paw
// that is in the air and makes the head give way. Planted and working paws stay
// where they are. One small projection finds the least movement that opens all
// contacts at once, a little compliant so that a limb caught between two others
// settles halfway. The result depends on the pose alone, so it can neither
// jitter nor drift. Solving again from the new pose would open the contacts
// further, but it makes limbs that cross jump from one side to the other. The
// flesh takes up what is left.
class Separation {
public:
    static constexpr int sweeps=12;
    // Flesh gives by this much before a contact counts.
    static constexpr float fur=1.5f,belly=9,lap=5;
    // How far the pose may move away from the authored one.
    static constexpr float maxTurn=.24f,maxPaw=16,maxHead=16;

    // Paws which follow a target of their own, such as a key or the mouse.
    static void resolve(Posture& pose,const std::array<bool,4>& working={}) {
        Separation s(pose,working);
        s.collect();
        if(s.count) s.solve();
    }
private:
    struct Limb {
        LegIK ik;
        Vec across;      // The way the joint moves as it turns.
        float radius=0;  // Arc of the joint.
    };
    // Rejects whole limbs before the capsules meet one by one.
    struct Box {
        Vec lo{1e6f,1e6f,1e6f},hi{-1e6f,-1e6f,-1e6f};
        void add(const Proxy& s,float slack=0) {
            const float r=std::max(s.ra,s.rb)*std::max(1.f,s.wide)+slack;
            for(Vec v:{s.a,s.b}) {
                lo={std::min(lo.x,v.x-r),std::min(lo.y,v.y-r),std::min(lo.z,v.z-r)};
                hi={std::max(hi.x,v.x+r),std::max(hi.y,v.y+r),std::max(hi.z,v.z+r)};
            }
        }
        bool meets(const Box& b) const {
            return lo.x<b.hi.x && b.lo.x<hi.x && lo.y<b.hi.y && b.lo.y<hi.y && lo.z<b.hi.z && b.lo.z<hi.z;
        }
    };
    // Which joints a station of a proxy hangs from.
    struct End {int limb=-1;float swing=0,paw=0,head=0;};
    // One contact and how fast it opens with each unknown.
    struct Hit {
        float depth,push=0,stiff=0;
        Vec normal;
        End end[2];
        float turn[2]{};
    };
    static constexpr int most=48;
    // A swivel counts as the travel of a joint this far from its axis.
    static constexpr float lever=40,compliance=.22f,headGive=.35f;

    Posture& p;
    Proxies body;
    std::array<float,4> air{};
    std::array<Limb,4> limbs;
    Hit hits[most];
    int count=0;

    static Limb make(const Posture& pose,int i) {
        Limb limb{LegIK(pose,i),{}};
        const Vec axis=unit((i<2?limb.ik.wrist:limb.ik.lower)-limb.ik.root);
        Vec arm=limb.ik.bend-limb.ik.root;
        arm=arm-axis*dot(arm,axis);
        limb.radius=std::sqrt(dot(arm,arm));
        limb.across=limb.radius>.01f?cross(axis,arm)*(1/limb.radius):Vec{};
        return limb;
    }
    Separation(Posture& pose,const std::array<bool,4>& working):
        p(pose),limbs{make(pose,0),make(pose,1),make(pose,2),make(pose,3)} {
        const HeadFrame head(p);
        Skeleton rig;
        body.trunk(Trunk(rig,p,head.sway,head.bob,{},true));
        for(int i=0;i<4;i++) air[i]=working[i]?0:ease((clearance(p,i)-p.articulation[i].support-1)/9);
    }
    static End end(int part,float along) {
        using B=Proxies;
        if(part==B::Skull || part==B::Muzzle) return {-1,0,0,1};
        if(part>=B::Tail || part<B::Fore) return {};
        if(part<B::Hind) {
            const int k=part-B::Fore,j=k%3;
            if(j==B::Upper) return {k/3,along,0,0};
            if(j==B::Forearm) return {k/3,1-along,along,0};
            return {k/3,0,1,0};
        }
        const int k=part-B::Hind,j=k%5,limb=2+k/5;
        if(j==B::Thigh) return {limb,along,0,0};
        if(j==B::Ham) return {limb,.6f*along,0,0};
        if(j==B::Shin) return {limb,1-along,.6f*along,0};
        return {limb,0,1,0};
    }
    void add(float depth,Vec normal,End a,End b) {
        if(count==most) return;
        Hit hit{depth,0,0,normal,{a,b},{}};
        for(int k=0;k<2;k++) {
            const End& e=hit.end[k];
            if(e.limb<0) {hit.stiff+=headGive*e.head;continue;}
            const auto& limb=limbs[e.limb];
            hit.turn[k]=(k?-1:1)*e.swing*dot(limb.across,normal)*limb.radius/lever;
            hit.stiff+=hit.turn[k]*hit.turn[k]+air[e.limb]*e.paw*e.paw;
        }
        if(hit.stiff>0) hits[count++]=hit;
    }
    // Two limbs that meet head on could pass on either side. The hint picks one
    // for good: the stifle swings outside the elbow and left limbs stay left.
    void meet(int a,float along,int b,float slack,float hint=0) {
        const Proxy& ball=body.part[a];
        const auto hit=touch(body.part[b],blend(ball.a,ball.b,along),ball.ra+(ball.rb-ball.ra)*along);
        const float depth=press(hit.depth-slack);
        if(depth>0) add(depth,hint?unit(hit.normal+Vec{hint,0,0}):hit.normal,end(a,along),end(b,hit.along));
    }
    void collect() {
        using B=Proxies;
        count=0;
        for(int i=0;i<4;i++) body.limb(limbs[i].ik,i);
        body.head(HeadFrame(p));
        Box box[4],face;
        face.add(body.part[B::Skull]);face.add(body.part[B::Muzzle]);
        for(int i=0;i<2;i++) {
            for(int j=0;j<3;j++) box[i].add(body.part[B::arm(i,j)],1.5f);
            for(int j=0;j<5;j++) box[2+i].add(body.part[B::leg(i,j)],1.5f);
        }
        for(int i=0;i<2;i++) {
            const float out=i?.7f:-.7f;
            const int upper=B::arm(i,B::Upper),fore=B::arm(i,B::Forearm),palm=B::arm(i,B::Palm);
            const int shin=B::leg(i,B::Shin),instep=B::leg(i,B::Instep),sole=B::leg(i,B::Sole);
            // The chin rests between the forelegs and a cheek against a shoulder.
            if(box[i].meets(face)) for(int skull:{int(B::Skull),int(B::Muzzle)}) {
                meet(upper,.6f,skull,8);meet(fore,0,skull,fur+4);meet(fore,.5f,skull,fur);
                meet(palm,0,skull,fur);meet(palm,1,skull,fur);
            }
            if(box[0].meets(box[1])) for(int j=0;j<3;j++) {
                const int other=B::arm(1-i,j);
                meet(fore,.5f,other,fur,out);meet(palm,0,other,fur,out);meet(palm,1,other,fur,out);
                if(!i) meet(fore,0,other,fur,out);
            }
            for(int side=0;side<2;side++) if(box[i].meets(box[2+side])) for(int j=0;j<5;j++) {
                const int leg=B::leg(side,j);
                const float soft=j<=B::Ham?lap:fur;
                const float hint=side==i?-out:out;
                meet(upper,.7f,leg,soft,hint);meet(fore,0,leg,soft,hint);meet(fore,.5f,leg,soft,hint);
                meet(palm,0,leg,soft,hint);meet(palm,1,leg,soft,hint);
            }
            for(int k:{int(B::Belly),int(B::Chest)}) {
                meet(fore,.5f,k,belly+3);meet(palm,0,k,belly);meet(palm,1,k,belly);
            }
            if(box[2].meets(box[3])) for(int j=0;j<5;j++) {
                const int other=B::leg(1-i,j);
                const float soft=j<=B::Ham?lap:fur;
                meet(shin,.5f,other,soft,out);meet(instep,0,other,soft,out);
                meet(sole,0,other,soft,out);meet(sole,1,other,soft,out);
                if(!i) meet(shin,0,other,lap,out);
            }
            if(box[2+i].meets(face)) for(int skull:{int(B::Skull),int(B::Muzzle)}) {
                meet(shin,0,skull,fur+2);meet(instep,0,skull,fur);meet(sole,0,skull,fur);meet(sole,1,skull,fur);
            }
            for(int k:{int(B::Pelvis),int(B::Belly),int(B::Chest)}) {
                meet(instep,0,k,belly+4);meet(sole,0,k,belly+2);meet(sole,1,k,belly+2);
            }
        }
        // Elbows and stifles stay above the floor when they swing.
        for(int i=0;i<4;i++) {
            const float depth=press((i<2?14.f:17.f)-limbs[i].ik.bend.y);
            if(depth>0) add(depth,{0,1,0},{i,1,0,0},{});
        }
    }
    void solve() {
        float turn[4]{};
        Vec step[4]{},head{};
        for(int s=0;s<sweeps;s++) for(int c=0;c<count;c++) {
            Hit& h=hits[c];
            float open=0;
            for(int k=0;k<2;k++) {
                const End& e=h.end[k];
                const float sign=k?-1.f:1.f;
                if(e.limb<0) {open+=sign*e.head*dot(head,h.normal);continue;}
                open+=h.turn[k]*turn[e.limb]+sign*e.paw*dot(step[e.limb],h.normal);
            }
            // Never pull a limb back towards its neighbour.
            const float next=std::max(0.f,h.push+(h.depth-open-compliance*h.push)/(h.stiff+compliance));
            const float change=next-h.push;
            if(change==0) continue;
            h.push=next;
            for(int k=0;k<2;k++) {
                const End& e=h.end[k];
                const float sign=k?-1.f:1.f;
                if(e.limb<0) {head=head+h.normal*(sign*e.head*headGive*change);continue;}
                turn[e.limb]+=h.turn[k]*change;
                step[e.limb]=step[e.limb]+h.normal*(sign*e.paw*air[e.limb]*change);
            }
        }
        auto limit=[](Vec v,float most) {
            const float length=std::sqrt(dot(v,v));
            return length>.001f?v*(most*std::tanh(length/most)/length):v;
        };
        for(int i=0;i<4;i++) {
            auto& control=p.articulation[i];
            control.swivel+=maxTurn*std::tanh(turn[i]/(lever*maxTurn));
            // Fade with the lift, or the first contact would snatch the paw away.
            // A paw still on its way up to a ledge stays below it.
            const float low=std::min(p.paw[i].y,control.support+(i<2?12.f:11.f));
            p.paw[i]=p.paw[i]+limit(step[i],maxPaw)*air[i];
            p.paw[i].y=std::max(p.paw[i].y,low);
        }
        p.neck=p.neck+limit(head,maxHead);
    }
};
} // namespace paw::npr
