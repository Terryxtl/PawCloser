#include "npr/stage.hpp"
#ifdef _WIN32
#define NOMINMAX
#include "gamepad_win.hpp"
#endif
#include <cstdio>
#include <cstdlib>

using namespace paw;
using namespace paw::npr;
static void check(bool ok,const char* reason) {
    if(!ok) {std::fprintf(stderr,"%s\n",reason);std::exit(1);}
}
// Seen from the front, how far the elbow stands out to the side of its arm.
static float bow(const LegIK& arm) {
    const Vec line=arm.wrist-arm.root,elbow=arm.bend-arm.root;
    return std::abs(elbow.y*line.x-elbow.x*line.y)/std::sqrt(line.x*line.x+line.y*line.y);
}
int main() {
    float widest=0;
    PadState pad;
    pad.stick[0]=PadState::axis(3000,4000,8000);
    check(!pad.active(),"stick drift");
    pad.stick[0]=PadState::axis(-32768,32767,8000);
    check(std::abs(dot(pad.stick[0],pad.stick[0])-1)<.001,"diagonal limit");
    pad.stick[1]={1,1,0};
#ifdef _WIN32
    XINPUT_GAMEPAD g{};
    g.wButtons=XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_A;
    g.bLeftTrigger=150;
    auto mapped=Gamepads::read(g);
    check(mapped.stick[0].x==-1 && mapped.button[PadState::LT]>.5 && mapped.button[PadState::A]==1 && !mapped.moving(1),"button mapping");
#endif
    Workbench w;
    w.show(Demo::Rest);
    auto step=[&](int count) {
        Scene scene;
        while(count--) scene=w.advance(1./240);
        return scene;
    };
    w.gamepad(pad);
    check(step(300).arcade.swap==0,"consent");
    w.setLive(true);
    w.tap();
    step(10);
    w.gamepad(pad);
    w.gamepad({});
    auto s=step(240);
    check(s.arcade.swap==1 && !w.listening(),"switch after stroke");
    check(s.arcade.offset[0].x<-8 && s.arcade.offset[1].y<-4,"short tap");
    for(int i=0;i<2;i++) {
        auto gap=LegIK(s.pose,i).sole-s.arcade.ball(i)-Vec{0,10,0};
        check(dot(gap,gap)<.01,"paw contact");
    }
    for(int k=0;k<480;k++) {
        float angle=k*pi/120;
        pad.stick[0]={std::sin(angle),float(k%60<30),std::cos(angle)};
        pad.stick[1]=pad.stick[0]*-1;
        pad.stick[1].y=1-pad.stick[0].y;
        w.gamepad(pad);
        s=step(1);
        for(int i=0;i<2;i++) {
            auto gap=LegIK(s.pose,i).sole-s.arcade.ball(i)-Vec{0,10,0};
            check(dot(gap,gap)<.01,"moving contact");
            widest=std::max(widest,bow(LegIK(s.pose,i)));
        }
    }
    std::printf("sticks: bow %.1f\n",widest);
    check(widest<26,"the arms bow outwards");
    pad.stick[0]={1,0,0};
    pad.stick[1]={-1,0,0};
    for(float& b:pad.button) b=1;
    w.gamepad(pad);
    s=step(64);
    for(float b:s.arcade.press) check(b>.99f,"simultaneous button");
    for(int i=0;i<2;i++) {
        auto gap=LegIK(s.pose,i).sole-s.arcade.ball(i)-Vec{0,10,0};
        check(dot(gap,gap)<.01,"stick priority");
    }
    for(int side=1;side>=0;--side) for(int key=0;key<4;key++) {
        pad={};
        pad.stick[1-side]={.7f,0,.25f};
        pad.button[key]=1;
        w.gamepad(pad);
        s=step(118);
        auto gap=LegIK(s.pose,side).sole-s.arcade.cap(key);
        if(dot(gap,gap)>.01) std::fprintf(stderr,"hand %d key %d error %f %f %f\n",side,key,gap.x,gap.y,gap.z);
        check(dot(gap,gap)<.01,"button contact");
    }
    pad={};
    pad.stick[0]={1,0,0};
    pad.stick[1]={-1,0,0};
    w.gamepad(pad);
    s=step(100);
    for(int i=0;i<2;i++) {
        auto gap=LegIK(s.pose,i).sole-s.arcade.ball(i)-Vec{0,10,0};
        check(dot(gap,gap)<.01,"return to sticks");
    }
    pad.button[PadState::B]=1;
    w.gamepad(pad);
    step(1);
    pad.button[PadState::B]=0;
    w.gamepad(pad);
    s=step(16);
    check(s.arcade.press[PadState::B]>.95f && s.arcade.press[PadState::A]<.01f,"short independent flash");
    Stage stage;
    Surface surface;
    stage.compose(Stage::camera(0,s),s,surface);
    for(auto& v:surface) check(std::isfinite(dot(v.p,v.p)),"render");
    w.gamepad({});
    check(std::abs(step(80).arcade.offset[1].z)<.01,"recentre");
    check(step(400).arcade.swap==0 && w.listening(),"idle timeout");
    w.gamepad(pad);
    step(150);
    w.setLive(false);
    w.gamepad(pad);
    check(step(120).arcade.swap==0,"stop following");
    w.setLive(true);
    w.gamepad(pad);
    step(150);
    w.beckon({});
    s=step(40);
    check(s.arcade.swap==1 && !w.away(),"release before walking");
    s=step(150);
    check(s.arcade.swap==0 && w.away(),"leave desk");
    w.recover();
    w.gamepad(pad);
    step(150);
    w.setMusic(true);
    s=step(300);
    check(s.deck.swap==1 && s.arcade.swap==0,"music handover");
    w.recover();
    check(step(1).arcade.swap==0,"session reset");
}
