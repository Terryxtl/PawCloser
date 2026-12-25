#pragma once
#include "head_frame.hpp"
#include "ik.hpp"
#include "proxy.hpp"
#include "trunk.hpp"

namespace paw::npr {
// Contact proxies of the whole cat: 27 tapered capsules on the solved joints.
struct Proxies {
    enum : int {Pelvis,Belly,Chest,Skull,Muzzle,Fore,Hind=Fore+6,Tail=Hind+10,count=Tail+6};
    enum : int {Upper,Forearm,Palm};
    enum : int {Thigh,Ham,Shin,Instep,Sole};
    std::array<Proxy,count> part;
    static constexpr int arm(int side,int j) {return Fore+3*side+j;}
    static constexpr int leg(int side,int j) {return Hind+5*side+j;}
    static float fold(const LegIK& ik) {
        const Vec chord=ik.lower-ik.root;
        return ease((92-std::sqrt(dot(chord,chord)))/44);
    }
    // The first rows of the trunk close the rump and the last ones the neck.
    void trunk(const Trunk& torso) {
        constexpr int from[]={4,8,12},to[]={8,12,16};
        for(int k=0;k<3;k++) {
            const auto &a=torso.rows[from[k]],&b=torso.rows[to[k]];
            const float wa=std::sqrt(dot(a.x,a.x)),wb=std::sqrt(dot(b.x,b.x));
            const float da=std::sqrt(dot(a.z,a.z)),db=std::sqrt(dot(b.z,b.z));
            part[Pelvis+k]={a.center,b.center,da,db,unit(a.x+b.x),(wa+wb)/(da+db)};
        }
    }
    void head(const HeadFrame& frame) {
        const Vec side=frame.turn({1,0,0}),middle=frame.origin+frame.turn({0,4,5});
        part[Skull]={middle,middle,65,65,side,1.24f};
        part[Muzzle]={frame.origin+frame.turn({0,-22,20}),frame.origin+frame.turn({0,-22,46}),36,27,side,1.3f};
    }
    void limb(const LegIK& ik,int i) {
        if(i<2) {
            part[arm(i,Upper)]={ik.root,ik.bend,22,14};
            part[arm(i,Forearm)]={ik.bend,ik.wrist,14,11.8f};
            part[arm(i,Palm)]={ik.wrist,ik.sole+ik.frame.rotate({0,9,3}),11.8f,11};
            return;
        }
        const float k=fold(ik);
        part[leg(i-2,Thigh)]={ik.root,ik.bend,24*(1+.26f*k),18*(1+.12f*k)};
        part[leg(i-2,Ham)]={ik.root+Vec{0,-5-19*k,-12+3*k},blend(ik.bend,ik.lower,.34f+.16f*k),17+9*k,11+5*k};
        part[leg(i-2,Shin)]={ik.bend,ik.lower,16,8.8f};
        part[leg(i-2,Instep)]={ik.lower,ik.wrist,8.8f,10};
        part[leg(i-2,Sole)]={ik.wrist,ik.sole+ik.frame.rotate({0,9,4}),10,10};
    }
    // Every proxy of a solved pose, for tests and the debug view.
    static Proxies of(const Posture& pose,const Skeleton& solved) {
        Proxies body;
        Skeleton rig;
        const HeadFrame frame(pose);
        body.trunk(Trunk(rig,pose,frame.sway,frame.bob,{},true));
        body.head(frame);
        for(int i=0;i<4;i++) body.limb(LegIK(pose,i),i);
        body.tail(solved.joint+bones::tail);
        return body;
    }
    void tail(const Vec* knots) {
        for(int k=0;k<6;k++) part[Tail+k]={knots[k+1],knots[k+2],tailRadius((k+.5f)/6),tailRadius((k+1.5f)/6)};
    }
};
} // namespace paw::npr
