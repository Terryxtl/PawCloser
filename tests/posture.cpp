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
    check(std::abs(a.phase-b.phase)<.0001f,"stride timing");
    check(std::abs(a.distance-b.distance)<.0001,"travel timing");
    for(int i=0;i<4;i++){
        Vec d=a.paw[i]-b.paw[i];
        check(dot(d,d)<.000001f,"foot timing");
        auto& x=a.articulation[i];
        auto& y=b.articulation[i];
        for(auto k:{&PawControl::pitch,&PawControl::yaw,&PawControl::roll,&PawControl::hock})
            check(std::abs(x.*k-y.*k)<.0001f,"paw rotation timing");
        for(int j=0;j<4;j++)
            for(auto k:{&ToeControl::curl,&ToeControl::splay})
                check(std::abs(x.toe[j].*k-y.toe[j].*k)<.0001f,"toe timing");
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
            // A forearm resting on the floor folds at the wrist, which is slimmer
            // than the round paw. A crouched stifle settles on the instep, which
            // leaves a crease between them.
            const float fold=bind.part==Part::Arm?.22f:pose.hip>.35f?.4f:-.45f;
            check(std::min({dot(a.n,b.n),dot(b.n,c.n),dot(c.n,a.n)})>fold,"sharp wrist crease");
        }
    }
}
static void silhouette(const Mesh& mesh,const Surface& skin,int frame) {
    // Measure the posed mesh rather than the input control points.
    float halfHip=0,widest=0,halfNeck=0,waist=0,chest=0,belly=500,flank=500,rump=0,back=0;
    for(size_t i=0;i<skin.size();i++) {
        auto part=mesh.bindings[i].part;
        Vec v=skin[i].p;
        // The folded thighs form the haunches of a seated cat.
        if((part==Part::Torso || part==Part::Thigh) && std::abs(v.x)>halfHip) {halfHip=std::abs(v.x);widest=v.y;}
        if(part!=Part::Torso) continue;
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
        // The seated body is a low pear. Its widest section sits in
        // the lower half, below the folded elbows.
        check(halfHip>=78 && halfHip<=89 && widest<80 && halfNeck>40 && halfNeck<halfHip*.75f,
              "seated shoulders must taper into the neck");
        return;
    }
    // Includes up to two units of skin drawn towards the shoulders.
    if(frame==390) check(chest>54 && chest<61,"crawl chest width");
    else check(chest>54,"resting chest too narrow");
    check(waist<chest*.9f && flank>belly+7 && rump>back+5,
          "lost waist, flank tuck or back curve");
    if(frame==180) check(belly<8,"prone body floats");
    if(frame==390) check(belly>40 && belly<57,"crawl height");
    if(frame==570) check(belly>85 && belly<101,"standing legs obscured");
}
// The same cat has to look equally heavy in every pose. The folded trunk is
// shorter and overlaps the haunches, so it may hold somewhat more.
static double bulk(const Mesh& mesh,const Surface& skin) {
    double sum=0;
    for(size_t i=0;i<mesh.indices.size();i+=3) {
        const auto a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
        if(mesh.bindings[a].part==Part::Torso) sum+=dot(skin[a].p,cross(skin[b].p,skin[c].p))/6;
    }
    return std::abs(sum);
}
static void timing(const Posture& p,int frame) {
    if(frame==78) check(p.nod>.08f && p.chest<.05f,"head must lead the descent");
    if(frame==102) check(p.tail.front().unfold>p.tail.back().unfold+.25f,
                         "tail tip follows the base too closely");
    if(frame==264) check(p.shoulder>p.hip+.16f,"chest must rise before the hips");
    if(frame==624) check(p.hip+.12f<p.shoulder,"forelegs should brace during sitting");
    Skeleton rig;
    TailBend tail(p,rig);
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
                if(dot(d,d)<15*15) continue;
                // Level sections let a vertex slide along a nearly flat limb.
                // The skin itself must not leave its previous surface.
                auto b=mesh.bindings[j];
                float nearest=1000;
                if(b.part==Part::Arm || b.part==Part::Thigh) for(size_t k=0;k<before.size();k++) {
                    if(mesh.bindings[k].part!=b.part || mesh.bindings[k].side!=b.side) continue;
                    auto e=after[j].p-before[k].p;
                    nearest=std::min(nearest,dot(e,e));
                }
                check(nearest<15*15,"jump during transition");
            }
            std::swap(before,after);
        }
    }
}
constexpr double tick=1./240;
static void reachSegment(Animator& sim,Segment kind,Action destination) {
    for(int i=0;i<600;i++) {
        sim.advance(tick);
        if(sim.currentSegment()==kind && sim.playing()==destination && !sim.completed()) return;
    }
    throw std::runtime_error("segment never started");
}
static void contact(const Posture& a,const Posture& b,bool all) {
    int support=0;
    for(int i=0;i<4;i++) {
        float floor=i<2?12.f:11.f;
        Vec d=b.paw[i]-a.paw[i];
        check(dot(d,d)<16,"foot jumped between physics ticks");
        if(b.paw[i].y!=floor) continue;
        ++support;
        if(a.paw[i].y==floor)
            check(std::abs(d.z+b.distance-a.distance)<.001 && d.x==0,"support foot slid");
    }
    check(support>=(all?4:2),"missing ground contact");
}
// Start just after the first tick. Compare every sample through completion
// against a copy that never receives the interruption.
static int interrupt(Animator start,Action next,Segment successor) {
    auto kind=start.currentSegment();
    auto original=start.playing();
    Animator uninterrupted=start;
    int remaining=0,worst=0;
    while(!uninterrupted.completed() && remaining<320) {
        uninterrupted.advance(tick);
        ++remaining;
    }
    check(uninterrupted.completed() && remaining>1,"no natural completion");
    if(kind==Segment::Transition) check(remaining>=299 && remaining<=311,"weight shift duration");
    if(kind==Segment::Brake) check(remaining==47,"braking duration");
    for(int when:{0,remaining/2,remaining-1}) {
        Animator sim=start;
        for(int i=0;i<when;i++) sim.advance(tick);
        Animator control=sim;
        auto last=sim.advance(0);
        sim.select(next);
        check(sim.target()==next && !sim.cycling(),"pending choice not acknowledged");
        compare(last,sim.advance(0));
        for(int i=when;i<remaining;i++) {
            auto p=sim.advance(tick);
            compare(p,control.advance(tick));
            contact(last,p,kind==Segment::Brake);
            check(sim.playing()==original && sim.currentSegment()==kind,"segment preempted");
            check(sim.completed()==(i+1==remaining),"completion out of order");
            last=p;
        }
        auto end=sim.advance(tick); // Render interpolation trails physics by one tick.
        contact(last,end,true);
        check(!sim.completed() && sim.currentSegment()==successor,"wrong successor");
        if(kind==Segment::Transition) {
            float height=original==Action::Stand?1.f:original==Action::Crawl?.48f:0.f;
            check(std::abs(end.hip-height)<.001f && std::abs(end.shoulder-height)<.001f &&
                  std::abs(end.head-(original==Action::Sit?0.f:1.f))<.005f,"incomplete pose");
        }
        int waited=remaining-when+1;
        if(successor==Segment::Brake) {
            check(sim.playing()==Action::Crawl,"changed pose before braking");
            while(!sim.completed() && waited<340) {
                auto p=sim.advance(tick);
                contact(end,p,true);
                check(p.drive<=end.drive && sim.currentSegment()==Segment::Brake,"stop cut short");
                end=p;
                ++waited;
            }
            check(sim.completed() && sim.advance(tick).drive==0,"did not stop");
            ++waited;
        }
        check(sim.playing()==next && waited<=320,"request lost or delayed");
        worst=std::max(worst,waited);
    }
    return worst;
}
static void scheduling() {
    constexpr Action choices[]={Action::Sit,Action::Lie,Action::Crawl,Action::Stand};
    int worst=0;
    for(auto from:choices) for(auto to:choices) {
        if(from==to) continue;
        Animator sim;
        sim.select(from);
        for(int i=0;i<720;i++) sim.advance(tick);
        sim.select(to);
        reachSegment(sim,Segment::Transition,to);
        worst=std::max(worst,interrupt(sim,from,Segment::Transition));
    }
    Animator demo;
    reachSegment(demo,Segment::Transition,Action::Lie);
    worst=std::max(worst,interrupt(demo,Action::Stand,Segment::Transition));
    // The menu can change its mind even on the completion tick.
    for(int i=0;i<320 && !demo.completed();i++) demo.advance(tick);
    check(demo.completed(),"demo descent never completed");
    demo.select(Action::Stand);
    demo.select(Action::Lie);
    demo.advance(tick);
    check(demo.currentSegment()==Segment::Hold && demo.playing()==Action::Lie,
          "reselecting the destination should not replay the transition");

    Animator walk;
    walk.select(Action::Crawl);
    reachSegment(walk,Segment::Stride,Action::Crawl);
    worst=std::max(worst,interrupt(walk,Action::Stand,Segment::Brake));
    for(int i=0;i<300 && !walk.completed();i++) walk.advance(tick);
    check(walk.completed(),"first stride never finished");
    walk.advance(tick);
    worst=std::max(worst,interrupt(walk,Action::Lie,Segment::Brake));
    walk.select(Action::Sit);
    reachSegment(walk,Segment::Brake,Action::Crawl);
    worst=std::max(worst,interrupt(walk,Action::Crawl,Segment::Stride));
    worst=std::max(worst,interrupt(walk,Action::Lie,Segment::Transition));
    std::printf("Worst sampled request to new posture start: %d ticks (%.1f ms)\n",worst,worst*1000*tick);

    for(int hz:{30,60,120,144,165,240}) {
        Animator sim,ref;
        for(auto* a:{&sim,&ref}) a->select(Action::Lie);
        for(int second=0;second<8;second++) {
            for(auto* a:{&sim,&ref}) {
                if(second==1) {
                    a->select(Action::Stand);
                    a->cycle();
                    a->select(Action::Crawl);
                    check(a->playing()==Action::Lie && a->target()==Action::Crawl,"lost latest intent");
                }
                if(second==3) a->cycle();
                if(second==4) check(a->playing()==Action::Sit,"demo skipped return to sit");
                if(second==5) check(a->playing()==Action::Sit,"demo clock started too early");
                if(second==7) check(a->playing()==Action::Lie,"demo failed to restart");
            }
            for(int i=0;i<hz;i++) sim.advance(1./hz);
            for(int i=0;i<240;i++) ref.advance(tick);
            compare(sim.advance(0),ref.advance(0));
            check(sim.currentSegment()==ref.currentSegment() && sim.playing()==ref.playing(),
                  "refresh-dependent scheduling");
            if(second==1) check(sim.playing()==Action::Crawl,"superseded choice executed");
        }
    }
}
int main(){
    scheduling();
    Mesh mesh=Sculpt{}.build();
    check(mesh.vertices.size()==mesh.bindings.size(),"missing binding");
    check(mesh.indices.size()/3<=15000,"triangle budget");
    Animator demo;
    Surface skin;
    double seatedBulk=0;
    Posture last{};
    int steps[4]{};
    for(int f=1;f<=720;f++){
        auto p=demo.advance(1./60);
        deform(mesh,p,skin);
        geometry(mesh,skin,p);
        timing(p,f);
        if(f==1 || f==180 || f==390 || f==570) silhouette(mesh,skin,f);
        if(f==1) seatedBulk=bulk(mesh,skin);
        if(f==180 || f==390 || f==570) {
            const double share=bulk(mesh,skin)/seatedBulk;
            check(share>.72 && share<1,"trunk volume changes with the pose");
        }
        int grounded=0;
        for(int i=0;i<4;i++){
            float floor=i<2?12.f:11.f;
            Vec foot=p.paw[i],old=last.paw[i],d=foot-old;
            if(p.drive>.8f) check(std::abs(foot.x)<=21,"wide crawl track");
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
    // Inspect deformed geometry under a burst of changing requests.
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
