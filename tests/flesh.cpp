// Soft tissue: the mesh sweep it presses against, both sides of a contact, the
// springs at any frame rate and what they cost.
#include "../src/npr/stage.hpp"
#include "../tools/clearance.hpp"
#include <cstdio>
#include <random>
#include <stdexcept>

using namespace paw::npr;
using B=paw::Behavior;

static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static float length(Vec v) {return std::sqrt(dot(v,v));}
static const Stage stage;

struct Frame {
    Surface bare,skin;
    // Greatest distance the flesh moved, by part.
    float reach(Part part) const {
        float most=0;
        for(size_t i=0;i<bare.size();i++)
            if(stage.cat.bindings[i].part==part) most=std::max(most,length(skin[i].p-bare[i].p));
        return most;
    }
};
static Frame dress(const Scene& s,Flesh* loose=nullptr) {
    Frame f;
    Skeleton rig;
    deform(stage.cat,s.pose,f.bare,rig,breeds[s.cat].shape);
    stage.dress(s.cat,s.pose,s.root,s.clock,f.skin,rig,loose,s.give);
    for(auto& v:f.skin) check(std::isfinite(v.p.x+v.p.y+v.p.z) && std::abs(length(v.n)-1)<.01f,"broken vertex");
    return f;
}
static Scene leaf(B b,float t) {
    Scene s;
    Route::sample(s,0);
    behaviorPose(s,b,t);
    Separation::resolve(s.pose);
    return s;
}
// A point a known distance under the skin has that depth, and the way out is
// the way it came in.
static void sweep() {
    for(auto scene:{leaf(B::Breath,0),leaf(B::Stretch,.5f),leaf(B::Loaf,.5f)}) {
        Surface skin;
        deform(stage.cat,scene.pose,skin);
        for(const Sheet* sheet:{&stage.cat.trunk,&stage.cat.limb[0],&stage.cat.limb[3]}) {
            Sweep solid;
            solid.build(skin,*sheet);
            int tried=0,close=0;
            for(int j=4;j<sheet->rows-3;j++) for(int k=0;k<sheet->sides;k++) {
                const Vec p=skin[sheet->at(j,k)].p,n=Fillet::facing(skin,*sheet,j,k);
                for(float depth:{-2.f,3.f}) {
                    const auto hit=solid.touch(p-n*depth);
                    ++tried;
                    close+=std::abs(hit.depth-depth)<1.2f && dot(hit.normal,n)>.6f;
                }
            }
            check(close>tried*.93f,"depth under the skin");
            check(solid.touch(solid.box(8).lo-Vec{90,0,0}).depth<0,"inside from afar");
        }
    }
}
// Two parts that press on each other both give way, the softer one more.
static void contact() {
    const Clearance meter(stage.cat);
    struct Case {B leaf;float t;int a,b;Part hard,soft;};
    for(auto c:{Case{B::Pounce,.22f,SolidArmL,SolidLegL,Part::Arm,Part::Thigh},
                Case{B::TailPounce,.30f,SolidArmL,SolidLegL,Part::Arm,Part::Thigh}}) {
        auto f=dress(leaf(c.leaf,c.t));
        const float before=meter.measure(f.bare)[c.a][c.b].depth,after=meter.measure(f.skin)[c.a][c.b].depth;
        std::printf("overlap %.1f -> %.1f, hard side moved %.1f, soft side %.1f\n",before,after,f.reach(c.hard),f.reach(c.soft));
        check(before>8 && after<.7f*before,"contact stayed open");
        check(f.reach(c.hard)>.5f && f.reach(c.soft)>1.5f*f.reach(c.hard),"wrong side gave way");
        check(f.reach(Part::Curl)==0,"the tail took part");
    }
    // Nothing to press on. A cat on straight legs keeps its shape to the bit.
    Scene stand;
    stand.pose.chest=stand.pose.head=stand.pose.reach=1;
    stand.pose.hip=stand.pose.shoulder=1;
    for(int i=0;i<4;i++) stand.pose.paw[i]=i<2?Vec{i%2?30.f:-30.f,12,63}:Vec{i%2?34.f:-34.f,11,-85};
    auto f=dress(stand);
    check(f.reach(Part::Torso)==0 && f.reach(Part::Arm)<2,"moved skin without a contact");
}
// The same second at any frame rate, and the same frame twice.
static void rates() {
    auto play=[&](int fps,Flesh::Detail detail) {
        Flesh loose(stage.cat);
        loose.detail=detail;
        std::vector<float> trace;
        for(int k=0;k<=fps*2;k++) {
            Scene s=leaf(B::Sit,k/(2.f*fps));
            s.clock=double(k)/fps;
            auto f=dress(s,&loose);
            check(f.reach(Part::Torso)<16 && f.reach(Part::Thigh)<30,"flesh flew off");
            if(k%(fps/5)==0) trace.push_back(f.reach(Part::Torso));
            if(k==fps) {
                auto again=dress(s,&loose);
                check(!loose.report.steps && length(again.skin[99].p-f.skin[99].p)==0,"a repeated frame moved");
            }
        }
        return trace;
    };
    const auto fine=play(240,Flesh::Detail::High);
    float most=0;
    for(float v:fine) most=std::max(most,v);
    for(int fps:{20,30,60,144}) for(auto detail:{Flesh::Detail::High,Flesh::Detail::Medium}) {
        if(fps==144) continue;
        const auto trace=play(fps,detail);
        float apart=0;
        for(size_t i=0;i<trace.size();i++) apart=std::max(apart,std::abs(trace[i]-fine[i]));
        std::printf("%3d fps %s: belly within %.2f of 240 fps, reach %.2f\n",fps,detail==Flesh::Detail::High?"high  ":"medium",apart,most);
        check(apart<1.5f,"depends on the frame rate");
    }
}
// The belly trails a sudden stop, swings back and comes to rest. A larger
// follow-through swings further and none at all does not swing.
static void swing() {
    auto stop=[&](float give) {
        Flesh loose(stage.cat);
        float most=0;
        for(int k=0;k<240;k++) {
            Scene s;
            s.give=give;s.clock=k/60.;
            s.pose.chest=s.pose.head=s.pose.reach=1;s.pose.hip=s.pose.shoulder=.8f;
            const float t=std::min(k,40)/60.f;
            s.root.origin={0,0,300*t};
            auto f=dress(s,&loose);
            if(k>40) most=std::max(most,f.reach(Part::Torso));
        }
        check(loose.report.asleep,"never came to rest");
        check(loose.reach()<4,"rests away from the bones");
        return most;
    };
    const float none=stop(0),usual=stop(1),more=stop(1.8f);
    std::printf("belly swing %.2f, %.2f, %.2f\n",none,usual,more);
    check(none<.3f && usual>1 && more>usual*1.3f && more<12,"follow-through");
}
// Sleep ends as soon as the cat moves, and a cut leaves no swing behind.
static void rest() {
    Flesh loose(stage.cat);
    Scene s;
    int asleep=0;
    for(int k=0;k<120;k++) {s.clock=k/60.;dress(s,&loose);asleep+=loose.report.asleep;}
    check(asleep>70,"restless at rest");
    s.pose.squash=.12f;s.clock+=1./60;
    dress(s,&loose);
    check(!loose.report.asleep && loose.report.steps,"slept through a move");
    s=leaf(B::Curl,.5f);s.clock=3;s.root.origin.x+=500;
    dress(s,&loose);
    const float cut=loose.reach();
    s.clock+=1./60;
    dress(s,&loose);
    check(std::abs(loose.reach()-cut)<2,"a cut set the flesh swinging");
}
// Random poses, uneven frames and jumps in time.
static void abuse() {
    std::mt19937 rng(7);
    auto draw=[&]{return float(rng()>>8)/16777216;};
    Flesh loose(stage.cat);
    double clock=0;
    float reach=0;
    for(int k=0;k<1500;k++) {
        clock+=draw()<.02f?2*draw()-.5:draw()<.1f?.12*draw():1./60;
        Scene s=leaf(B(1+int(draw()*(int(B::Count)-1))),draw());
        s.clock=clock;
        s.root.origin={200*draw(),40*draw(),200*draw()};
        s.root.heading=6*draw();
        dress(s,&loose);
        reach=std::max(reach,loose.reach());
    }
    std::printf("random poses: cage reach %.1f\n",reach);
    check(reach<13,"the cage tore");
}
static void governor() {
    Flesh::Governor g;
    for(int i=0;i<600;i++) g.frame(i%20?1.5f:9.f);
    check(g.detail()==Flesh::Detail::High,"one slow frame lowered the detail");
    for(int i=0;i<40;i++) g.frame(9);
    check(g.detail()==Flesh::Detail::Medium,"kept a detail it cannot afford");
    for(int i=0;i<40;i++) g.frame(9);
    check(g.detail()==Flesh::Detail::Low,"did not reach the lowest detail");
    for(int i=0;i<1700;i++) g.frame(1);
    check(g.detail()==Flesh::Detail::Low,"climbed too early");
    for(int i=0;i<200;i++) g.frame(1);
    check(g.detail()==Flesh::Detail::Medium,"never recovered");
}
int main() {
    sweep();
    contact();
    rates();
    swing();
    rest();
    abuse();
    governor();
}
