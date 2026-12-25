#include "../src/npr/workbench.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace paw;
using namespace paw::npr;
static void check(bool ok,const char* message) {
    if(ok) return;
    std::fprintf(stderr,"%s\n",message);
    std::exit(1);
}
static constexpr float step=1.f/240;
static float run(Pupil& p,float goal,float seconds,float lids=0) {
    for(int i=0;i<int(seconds*240+.5f);i++) p.tick(goal,lids,step);
    return p.value();
}
// Ticks until the pupil has covered most of the way between two sizes.
static int travel(float from,float to) {
    Pupil p;
    run(p,from,4);
    const float start=p.value();
    int n=0;
    while(std::abs(p.value()-start)<.7f*std::abs(to-from) && n<2400) {p.tick(to,0,step);++n;}
    return n;
}
static void reflexes() {
    int close=travel(.9f,.2f),open=travel(.2f,.9f);
    std::printf("closes in %.2f s, opens in %.2f s\n",close*step,open*step);
    check(close>24 && close<72 && open>1.5f*close && open<240,"pupil timing");
    Pupil blink;
    float before=run(blink,.5f,5),peak=before;
    for(int i=0;i<120;i++) {blink.tick(.5f,i<50?1.f:0.f,step);peak=std::max(peak,blink.value());}
    check(peak-before<.12f,"a blink reads as darkness");
    Pupil asleep;
    float woken=run(asleep,.5f,6,1);
    check(woken>.9f && run(asleep,.5f,4)<.62f,"no adaptation after sleep");
}
// Every behaviour starts and ends at the resting size, without a jump.
static void courses() {
    for(int b=0;b<int(Behavior::Count);b++) {
        auto action=Behavior(b);
        float last=Pupil::aim(action,0);
        check(std::abs(last-Pupil::rest)<.001f && std::abs(Pupil::aim(action,1)-Pupil::rest)<.001f,"pupil course ends");
        for(int i=1;i<=1000;i++) {
            float now=Pupil::aim(action,i*.001f);
            check(std::isfinite(now) && std::abs(now-last)<.04f,"pupil course jumps");
            last=now;
        }
    }
}
static std::vector<float> perform(Behavior action,int fps) {
    Workbench desk(5);
    desk.show(Demo::Rest);
    desk.configure({});
    for(int i=0;i<2*fps;i++) desk.advance(1./fps);
    check(desk.rehearse(action),"no rehearsal");
    std::vector<float> sizes;
    for(int i=0;i<9*fps;i++) {
        float now=desk.advance(1./fps).pose.pupil;
        if(i%(fps/30)==0) sizes.push_back(now);
    }
    return sizes;
}
static void workbench() {
    auto range=[](const std::vector<float>& s) {
        auto [low,high]=std::minmax_element(s.begin(),s.end());
        return std::pair{*low,*high};
    };
    auto hunt=perform(Behavior::Pounce,60),cross=perform(Behavior::EarsBack,60),scare=perform(Behavior::Puff,60);
    std::printf("pounce %.2f-%.2f, ears back %.2f-%.2f, puff %.2f-%.2f\n",range(hunt).first,range(hunt).second,
                range(cross).first,range(cross).second,range(scare).first,range(scare).second);
    check(range(hunt).second>.88f && range(hunt).first<.58f,"flat hunt");
    check(range(cross).first<.35f,"no slit when annoyed");
    check(range(scare).second>.88f,"no wide pupils when startled");
    for(auto& s:{hunt,cross,scare}) for(size_t i=1;i<s.size();i++) check(std::abs(s[i]-s[i-1])<.15f,"pupil jumps");
    // The same life at any refresh rate.
    auto fast=perform(Behavior::Pounce,240);
    for(size_t i=0;i<hunt.size();i++) check(std::abs(hunt[i]-fast[i])<.12f,"pupil depends on the frame rate");
    // A call widens the eyes well before the cat gets up.
    Workbench desk;
    desk.show(Demo::Rest);
    float calm=0;
    for(int i=0;i<180;i++) calm=desk.advance(1./60).pose.pupil;
    desk.beckon({.3,0});
    float called=0;
    for(int i=0;i<48;i++) called=desk.advance(1./60).pose.pupil;
    std::printf("resting %.2f, called %.2f\n",calm,called);
    check(called>calm+.12f,"a call leaves the pupils alone");
}
// A change of cats passes the eyes on without a step.
static void handoff() {
    Workbench desk;
    desk.show(Demo::Rest);
    for(int i=0;i<60;i++) desk.advance(1./60);
    desk.relieve(4);
    float host=Pupil::rest,guest=Pupil::rest;
    bool first=true;
    for(int i=0;i<18*60;i++) {
        bool second=false;
        int before=desk.resident();
        auto scene=desk.advance(1./60);
        second=scene.guest.cat>=0;
        float now=scene.pose.pupil;
        check(now>=0 && now<=1,"pupil range");
        if(!first && desk.resident()==before) check(std::abs(now-host)<.1f,"resident pupil jumps");
        if(desk.resident()!=before) check(std::abs(now-guest)<.1f,"newcomer pupil jumps");
        host=now;first=false;
        if(second) guest=scene.guest.pose.pupil;
    }
    check(desk.resident()==4,"no change of cats");
}
int main() {
    reflexes();courses();workbench();handoff();
    std::puts("pupils passed");
}
