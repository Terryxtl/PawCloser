#include "../src/npr/rig.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static void compare(const Posture& a,const Posture& b) {
    for(auto k:{&Posture::reach,&Posture::hip,&Posture::chest,&Posture::head,
                &Posture::shoulder,&Posture::lean,&Posture::nod,&Posture::balance,
                &Posture::drive,&Posture::breath,&Posture::blink})
        check(std::abs(a.*k-b.*k)<.0001f,"pose timing");
    for(size_t i=0;i<a.tail.size();i++)
        for(auto k:{&TailJoint::unfold,&TailJoint::lift,&TailJoint::sweep,&TailJoint::curl})
            check(std::abs(a.tail[i].*k-b.tail[i].*k)<.0001f,"tail timing");
    check(std::abs(a.distance-b.distance)<.0001,"travel timing");
    for(int i=0;i<4;i++){
        Vec d=a.paw[i]-b.paw[i];
        check(dot(d,d)<.000001f,"foot timing");
    }
}
static void geometry(const Mesh& mesh,const Surface& surface,const Posture& pose) {
    // Check the actual sole poles, including the moving foot during a swing.
    int soles[4]{};
    for(size_t i=0;i<mesh.bindings.size();i++) {
        auto b=mesh.bindings[i];
        if(b.ring!=0 || (b.part!=Part::Arm && b.part!=Part::Thigh)) continue;
        int foot=(b.part==Part::Arm?0:2)+b.side;
        Vec d=surface[i].p-pose.paw[foot]+Vec{0,foot<2?12.f:11.f,0};
        check(dot(d,d)<.00001f,"sole detached from foot target");
        ++soles[foot];
    }
    for(int count:soles) check(count==1,"expected one sole per leg");
    for(auto& v:surface) {
        check(std::abs(dot(v.n,v.n)-1)<.0001f,"invalid normal");
        float r=std::sqrt(v.p.x*v.p.x+v.p.z*v.p.z);
        check(v.p.y>=-.001f,"floor penetration");
        // Extremes over every possible turntable angle at the default elevation.
        check(r<198 && std::abs(v.p.y-150)*std::cos(.115f)+r*std::sin(.115f)<168,
              "turntable clip");
    }
    for(size_t i=0;i<mesh.indices.size();i+=3) {
        auto a=surface[mesh.indices[i]],b=surface[mesh.indices[i+1]],c=surface[mesh.indices[i+2]];
        check(dot(cross(b.p-a.p,c.p-a.p),a.n+b.n+c.n)>0,"folded skin");
        auto bind=mesh.bindings[mesh.indices[i]];
        if((bind.part==Part::Arm || bind.part==Part::Thigh) && std::abs(bind.ring-wrist)<=1) {
            // Adjacent normals across the wrist must stay within 60 degrees.
            check(std::min({dot(a.n,b.n),dot(b.n,c.n),dot(c.n,a.n)})>.5f,"sharp wrist crease");
        }
    }
}
static void silhouette(const Mesh& mesh,const Surface& skin,int frame) {
    // Measure the posed mesh rather than the input control points.
    float halfHip=0,halfNeck=0,waist=0,chest=0,belly=500,flank=500,rump=0,back=0;
    for(size_t i=0;i<skin.size();i++) {
        if(mesh.bindings[i].part!=Part::Torso) continue;
        Vec v=skin[i].p;
        halfHip=std::max(halfHip,std::abs(v.x));
        if(v.y>165 && v.y<180) halfNeck=std::max(halfNeck,std::abs(v.x));
        if(v.z>25 && v.z<55) {
            chest=std::max(chest,std::abs(v.x));
            belly=std::min(belly,v.y);
        }
        if(v.z> -40 && v.z< -23) {
            waist=std::max(waist,std::abs(v.x));
            flank=std::min(flank,v.y);
        }
        if(v.z< -50) rump=std::max(rump,v.y);
        if(std::abs(v.z)<20) back=std::max(back,v.y);
    }
    if(frame==1) {
        check(halfHip>=70 && halfHip<=81 && halfNeck>40 && halfNeck<halfHip*.75f,
              "seated shoulders must taper into the neck");
        return;
    }
    check(chest>44 && waist<chest*.9f && flank>belly+7 && rump>back+5,
          "lost waist, flank tuck or back curve");
    if(frame==180) check(belly<8,"prone body floats");
    if(frame==390) check(belly>40 && belly<57,"crawl height");
    if(frame==570) check(belly>85 && belly<101,"standing legs obscured");
}
static void timing(const Posture& p,int frame) {
    if(frame==78) check(p.nod>.08f && p.chest<.05f,"head must lead the descent");
    if(frame==102) check(p.tail.front().unfold>p.tail.back().unfold+.25f,
                         "tail tip follows the base too closely");
    if(frame==264) check(p.shoulder>p.hip+.16f,"chest must rise before the hips");
    if(frame==624) check(p.hip+.12f<p.shoulder,"forelegs should brace during sitting");
    TailBend tail(p);
    float length=0;
    for(int i=1;i<=tailRows;i++){
        Vec d=tail.rows[i].center-tail.rows[i-1].center;
        length+=std::sqrt(dot(d,d));
    }
    check(length>140 && length<165,"tail stretched or collapsed");
}
static void transitions(const Mesh& mesh) {
    constexpr Action choices[]={Action::Sit,Action::Lie,Action::Crawl,Action::Stand};
    Surface before,after;
    for(auto from:choices) for(auto to:choices) {
        if(from==to) continue;
        Animator sim;
        sim.select(from);
        for(int i=0;i<180;i++) sim.advance(1./60);
        deform(mesh,sim.advance(0),before);
        sim.select(to);
        for(int i=0;i<120;i++){
            auto pose=sim.advance(1./60);
            deform(mesh,pose,after);
            geometry(mesh,after,pose);
            for(size_t j=0;j<after.size();j++) {
                auto d=after[j].p-before[j].p;
                check(dot(d,d)<15*15,"jump during transition");
            }
            std::swap(before,after);
        }
    }
}
int main(){
    Mesh mesh=Sculpt{}.build();
    check(mesh.vertices.size()==mesh.bindings.size(),"missing binding");
    check(mesh.indices.size()/3<=15000,"triangle budget");
    Animator demo;
    Surface skin;
    Posture last{};
    int steps[4]{};
    for(int f=1;f<=720;f++){
        auto p=demo.advance(1./60);
        deform(mesh,p,skin);
        geometry(mesh,skin,p);
        timing(p,f);
        if(f==1 || f==180 || f==390 || f==570) silhouette(mesh,skin,f);
        int grounded=0;
        for(int i=0;i<4;i++){
            float floor=i<2?12.f:11.f;
            Vec foot=p.paw[i],old=last.paw[i],d=foot-old;
            if(foot.y==floor) {
                ++grounded;
                if(old.y==floor) check(std::abs(d.z+p.distance-last.distance)<.001 && d.x==0,"foot slip");
                else if(p.drive>.8f) ++steps[i];
            }
            check(dot(d,d)<145,"foot jump");
        }
        check(grounded>=2,"insufficient support");
        if(f==180) check(p.head>.99f && p.hip<.01f && p.paw[0].z>120,"not prone");
        if(f==390) check(p.drive>.99f && p.hip>.4f && p.hip<.6f,"not crawling");
        if(f==570) check(p.hip>.99f && p.chest>.99f,"not standing");
        last=p;
    }
    check(last.distance>210 && last.head<.01f,"incomplete cycle");
    for(int n:steps) check(n>=2,"missing stride");
    for(int hz:{30,60,120,144,165,240}) {
        Animator ref,sim;
        for(int second=0;second<12;second++){
            for(int i=0;i<hz;i++) sim.advance(1./hz);
            for(int i=0;i<240;i++) ref.advance(1./240);
            compare(sim.advance(0),ref.advance(0));
        }
    }
    transitions(mesh);
    // Interrupt a swing, reverse during the stop and interrupt the rise.
    Animator sim;
    for(auto action:{Action::Crawl,Action::Lie,Action::Crawl,Action::Stand,Action::Sit,Action::Lie}){
        auto before=sim.advance(0);
        sim.select(action);
        compare(before,sim.advance(0));
        int frames=action==Action::Crawl?130:14;
        for(int i=0;i<frames;i++){
            auto p=sim.advance(1./60);
            deform(mesh,p,skin);
            geometry(mesh,skin,p);
        }
    }
    for(auto a:{Action::Lie,Action::Stand,Action::Sit}){
        sim.select(a);
        for(int i=0;i<240 && sim.active();i++) sim.advance(1./60);
        check(!sim.active(),"held pose did not sleep");
    }
    sim.cycle();
    check(sim.cycling() && sim.active(),"cycle did not wake");
    Animator clamped;
    sim=Animator{};
    compare(sim.advance(5),clamped.advance(.1));
    std::puts("720 poses, 12 transitions, 6 refresh rates, tail lag, contacts, reversals and sleep passed");
}
