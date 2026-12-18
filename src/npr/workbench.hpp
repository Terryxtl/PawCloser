#pragma once
#include "../motion.hpp"
#include "ik.hpp"

namespace paw::npr {
inline Vec turn(Vec p,float yaw) {
    float c=std::cos(yaw),s=std::sin(yaw);
    return {c*p.x+s*p.z,p.y,c*p.z-s*p.x};
}
struct Placement {
    Vec origin{};
    float heading=0;
    Vec world(Vec p) const {return origin+turn(p,heading);}
    Vec local(Vec p) const {return turn(p-origin,-heading);}
};

// All distances are in rig units, before framing or rotating the camera.
struct Bench {
    static constexpr float pitch=10.5f,keyHeight=14,stroke=2.4f;
    static constexpr Vec mouseRest{95,19,89};
    static constexpr Vec rim{0,32,463};
    static Vec key(Key k) {
        return {-5+pitch*float(7.5-k.centerUnits()),keyHeight,127-pitch*k.row};
    }
    static Vec ledge(int i) {return {i?45.f:-45.f,rim.y,rim.z};}
    Vec mouse=mouseRest;
    struct Press {
        Key key{-1,-1};
        float drop=0;
    } press[2];
    float drop(Key k) const {
        for(auto a:press) if(a.key.row==k.row && a.key.col==k.col) return a.drop;
        return 0;
    }
};
struct Scene {
    Posture pose;
    Placement root;
    Bench bench;
    float depart=0,close=0,grip=0;
};

// The two diagonal pairs exchange support halfway through a stride.
// Anchor each step in world space, including the heading of the planted pad.
class Route {
    struct Mark {float x,z,yaw;};
    static constexpr Mark marks[]={
        {0,0,0},{-12,-9,-.54f},{-44,-13,-1.03f},{-90,-12,-1.23f},
        {-133,-2,-.87f},{-160,22,-.43f},{-169,63,0},
        {-169,110,0},{-169,157,0},{-167,203,.10f},{-157,246,.45f},
        {-130,281,.84f},{-91,305,1.03f},{-48,326,.88f},
        {-15,347,.47f},{0,360,0}
    };
    static Placement mark(int k) {
        auto m=marks[std::clamp(k,0,count)];
        return {{m.x,0,m.z},m.yaw};
    }
    static Vec stance(int i) {
        float width=i<2?37.f:42.f;
        return {i%2?width:-width,i<2?12.f:11.f,i<2?48.f:-74.f};
    }
public:
    static constexpr int count=int(std::size(marks))-1;
    // One stride to stand and one to place both paws on the rim.
    static constexpr int end=count+2;
    static void sample(Scene& scene,float progress) {
        auto& p=scene.pose;
        float rise=ease(progress),atEdge=ease(progress-count-1);
        scene.depart=rise;
        scene.close=atEdge;
        p.chest=p.head=p.reach=rise;
        p.shoulder=p.hip=.82f*rise-.12f*atEdge;
        float s=std::clamp(progress-1,0.f,float(count));
        int k=std::min(int(s),count-1);
        float t=s-k;
        auto a=mark(k),b=mark(k+1);
        // Ease the body less than the swing feet to carry momentum through a turn.
        float u=.65f*t+.35f*ease(t);
        if(k==0) u*=ease(t*2);
        if(k==count-1) u=1-(1-u)*ease((1-t)*2);
        scene.root={blend(a.origin,b.origin,u),a.heading+(b.heading-a.heading)*u};
        float bounce=std::sin(2*pi*t);
        p.breath-=1.65f*bounce*bounce;
        p.yaw+=.22f*(b.heading-a.heading)*bounce*bounce;
        for(int i=0;i<4;i++) {
            Vec rest=stance(i);
            auto& control=p.articulation[i];
            if(progress<1) {
                float step=ease((progress-.36f*(i%2))/.64f);
                Vec home=i<2?Vec{i?34.f:-34.f,44,89}:Posture{}.paw[i];
                p.paw[i]=blend(home,rest,step);
                p.paw[i].y+=(i<2?21:16)*4*step*(1-step);
            } else if(progress>count+1 && i<2) {
                float step=ease((progress-count-1-.31f*i)/.69f);
                Vec edge=scene.root.local(Bench::ledge(i))+Vec{0,12,0};
                p.paw[i]=blend(rest,edge,step);
                p.paw[i].y+=19*4*step*(1-step);
                control.support=Bench::rim.y*step;
            } else {
                float step=ease(2*t-((i==1 || i==2)?1:0));
                float swing=4*step*(1-step);
                Vec goal=blend(a.world(rest),b.world(rest),step);
                goal.y+=16*swing;
                p.paw[i]=scene.root.local(goal);
                control.anchorYaw=(step-u)*(b.heading-a.heading);
                for(auto& toe:control.toe) toe.curl=.29f*swing;
            }
        }
    }
};

class Workbench {
    Motion signals;
    static constexpr double dt=1./240;
    double carry=0,time=0,beat=0;
    bool typing=true;
    int routeTick=0,direction=0;
    float mousePhase=0;
    // Keep an in-flight press through release, even on a mid-stroke call.
    static constexpr int stride=44,stand=126,reach=90;
    static constexpr int finish=stand+stride*Route::count+reach;
    float progress() const {
        if(routeTick<stand) return float(routeTick)/stand;
        if(routeTick<finish-reach) return 1+float(routeTick-stand)/stride;
        return Route::end-float(finish-routeTick)/reach;
    }
    bool boundary() const {
        return routeTick==0 || routeTick==finish ||
               (routeTick>=stand && routeTick<=finish-reach && (routeTick-stand)%stride==0);
    }
    int activeKey[2]={0,-1};
    void tick() {
        signals.advance(dt);
        time+=dt;
        bool called=signals.approaching();
        bool start=!routeTick && typing && !called && mousePhase==0;
        if(start || activeKey[0]>=0 || activeKey[1]>=0) {
            beat=std::fmod(beat+dt,Phrase::period);
            for(int j=0;j<8;j++) {
                double offset=std::remainder(beat-Phrase::onset[j],Phrase::period);
                int& active=activeKey[j%2];
                if(start && offset>=-.17 && offset<-.17+dt) active=j;
                if(active==j && offset>=.21) active=-1;
            }
        }
        bool striking=activeKey[0]>=0 || activeKey[1]>=0;
        if(!routeTick && !striking) {
            float delta=float(dt/.42);
            mousePhase=std::clamp(mousePhase+(!typing && !called?delta:-delta),0.f,1.f);
        }
        if(boundary()) direction=called && !striking && mousePhase==0 ? 1 : -1;
        routeTick=std::clamp(routeTick+direction,0,finish);
    }
    void work(Scene& scene) const {
        auto& p=scene.pose;
        for(int i=0;i<2;i++) {
            auto& hand=p.paw[i];
            if(int j=activeKey[i];j>=0) {
                double t=std::remainder(beat-Phrase::onset[j],Phrase::period);
                Key key=Phrase::keys[j];
                float aim=float(ramp(t,-.17,-.04)*(1-ramp(t,.12,.21)));
                float land=float(ramp(t,-.11,0)*(1-ramp(t,.10,.19)));
                float drop=Bench::stroke*float(ramp(t,0,.028)*(1-ramp(t,.062,.10)));
                Vec cap=Bench::key(key);
                hand=blend(hand,cap,aim);
                hand.y=44-(44-12-cap.y)*land-drop;
                p.articulation[i].support=cap.y;
                p.articulation[i].travel=drop;
                scene.bench.press[i]={key,drop};
                p.nod+=.011f*drop;
            }
        }
        if(mousePhase==0) return;
        float move=ease((mousePhase-.81f)/.19f);
        float follow=ease(mousePhase/.81f);
        scene.grip=move;
        auto& mouse=scene.bench.mouse;
        mouse=mouse+Vec{1.5f*std::sin(float(time)*4),0,9*std::cos(float(time)*3)}*move;
        p.paw[1]=blend(p.paw[1],mouse+Vec{0,12,0},follow);
        p.paw[1].y+=12*4*follow*(1-follow);
        p.articulation[1].support=mouse.y*follow;
        p.balance=12*follow;
        p.yaw+=.22f*follow;
    }
public:
    void aim(Point point) {signals.aim(point);}
    void beckon(Point point) {signals.beckon(point);}
    bool approaching() const {return signals.approaching();}
    void retreat() {signals.retreat();}
    void setTyping(bool value) {typing=value;signals.setTyping(value);}
    Scene advance(double elapsed) {
        carry+=std::clamp(elapsed,0.,.1);
        while(carry+1e-12>=dt) {tick();carry-=dt;}
        auto& cue=signals.state();
        Scene scene;
        auto& p=scene.pose;
        p.breath=float(cue.breath);
        p.blink=float(cue.blink);
        p.attention=float(cue.curiosity);
        p.ears={float(cue.ear),float(cue.ear)};
        p.yaw=1.55f*float(cue.turn);
        p.nod=.145f*float(cue.gaze.y);
        p.gazeX=float(cue.gaze.x);
        p.gazeY=float(cue.gaze.y);
        Route::sample(scene,progress());
        if(!routeTick) work(scene);
        for(int i=0;i<6;i++)
            p.tail[i]={p.chest,p.hip,.013f*float(cue.tail[i*4/5]),.10f*std::sin(float(time)*3-.4f*i)};
        return scene;
    }
};
} // namespace paw::npr
