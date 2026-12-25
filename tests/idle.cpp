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
    int frozen=0;
    float widest=0,lowest=0,smile=0;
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
        frozen+=std::max({std::abs(p.yaw-before.yaw),std::abs(p.nod-before.nod),std::abs(p.tilt-before.tilt)})<.004f/240 &&
                std::abs(p.gazeX-before.gazeX)<.01f/240;
        widest=std::max(widest,p.eyes.wide);lowest=std::min(lowest,p.eyes.wide);smile=std::max(smile,p.eyes.smile);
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
    std::printf("head and eyes at a dead stop %.1f%% of the time\n",frozen/(1.8*240));
    check(shift>1 && turn>.05f && frozen<.15*180*240,"statue");
    check(widest>.4f && lowest<-.2f && smile>.3f,"lids without a mood");
}
// The seated tail has to swing where it shows from the front, start at the root
// and reach the tip last, without a jerk between two ticks.
static void tail() {
    Workbench desk;
    desk.setLive(true);
    desk.holdTail(TailLife::Loose);
    static const Stage stage;
    Surface skin;
    constexpr int seconds=120,fps=60;
    std::vector<float> near,end; // link 1 takes no part in the twitches
    Vec low{1e9f,1e9f,1e9f},high{-1e9f,-1e9f,-1e9f};
    float jerk=0,root=0,first=0;
    auto before=desk.advance(1).pose;
    for(int i=0;i<seconds*240;i++) {
        auto s=desk.advance(tick);
        for(int j=0;j<6;j++) for(auto k:{&TailJoint::sweep,&TailJoint::curl})
            jerk=std::max(jerk,std::abs(s.pose.tail[j].*k-before.tail[j].*k));
        before=s.pose;
        if(i%(240/fps)) continue;
        near.push_back(s.pose.tail[1].curl);end.push_back(s.pose.tail[5].curl);
        Skeleton rig;
        deform(stage.cat,s.pose,skin,rig);
        Vec tip=rig.joint[bones::tail+7],base=rig.joint[bones::tail+2];
        low={std::min(low.x,tip.x),std::min(low.y,tip.y),std::min(low.z,tip.z)};
        high={std::max(high.x,tip.x),std::max(high.y,tip.y),std::max(high.z,tip.z)};
        if(!i) first=base.x;
        root=std::max(root,std::abs(base.x-first));
    }
    // The delay that lines the tip up with the first links.
    int lag=0;
    double best=-1e9;
    for(int d=-120;d<=120;d++) {
        double sum=0;
        for(int i=121;i+120<int(end.size());i++) sum+=(near[i]-near[i-1])*(end[i+d]-end[i+d-1]);
        if(sum>best) {best=sum;lag=d;}
    }
    std::printf("tail tip moves %.0f across, %.0f up, %.0f deep, %.2f s behind the root, %.4f rad per tick\n",
                high.x-low.x,high.y-low.y,high.z-low.z,lag/double(fps),jerk);
    check(high.x-low.x>50 && high.y-low.y>15,"stiff tail");
    check(root<20,"the root of the tail wanders");
    check(lag>10 && lag<110,"the tail tip does not trail");
    check(jerk<.05f,"tail snap");
}
// Down lies on the floor beside the cat, up stands well above the haunches and
// wrapped ends in front of the near hind foot. Left alone, the cat uses them all.
static void carriages() {
    using T=TailLife;
    static const Stage stage;
    Surface skin;
    auto tipOf=[&](const Scene& s) {
        Skeleton rig;
        deform(stage.cat,s.pose,skin,rig);
        return rig.joint[bones::tail+7];
    };
    for(auto from:{T::Loose,T::Down,T::Up,T::Wrap}) for(auto to:{T::Loose,T::Down,T::Up,T::Wrap}) {
        Workbench desk;
        desk.setLive(true);
        desk.holdTail(from);
        Scene s;
        for(int i=0;i<4*240;i++) s=desk.advance(tick);
        desk.holdTail(to);
        Vec before=tipOf(s);
        float fastest=0;
        for(int i=0;i<4*60;i++) {
            s=desk.advance(1./60);
            Vec tip=tipOf(s),d=tip-before;
            fastest=std::max(fastest,std::sqrt(dot(d,d)));
            before=tip;
        }
        std::printf("tail %d to %d ends at %.0f %.0f %.0f, %.1f per frame at most\n",int(from),int(to),before.x,before.y,before.z,fastest);
        check(fastest<14,"the tail jumps between carriages");
        if(to==T::Down) check(before.y<45 && before.x<-105,"the tail does not lie down");
        if(to==T::Up) check(before.y>115,"the tail does not stand up");
        if(to==T::Wrap) check(before.y<45 && before.z>20 && before.x>-95,"the tail does not reach the feet");
    }
    Workbench desk;
    desk.setLive(true);
    int spent[4]{};
    for(int i=0;i<600*30;i++) {desk.advance(1./30);++spent[desk.tailCarriage()];}
    std::printf("tail loose %d%%, down %d%%, up %d%%, wrapped %d%%\n",spent[0]/180,spent[1]/180,spent[2]/180,spent[3]/180);
    check(spent[T::Loose]>1800 && spent[T::Down]>1800 && spent[T::Wrap]>1800 && spent[T::Up]>180,"a carriage is never used");
    check(spent[T::Up]<spent[T::Loose],"the tail stands up for nobody");
    // A call raises it, the way home lowers it.
    desk.beckon({});
    bool raised=false,lowered=false;
    for(int i=0;i<4*60;i++) {desk.advance(1./60);raised|=desk.tailCarriage()==T::Up;}
    desk.retreat();
    for(int i=0;i<8*60;i++) {desk.advance(1./60);lowered|=desk.tailCarriage()==T::Down;}
    check(raised && lowered,"the tail ignores a call");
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
                     (a.breath-b.breath)/8,(a.blink-b.blink)/12,(a.eyes.wide-b.eyes.wide)/8,(a.eyes.smile-b.eyes.smile)/8,(a.eyes.spark-b.eyes.spark)/8,(a.ears[0]-b.ears[0])/12,
                     (a.tail[5].sweep-b.tail[5].sweep)/4,(a.tail[5].curl-b.tail[5].curl)/4,
                     (a.tail[5].down-b.tail[5].down)/4,(a.tail[5].wrap-b.tail[5].wrap)/4})
            check(std::abs(d)<.012f,"idle depends on the refresh rate");
    }
}
int main() {
    rhythm();
    still();
    tail();
    carriages();
    rates();
}
