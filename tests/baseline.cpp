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
                if(i==hz*13) check(std::cos(s.root.heading)<-.7f,"home");
                if(i==hz*18) check(s.depart==0 && s.grip==0,"resume");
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
        // Vary the view without allocating a fresh mesh for each sample.
        for(float angle:{0.f,pi/4,pi/2,pi,1.5f*pi}) {
            View view=Stage::camera(angle,scene);
            stage.compose(view,scene,surface);
            for(size_t j=0;j<stage.cat.vertices.size();j++) {
                Vec p=view.project(surface[j].p);
                float d=std::min({p.x,400-p.x,p.y,340-p.y,p.z,View::depth-p.z});
                check(d>12,"cat crossed the edge fade or depth limit");
                margin=std::min(margin,d);
            }
        }
    }
    std::printf("6000 views, smallest margin %.2f\n",margin);
}
int main() {
    intervals();
    recovery();
    schedule();
    framing();
}
