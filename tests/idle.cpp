#include "npr/stage.hpp"
#include "npr/workbench.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace paw::npr;
static void check(bool ok,const char* why) {
    if(!ok) {std::fprintf(stderr,"%s\n",why);std::exit(1);}
}
constexpr double tick=1./240;

// The seed alone decides the timing. Two seeds must not blink together.
static std::vector<int> blinks(uint32_t seed,int seconds,int& slow) {
    Idle idle(seed);
    std::vector<int> at;
    bool shut=false;
    int start=0;
    for(int i=0;i<seconds*240;i++) {
        idle.tick(false);
        bool now=idle.lids()>.5f;
        if(now && !shut) {at.push_back(i);start=i;}
        if(!now && shut) slow+=i-start>70;
        shut=now;
    }
    return at;
}
static void rhythm() {
    constexpr int seconds=600;
    int slow=0,other=0;
    auto a=blinks(7,seconds,slow);
    check(a==blinks(7,seconds,other),"blink replay");
    check(a!=blinks(8,seconds,other),"blinks ignore the seed");
    double sum=0,square=0;
    int pairs=0,longest=0,n=int(a.size())-1;
    for(int i=0;i<n;i++) {
        int gap=a[i+1]-a[i];
        pairs+=gap<240;longest=std::max(longest,gap);
        sum+=gap;square+=double(gap)*gap;
    }
    double mean=sum/n,spread=std::sqrt(square/n-mean*mean)/mean;
    std::printf("blink every %.2f s, spread %.2f, %d pairs, %d slow, longest wait %.1f s\n",
                mean/240,spread,pairs,slow,longest/240.);
    check(mean>2.5*240 && mean<7*240 && longest<10*240,"blink rate");
    check(spread>.25 && pairs>2 && slow>4,"metronomic blinks");

    // Breaths differ in length and depth, and a sigh comes now and then.
    Idle idle(7);
    float peak=-1,shallow=9,deep=-9,before=-1;
    int last=0,shortest=1<<30,slowest=0;
    for(int i=0;i<seconds*240;i++) {
        idle.tick(false);
        float b=idle.breath();
        check(std::abs(b-before)<.06f,"gasp");
        if(b>-1 && before<=-1) {
            if(last) {
                shortest=std::min(shortest,i-last);slowest=std::max(slowest,i-last);
                shallow=std::min(shallow,peak);deep=std::max(deep,peak);
            }
            last=i;peak=-1;
        }
        peak=std::max(peak,b);before=b;
    }
    check(shortest>1.5*240 && slowest<4*240 && slowest>shortest*1.3,"breath length");
    check(deep>shallow+1.5f,"no sigh");
}

// Shifting weight must never drag a planted paw or leave the frame. The cat
// also has to stay alive: no second may repeat the one before it.
static void still() {
    Workbench desk;
    desk.setLive(true);
    static const Stage stage;
    Surface out;
    // Leave the key the demo was holding.
    Scene first;
    for(int i=0;i<240;i++) first=desk.advance(tick);
    Vec planted[4];
    for(int i=0;i<4;i++) planted[i]=first.root.world(LegIK(first.pose,i).sole);
    auto before=first.pose,second=first.pose;
    float shift=0,turn=0;
    for(int i=1;i<=180*240;i++) {
        auto s=desk.advance(tick);
        auto& p=s.pose;
        for(int j=0;j<4;j++) {
            LegIK leg(p,j);
            Vec d=s.root.world(leg.sole)-planted[j];
            check(!leg.limited && dot(d,d)<1e-6f,"idle paw moved");
        }
        for(float d:{p.yaw-before.yaw,p.nod-before.nod,p.tilt-before.tilt,p.twist-before.twist,
                     p.bend-before.bend,(p.balance-before.balance)/60,(p.lean-before.lean)/60})
            check(std::abs(d)<.012f,"idle snap");
        shift=std::max(shift,std::abs(p.balance));turn=std::max(turn,std::abs(p.yaw));
        before=p;
        if(i%240) continue;
        float change=std::abs(p.yaw-second.yaw)+std::abs(p.nod-second.nod)+std::abs(p.breath-second.breath)+
                     std::abs(p.gazeX-second.gazeX)+std::abs(p.balance-second.balance)/20;
        check(change>.002f,"frozen second");
        second=p;
        if(i%(240*3)) continue;
        for(float angle:{0.f,pi/4,pi/2,pi,1.5f*pi}) {
            auto view=Stage::camera(angle,s);
            stage.compose(view,s,out);
            for(size_t v=0;v<stage.cat.vertices.size();v++) {
                auto q=view.project(out[v].p);
                check(std::min({q.x,400-q.x,q.y,340-q.y})>12,"idle framing");
            }
        }
    }
    check(shift>1 && turn>.05f,"statue");
}
static void rates() {
    std::vector<Posture> trace[4];
    constexpr int hz[]={30,60,144,240};
    for(int k=0;k<4;k++) {
        Workbench desk;
        desk.setLive(true);
        for(int i=1;i<=60*hz[k];i++) {
            auto s=desk.advance(1./hz[k]);
            if(i%hz[k]==0) trace[k].push_back(s.pose);
        }
    }
    // The clock carries at most one tick, so allow one tick of motion.
    for(int k=0;k<3;k++) for(size_t i=0;i<trace[3].size();i++) {
        auto& a=trace[k][i];
        auto& b=trace[3][i];
        for(float d:{a.yaw-b.yaw,a.nod-b.nod,a.tilt-b.tilt,a.twist-b.twist,(a.balance-b.balance)/60,
                     (a.breath-b.breath)/8,(a.blink-b.blink)/12,(a.ears[0]-b.ears[0])/12})
            check(std::abs(d)<.012f,"idle depends on the refresh rate");
    }
}
int main() {
    rhythm();
    still();
    rates();
}
