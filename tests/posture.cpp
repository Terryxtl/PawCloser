#include "../src/npr/rig.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static void compare(const Posture& a,const Posture& b) {
    for(auto k:{&Posture::reach,&Posture::hip,&Posture::chest,&Posture::head,
                &Posture::tail,&Posture::drive,&Posture::breath,&Posture::blink})
        check(std::abs(a.*k-b.*k)<.0001f,"pose timing");
    check(std::abs(a.distance-b.distance)<.0001,"travel timing");
    for(int i=0;i<4;i++){
        Vec d=a.paw[i]-b.paw[i];
        check(dot(d,d)<.000001f,"foot timing");
    }
}
static void geometry(const Mesh& mesh,const Surface& surface) {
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
        geometry(mesh,skin);
        int grounded=0;
        for(int i=0;i<4;i++){
            float floor=i<2?18.f:17.f;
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
            geometry(mesh,skin);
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
    std::puts("720 poses, 6 refresh rates, contacts, reversals and sleep passed");
}
