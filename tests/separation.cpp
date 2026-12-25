// Unit and continuity checks of the contact proxies and the bone-level solver.
#include "../src/npr/workbench.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;
using P=Proxies;

static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static float length(Vec v) {return std::sqrt(dot(v,v));}

static void primitives() {
    // Round and elliptical sections, tapered ends and both caps.
    Proxy round{{0,0,0},{0,40,0},10,6};
    auto side=touch(round,{9,0,0},0);
    check(std::abs(side.depth-1)<.01f && side.normal.x>.99f,"round section");
    check(std::abs(touch(round,{0,50,0},0).depth+4)<.01f,"far cap");
    check(std::abs(touch(round,{0,50,0},5).depth-1)<.01f,"ball radius");
    Proxy oval{{0,0,-20},{0,0,20},10,10,{1,0,0},1.5f};
    check(std::abs(touch(oval,{15,0,0},0).depth)<.01f && std::abs(touch(oval,{0,10,0},0).depth)<.01f,"elliptical section");
    // The foot of a contact is continuous and never exceeds the depth.
    check(press(-3)==0 && press(5)==5 && std::abs(press(2.999f)-2.999f)<.01f,"contact foot");
    for(float d=-4;d<4;d+=.1f) check(press(d+.1f)>=press(d) && press(d)>=d,"contact foot order");
}
// The mirrored cat gives the mirrored answer.
static Posture mirrored(Posture p) {
    mirror(p);
    return p;
}
static void symmetry() {
    Scene s;
    Route::sample(s,2.3f);
    auto a=s.pose,b=mirrored(s.pose);
    Separation::resolve(a);Separation::resolve(b);
    b=mirrored(b);
    for(int i=0;i<4;i++) check(length(a.paw[i]-b.paw[i])<.02f,"one-sided paw");
    for(int i=0;i<4;i++) check(std::abs(std::abs(a.articulation[i].swivel)-std::abs(b.articulation[i].swivel))<.002f,"one-sided joint");
}
// The solver bends joints. It must not stretch a bone, slide a planted paw,
// lead a working paw off its key or run past its own limits.
static void limits() {
    float turn=0,shift=0,head=0;
    auto inspect=[&](Posture before,const std::array<bool,4>& working) {
        auto after=before;
        Separation::resolve(after,working);
        for(int i=0;i<4;i++) {
            const Vec moved=after.paw[i]-before.paw[i];
            const bool planted=clearance(before,i)-before.articulation[i].support<=1;
            if(planted || working[i]) check(length(moved)<.001f,"a planted or working paw moved");
            check(clearance(after,i)>=0,"paw below the floor");
            turn=std::max(turn,std::abs(after.articulation[i].swivel-before.articulation[i].swivel));
            shift=std::max(shift,length(moved));
            LegIK ik(after,i);
            auto bones=i<2?forelimb:hindlimb;
            check(std::abs(length(ik.root-ik.bend)-bones.upper)<.001f &&
                  std::abs(length(ik.bend-(i<2?ik.wrist:ik.lower))-bones.lower)<.001f,"a bone changed length");
            check(ik.bend.y>0,"a joint went through the floor");
        }
        head=std::max(head,length(after.neck-before.neck));
    };
    for(int leaf=1;leaf<int(paw::Behavior::Count);leaf++) for(int k=0;k<=60;k++) {
        Scene s;
        Route::sample(s,0);
        behaviorPose(s,paw::Behavior(leaf),k/60.f);
        inspect(s.pose,{});
        inspect(s.pose,{true,false,false,false});
    }
    for(int k=0;k<400;k++) {Scene s;Route::sample(s,k*Route::count/400.f,k%2);inspect(s.pose,{});}
    std::printf("largest swivel %.3f rad, paw shift %.1f, head shift %.1f\n",turn,shift,head);
    check(turn<=Separation::maxTurn+.001f && shift<=Separation::maxPaw+.01f && head<=Separation::maxHead+.01f,"ran past its limits");
}
// Seated paws rest in the lap and a head rests on its neck. Such neighbours are
// filtered, so an ordinary pose is left alone.
static void filter() {
    Posture rest;
    auto p=rest;
    Separation::resolve(p);
    for(int i=0;i<4;i++) check(length(p.paw[i]-rest.paw[i])<.001f && std::abs(p.articulation[i].swivel)<.12f,"moved a cat at rest");
    check(length(p.neck-rest.neck)<1,"pushed the head off its neck");
}
// Contacts come and go inside a stride. Nothing may jump from tick to tick.
static void continuity() {
    Workbench desk;
    desk.setLive(true);
    float sole=0,joint=0,root=0;
    Scene before=desk.advance(.5);
    for(int tick=0;tick<240*16;tick++) {
        if(tick==60) desk.beckon({});
        if(tick==240*8) desk.retreat();
        auto s=desk.advance(1./240);
        // A jump moves the whole cat faster than any step.
        if(desk.aloft()) {before=s;continue;}
        for(int i=0;i<4;i++) {
            LegIK a(before.pose,i),b(s.pose,i);
            auto gap=[&](Vec u,Vec v) {return length(before.root.world(u)-s.root.world(v));};
            sole=std::max(sole,gap(a.sole,b.sole));
            joint=std::max(joint,gap(a.bend,b.bend));
            root=std::max(root,gap(a.root,b.root));
        }
        before=s;
    }
    std::printf("per tick: sole %.2f joint %.2f root %.2f\n",sole,joint,root);
    // The fastest authored swing travels four units in one tick.
    check(sole<5 && joint<4.5f && root<2.5f,"the solver jumped");
}
int main() {
    primitives();
    symmetry();
    limits();
    filter();
    continuity();
}
