#include "../src/baseline.hpp"
#include "../src/npr/stage.hpp"
#include "../src/npr/study.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;
static void check(bool ok,const char* what) {
    if(!ok) throw std::runtime_error(what);
}
static void intervals() {
    using paw::Baseline;
    check(Baseline::meetsTiming({16,18,35,.99}),"inclusive p95");
    check(!Baseline::meetsTiming({16,18,35,1}),"exclusive slow percentage");
    check(!Baseline::meetsTiming({16,18.01,20,0}),"p95 above target");
    check(!Baseline::meetsTiming({}),"empty baseline");
    Baseline run;
    for(int i=0;i<3;i++) {
        double t=1000.+i*700000.;
        check(!run.present(t) && !run.present(t+59999),"early start");
        check(!run.present(t+60000) && run.metrics.intervals.empty(),"warm-up leaked");
        for(int j=1;j<36000;j++) check(!run.present(t+60000+j*1000./60),"early finish");
        check(run.present(t+660050) && run.completed==i+1,"round not completed");
        check(run.metrics.intervals.size()==36000 && run.summary.p95<17 &&
              run.summary.p99>16 && std::abs(run.summary.slowPercent-100./36000)<1.e-8,
              "incorrect distribution");
    }
    check(run.timingPassed,"timing target");
    check(!run.present(3000000) && !run.metrics.recording,"extra round");
}
static void recovery() {
    using Probe=paw::RecoveryProbe;
    using Step=Probe::Step;
    Probe r;
    for(int i=0;i<1000;i++) check(r.present(123+i*20)==Step::Running,"premature probe");
    check(r.present(20123)==Step::Reconnect && !r.recovered,"expected device loss");
    check(r.present(30123)==Step::Reconnect,"did not wait for successful rebind");
    check(r.metrics.intervals.size()==1000 && r.metrics.finish().p95==20,"first leg");
    r.reconnected(40123);
    check(r.recovered && r.metrics.intervals.empty(),"stale intervals");
    for(int i=1;i<1250;i++) check(r.present(40123+i*16)==Step::Running,"early exit on recovery");
    check(r.present(60123)==Step::Done && r.metrics.intervals.size()==1250,"second leg");
    auto summary=r.metrics.finish();
    check(summary.p95==16 && summary.slowPercent==0,"device rebuild time leaked");
    check(r.present(61000)==Step::Done,"extra retry");
}
static void schedule() {
    for(int hz:{30,60,120,144,165,240}) {
        Study study;
        for(int cycle=0;cycle<2;cycle++) {
            for(int i=1;i<=20*hz;i++) {
                Scene s=study.advance(1./hz);
                if(i==hz*18/10) check(s.grip==1,"no mouse");
                if(i==hz*6) check(s.depart==1 && s.close==0,"approach");
                if(i==hz*9) check(s.close==1,"ledge");
                if(i==hz*23/2) check(!s.perched && std::cos(s.root.heading)<-.7f,"home");
                // Long strides bring the cat back to the keys in eight and a half seconds.
                if(i==hz*37/2) check(s.depart==0 && s.grip==0,"resume");
            }
        }
    }
}
static void framing() {
    Stage stage;
    Surface surface;
    Study study;
    float margin=100;
    for(int i=1;i<=1200;i++) {
        Scene scene=study.advance(1./60);
        // A jump leaves through the bar, and only the front view follows it.
        const bool jump=scene.perched || scene.root.origin.y<0;
        if(Visit::unseen(scene,Visit::usual)) continue;
        // Vary the view without allocating a fresh mesh for each sample.
        for(float angle:{0.f,pi/4,pi/2,pi,1.5f*pi}) {
            if(jump && angle) continue;
            View view=Stage::camera(angle,scene);
            stage.compose(view,scene,surface);
            float bar=1000;
            for(size_t j=stage.cat.vertices.size();jump && j<surface.size();j++)
                if(stage.batch.vertices[j].v==Stage::Hold) bar=std::min(bar,view.project(surface[j].p).y);
            for(size_t j=0;j<stage.cat.vertices.size();j++) {
                Vec p=view.project(surface[j].p);
                if(p.y>bar) continue;
                float d=std::min({p.x,400-p.x,p.y,340-p.y,p.z,View::depth-p.z});
                check(d>12,"cat crossed the edge fade or depth limit");
                margin=std::min(margin,d);
            }
        }
    }
    std::printf("smallest margin %.2f\n",margin);
}
// The window keeps every column that is drawn, and little else at the desk.
static void footprint() {
    Stage stage;
    Surface surface,guest;
    auto run=[&](Workbench& desk,Footprint& print,int frames,bool layered=true) {
        Extent held=Extent::whole();
        for(int i=0;i<frames;i++) {
            auto scene=desk.advance(1./60);
            Shot shot;
            if(layered && desk.away()) {shot.layer=Shot::Desk;shot.empty=true;}
            View view=Stage::camera(0,scene,shot);
            Shadows second(view,{});
            auto shadows=stage.compose(view,scene,surface,&guest,&second,nullptr,nullptr,shot);
            held=print.follow(stage.extent(view,scene,surface,guest,shadows,shot));
            auto inside=[&](Vec p) {
                float x=view.project(p).x;
                return x<=0 || x>=Extent::full || (x>=held.left && x<=held.right);
            };
            if(!shot.empty) for(size_t j=0;j<stage.cat.vertices.size();j++) check(inside(surface[j].p),"cat cut off");
            if(scene.guest.cat>=0) for(auto& v:guest) check(inside(v.p),"newcomer cut off");
        }
        return held;
    };
    Workbench desk;
    Footprint print;
    desk.setLive(true);
    auto seated=run(desk,print,240);
    std::printf("window keeps %.0f to %.0f\n",seated.left,seated.right);
    check(seated.right-seated.left<=290,"wide at the desk");
    desk.beckon({});
    auto empty=run(desk,print,420);
    check(desk.away() && empty.right-empty.left<=220,"wide without the cat");
    desk.retreat();
    run(desk,print,900);
    check(!desk.away(),"not home");
    desk.relieve(3);
    auto pair=run(desk,print,240);
    check(desk.changing() && pair.right-pair.left>seated.right-seated.left,"no room for two");
    for(int i=0;i<30 && desk.changing();i++) run(desk,print,60);
    auto after=run(desk,print,120);
    check(after.right-after.left<=290,"did not narrow again");
}
int main() {
    intervals();
    recovery();
    schedule();
    framing();
    footprint();
}
