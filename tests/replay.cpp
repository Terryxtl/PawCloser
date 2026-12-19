#include "../tools/reel.hpp"
#include "../src/adapters.hpp"
#include "../src/metrics.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace paw;
#define CHECK(x) do { if(!(x)) {std::cerr<<"failed at line "<<__LINE__<<": "<<#x<<'\n'; std::exit(1);} } while(false)

void compare(const Pose& a,const Pose& b){
    CHECK(length(a.head-b.head)<1e-7 && length(a.chest-b.chest)<1e-7);
    CHECK(length(a.spine-b.spine)<1e-7 && std::abs(a.walking-b.walking)<1e-7);
    CHECK(std::abs(a.away-b.away)<1e-7);
    CHECK(std::abs(a.probe-b.probe)<1e-7);
    CHECK(length(a.gaze-b.gaze)<1e-7 && std::abs(a.tilt-b.tilt)<1e-7);
    for(int j=0;j<2;j++){
        CHECK(std::abs(a.foreLoad[j]-b.foreLoad[j])<1e-7);
        CHECK(std::abs(a.hindLoad[j]-b.hindLoad[j])<1e-7);
        CHECK(length(a.hands[j]-b.hands[j])<1e-7);
        CHECK(length(a.feet[j]-b.feet[j])<1e-7);
    }
}
std::vector<Pose> replay(int hz) {
    Motion m;
    std::vector<Pose> trace;
    // Split frame intervals at input timestamps and at common 10 Hz samples.
    double t=0;
    int frame=1;
    for(int i=0;i<100;i++) {
        if(i==3) m.beckon({-1,-.5});
        if(i==18) m.aim({1,0});
        if(i==24) m.retreat();
        if(i==30) m.beckon({-.72,1});
        if(i==55) m.retreat();
        double next=(i+1)*.1;
        while(double(frame)/hz<=next+1e-10){
            double stamp=double(frame++)/hz;
            m.advance(stamp-t); t=stamp;
        }
        trace.push_back(m.advance(next-t)); t=next;
    }
    CHECK(trace[23].near>.45 && trace[28].away>.3);
    CHECK(trace[28].near==trace[29].near); // turn in place
    CHECK(trace[54].near>.99 && trace.back().near<.001);
    return trace;
}
void interruptions(){
    Motion m;
    auto last=m.state();
    double maxHand=0,maxHead=0;
    for(int i=0;i<240*40;i++){
        if(i%1301==0) m.beckon({.7,-.8});
        if(i%137==0) m.aim({i%2?1.:-1.,.5});
        if(i%1301==602) m.retreat();
        if(i==2500) m.resume();
        m.advance(1./240);
        auto p=m.state();
        CHECK(317+deskOffset(p)>=std::max(p.feet[0].y,p.feet[1].y)+18);
        if(317+(1-p.near)*72<340) CHECK(deskOffset(p)>=76);
        CHECK(p.probe>=0 && p.probe<=1 && std::abs(p.probe-last.probe)<.05);
        CHECK(std::isfinite(p.head.x) && p.hands[0].x<p.hands[1].x);
        CHECK(length(last.feet[0]-p.feet[0])<1e-8 || length(last.feet[1]-p.feet[1])<1e-8);
        maxHead=std::max(maxHead,length(p.head-last.head));
        for(int j=0;j<2;j++) maxHand=std::max(maxHand,length(p.hands[j]-last.hands[j]));
        last=p;
    }
    std::cout<<"peak displacement / tick: head "<<maxHead<<", paw "<<maxHand<<"\n";
    CHECK(maxHead<3 && maxHand<4);
    Motion a,b;
    a.beckon({1,0}); b.beckon({1,0});
    compare(a.advance(120),b.advance(.1));
    for(int i=0;i<95;i++) a.advance(.1);
    CHECK(!a.approaching() && a.state().near<.001);
    for(int i=0;i<10;i++) a.advance(.1);
    CHECK(a.state().away==0 && a.state().walking==0);
    CHECK(length(a.state().feet[0]-Point{118,278})<.11);
    CHECK(length(a.state().feet[1]-Point{282,278})<.11);
}
void adapters(){
    using G=GPU; using P=Preference;
    std::vector<Adapter> all={{0,G::Integrated,false,10},{1,G::Discrete,true,11},{2,G::Discrete,false,12}};
    CHECK(order(all,P::Auto,false,true).front().index==2);
    CHECK(order(all,P::Auto,true,true).front().index==0);
    CHECK(order(all,P::Discrete,true,true).front().index==2);
    CHECK(order(all,P::System,false,false).front().index==0);
    CHECK(order(all,P::Auto,false,false,12).front().index==0);
    CHECK(order({all[2]},P::Auto,false,false,12).size()==1);
    CHECK(order({all[1]},P::Auto,false,false).empty());
    CHECK(order({all[0]},P::Auto,false,false).front().index==0);
    // Same low 32 bits, different LUIDs. The old GPU is now first in DXGI order.
    CHECK(adapterKey(0xABCD1234FEDC9876ULL)==L"ABCD1234FEDC9876");
    constexpr AdapterId old=(AdapterId(1)<<32)+10;
    all={{0,G::Discrete,false,old},{1,G::Integrated,false,10},{2,G::Unknown,false,0}};
    for(auto pref:{P::Auto,P::Discrete,P::Integrated,P::System}) {
        auto retry=order(all,pref,false,false,old);
        CHECK(retry.size()==3 && retry.back().id==old);
        CHECK(retry.front().id==(pref==P::System || pref==P::Integrated?10u:0u));
    }
    CHECK(order(all,P::Auto,false,false,99).front().id==old); // removed
    CHECK(order(all,P::Integrated,true,false,10).front().id==0);
    CHECK(order(all,P::System,true,true,0).back().id==0);
    CHECK(order(all,P::Auto,true,false).front().id==old);
    CHECK(order(all,P::System,true,true).front().id==old);
    CHECK(order(all,P::Integrated,false,false).front().id==10);
}
void deskContacts() {
    int count=0;
    for(int r=0;r<5;r++) {
        double total=0;
        for(int k=0;k<deck[r].count;k++) {
            total+=deck[r].widths[k]; count++;
            Key key{r,k};
            if(k) CHECK(key.top().x<(Key{r,k-1}.top().x));
        }
        CHECK(total==15);
    }
    CHECK(count==61);
    Key esc{0,0},space{4,3};
    CHECK(esc.top().x>270 && esc.top().y>300 && space.top().y<272);
    Motion m;
    int strikes[2]={};
    double last[2]={};
    for(int t=0;t<630;t++) {
        const auto& s=m.state();
        for(int i=0;i<2;i++) {
            if(last[i]<.98 && s.contact[i]>=.98) {
                int hits=0;
                for(int r=0;r<5;r++) for(int k=0;k<deck[r].count;k++) {
                    Key key{r,k};
                    auto offset=s.hands[i]-key.top();
                    if(std::abs(offset.x)<key.halfWidth() && std::abs(offset.y+13)<1)
                        hits++;
                }
                CHECK(hits==1);
                strikes[i]++;
            }
            last[i]=s.contact[i];
        }
        m.advance(1./240);
    }
    CHECK(strikes[0]==4 && strikes[1]==4);
    m.beckon({.6,-.3});
    for(int i=0;i<35;i++) m.advance(.1);
    auto ledge=m.state();
    m.aim({-1,1});
    for(int i=0;i<10;i++) m.advance(.1);
    CHECK(length(m.state().head-ledge.head)>4);
    for(int i=0;i<2;i++) CHECK(length(m.state().hands[i]-ledge.hands[i])<.02);
}
// Measure the drawn trunk without ears, tail or legs inflating the bounds.
struct BodyBounds : Canvas {
    double left=400,right=0;
    void path(Points points,Ink,double) override {
        for(auto point:points) {
            double x=matrix(point).x;
            left=std::min(left,x);
            right=std::max(right,x);
        }
    }
    void oval(Point,double,double,Ink) override {}
    void clipShape(Points) override {}
    void endShape() override {}
    void clipBottom(double) override {}
    void endClip() override {}
};
void fourPawWalk() {
    Motion m;
    m.beckon({.8,-.4});
    for(bool returning:{false,true}) {
        if(returning) m.retreat();
        int samples=0,turns=0,lifts=0,lands=0,lastLift=0;
        double start[2][2]{},travel=0;
        bool frontSwing[2]={},rearSwing[2]={};
        for(int tick=0;tick<1100;tick++) {
            auto prev=m.state();
            if(tick%53==0) m.aim({tick%2 ? 1. : -1.,.5});
            m.advance(1./240);
            const auto& s=m.state();
            if(s.walking<.999 || prev.walking<.999) continue;
            bool straight=s.away==(returning?1.:0.);
            if(straight) {
                ++samples;
                BodyBounds bounds;
                body(bounds,Coat::Tuxedo,s);
                double width=bounds.right-bounds.left;
                CHECK(returning ? width>=104 && width<=112 : width>=94 && width<=102);
                double center=s.chest.x+(returning?s.spine.x:0);
                CHECK(std::abs((bounds.left+bounds.right)*.5-center)<1);
                // The far paws should pass behind the near pair, even
                // when the direction of the walk is reversed.
                for(int i=0;i<2;i++) {
                    double sign=i?1.:-1.;
                    double front=sign*(s.hands[i].x-200);
                    double rear=sign*(s.feet[i].x-200);
                    CHECK(front>=15 && front<=23 && rear>=16 && rear<=25);
                    CHECK(std::abs(front-rear)<=7);
                }
            }
            // Exclude the last contact of a pivot or stand and the reach for the ledge.
            if(straight && s.walking==1 && prev.walking==1 && s.away==prev.away) {
                for(int i=0;i<2;i++) for(bool fore:{false,true}) {
                    double before=fore?prev.foreLoad[i]:prev.hindLoad[i];
                    double now=fore?s.foreLoad[i]:s.hindLoad[i];
                    if(before==1 && now<1) {
                        start[i][fore]=fore?prev.hands[i].y:prev.feet[i].y;
                        if(fore) CHECK(s.hindLoad[i]<1);
                    }
                    if(before<1 && now==1) {
                        CHECK(i==((lands/2+int(returning))%2));
                        CHECK(fore==(lands%2==1));
                        double y=fore?s.hands[i].y:s.feet[i].y;
                        travel+=(returning?-1:1)*(y-start[i][fore]);
                        ++lands;
                    }
                    if(before<.5 || now>=.5) continue;
                    CHECK(i==((lifts/2+int(returning))%2));
                    CHECK(fore==(lifts%2==1));
                    if(lifts) CHECK(tick-lastLift>=40 && tick-lastLift<=65);
                    lastLift=tick;
                    ++lifts;
                }
            }
            if(s.away>0 && s.away<1) {
                turns++;
                CHECK(returning && std::abs(s.near-prev.near)<1e-8);
            } else if(straight) {
                CHECK(std::abs(s.spine.x)<6 && std::abs(s.head.x-200)<10);
                CHECK(returning ? s.spine.y>25 : s.spine.y< -25);
                for(int i=0;i<2;i++)
                    CHECK(returning ? s.feet[i].y>s.hands[i].y : s.feet[i].y<s.hands[i].y);
            }
            CHECK(s.head.y>s.chest.y-50);
            // The only front-facing frames on return are the two ends.
            if(returning && s.away==0) CHECK(s.near>.81 || s.near<.12);
            bool frontSupport=false,rearSupport=false;
            for(int i=0;i<2;i++) {
                double front=length(s.hands[i]-prev.hands[i]);
                double rear=length(s.feet[i]-prev.feet[i]);
                if(s.foreLoad[i]==1 && front<1e-8) frontSupport=true;
                if(s.hindLoad[i]==1 && rear<1e-8) rearSupport=true;
                if(straight && s.foreLoad[i]<.2 && front>.1) frontSwing[i]=true;
                if(straight && s.hindLoad[i]<.2 && rear>.1) rearSwing[i]=true;
            }
            CHECK(frontSupport && rearSupport);
        }
        // Total advance of six swings in canvas units, excluding vertical lift.
        CHECK(lands==6 && std::abs(travel-(returning?202:158))<1);
        CHECK(lifts==6 && samples>300 && (returning ? turns>300 : turns==0));
        for(int i=0;i<2;i++) CHECK(frontSwing[i] && rearSwing[i]);
    }
}
void redirectWalk() {
    // Interrupt both a step and the pivot itself. Never travel sideways
    // while turning, and never resume approach with the tail facing us.
    for(int delay:{30,100,200,280,340,440,510}) {
        Motion m;
        m.beckon({0,0});
        for(int i=0;i<35;i++) m.advance(.1);
        m.retreat();
        for(int i=0;i<delay+840;i++) {
            if(i==delay) m.beckon({1,-1});
            auto prev=m.state();
            m.advance(1./240);
            const auto& p=m.state();
            if(p.away>0 && p.away<1) CHECK(std::abs(p.near-prev.near)<1e-8);
            if(p.near>prev.near+1e-8) CHECK(p.away==0);
            if(p.walking==1) {
                CHECK(std::max(p.foreLoad[0],p.foreLoad[1])==1);
                CHECK(std::max(p.hindLoad[0],p.hindLoad[1])==1);
            }
            CHECK(length(p.head-prev.head)<3);
            for(int j=0;j<2;j++) CHECK(length(p.hands[j]-prev.hands[j])<4);
        }
        CHECK(m.state().near>.999 && m.state().away==0);
    }
}
void approachPosture() {
    Motion m;
    m.beckon({0,0});
    auto advanceTenths=[&](int tenths) {
        for(int i=0;i<tenths;i++) m.advance(.1);
        return m.state();
    };
    auto onFloor=advanceTenths(27);
    CHECK(onFloor.walking>.9 && onFloor.hands[0].y>290);
    auto first=advanceTenths(4);
    CHECK(std::abs(ledgeY(first)-first.hands[0].y-16.2)<.01);
    CHECK(first.foreLoad[0]==1 && first.foreLoad[1]<.5);

    // With the pointer still, the chin should clear the ledge, come
    // forward briefly, then rise again without displacing either palm.
    auto planted=advanceTenths(2);
    auto sniff=advanceTenths(7);
    auto upright=advanceTenths(7);
    CHECK(planted.near>.999 && upright.near>.999);
    CHECK(headScale(sniff)>headScale(planted)+.14);
    CHECK(sniff.head.y>upright.head.y+15);
    CHECK(ledgeY(upright)-upright.head.y-67*headScale(upright)>70);
    m.beckon({1,1});
    auto down=advanceTenths(10);
    m.aim({-1,-1});
    auto up=advanceTenths(9);
    CHECK(down.probe>up.probe+.4);
    for(auto pose:{sniff,upright,down,up})
        for(int i=0;i<2;i++) CHECK(length(pose.hands[i]-planted.hands[i])<.05);
}
void reelCoverage() {
    Reel reel;
    bool blink=false,rest=false,release=false,movingWindow=false;
    double last=0;
    int approaches=0;
    for(int i=0;i<Reel::frames;i++) {
        auto pose=reel.next();
        CHECK(std::isfinite(pose.head.x));
        if(pose.near>.99 && last<=.99) approaches++;
        last=pose.near;
        if(i>160 && i<250) {
            rest=true;
            CHECK(pose.contact[0]+pose.contact[1]<.001);
            if(pose.blink>.92) blink=true;
        }
        if(i==704) CHECK(pose.near>.99 && reel.cat.approaching());
        if(i==820) CHECK(pose.away==1 && pose.near<.6 && !reel.cat.approaching());
        if(i==932) CHECK(pose.near<.001 && pose.away==0 && !reel.cat.approaching());
        if(i==1048) release=!reel.cat.approaching() && pose.near>.3 && pose.near<.85;
        if(i==1088) CHECK(reel.cat.approaching() && pose.away>.5 && pose.curiosity>.99);
        if(i==1140) CHECK(reel.cat.approaching() && pose.away==0 && pose.near>.85);
        if(length(reel.window)>10) movingWindow=true;
    }
    CHECK(rest && blink && release && movingWindow && approaches==2);
    CHECK(length(reel.window)<.01 && last<.001 && !reel.cat.approaching());
}
int main(){
    fourPawWalk();
    redirectWalk();
    approachPosture();
    reelCoverage();
    deskContacts();
    auto base=replay(240);
    for(int hz:{30,60,120,144,165,240}) {
        auto other=replay(hz);
        for(size_t i=0;i<base.size();i++) compare(base[i],other[i]);
        std::cout<<hz<<" Hz: "<<other.size()<<" samples passed\n";
    }
    interruptions(); adapters();
    Metrics m;
    m.start(); m.record(0);
    for(int i=1;i<=99;i++) m.record(i*16.);
    m.pause(); m.record(5000); m.record(5050);
    auto stats=m.finish();
    CHECK(m.intervals.size()==100 && stats.p50==16 && stats.p95==16 && stats.p99==16);
    CHECK(stats.slowPercent==1);
    m.record(5100);
    CHECK(m.intervals.size()==100);
}
