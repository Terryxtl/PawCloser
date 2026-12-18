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

// The route knots describe the spine. The paws use a separate four-beat clock.
// Anchor each step in world space, including the heading of the planted pad.
class Route {
    struct Mark {float x,z,yaw;};
    static constexpr Mark marks[]={
        {0,0,0},{0,-24,-0.015f},{-7,-26,-0.712f},{-55,-9,-0.849f},
        {-106,30,-0.834f},{-154,55,-0.785f},{-155,85,-0.132f},{-158,106,0.012f},
        {-156,147,0.068f},{-140,171,0.426f},{-115,202,0.588f},{-70,251,0.616f},
        {-24,296,0.576f},{-3,326,0.429f},{0,334,0.266f},{0,360,0}
    };
    static Placement mark(int k) {
        auto m=marks[std::clamp(k,0,segments)];
        return {{m.x,0,m.z},m.yaw};
    }
    static constexpr int segments=int(std::size(marks))-1;
    // Cubic tangents keep the body moving across knots. Ease to rest
    // only at the desk and rim, including on a backwards traversal.
    static Placement track(float stride) {
        // Keep the tight turns by the keys. Cover one extra stride of
        // path in the two slower stretches, leaving the long diagonal alone.
        float distance=stride+.4f*ease(stride-3)+.6f*ease(stride-6);
        float s=std::clamp(distance/(count+1),0.f,1.f)*segments;
        int k=std::min(int(s),segments-1);
        float t=s-k,u=ease(t);
        auto a=mark(k),b=mark(k+1),prev=mark(k-1),next=mark(k+2);
        float l=k==0?0.f:.5f*t*(1-t)*(1-t);
        float r=k+1==segments?0.f:-.5f*t*t*(1-t);
        return {blend(a.origin,b.origin,u)+(b.origin-prev.origin)*l+(next.origin-a.origin)*r,
                a.heading+(b.heading-a.heading)*u+(b.heading-prev.heading)*l+(next.heading-a.heading)*r};
    }
    static Vec stance(int i,int landing) {
        // Half-width at each landing. Open the outside track on a turn,
        // then narrow both tracks under the body on the straight.
        constexpr float widthAt[][count+1]={
            {18,23,9,18,15,23,21,12},
            {12,30,25,7,15,14,17,17},
            {17,19,22,29,17,17,14,28},
            {18,5,8,26,20,22,23,17}
        };
        // Shorten the stance at the two tight bends beside the keys.
        // The inner paw can then pass the outer one without a wide sidestep.
        constexpr float depthAt[][4]={
            {48,30,52,32},{48,38,34,33},{-74,-59,-76,-59},{-74,-60,-78,-59}
        };
        float width=widthAt[i][landing];
        float depth=depthAt[i][landing<4?landing:0];
        return {i%2?width:-width,i<2?12.f:11.f,depth};
    }
public:
    static constexpr int count=7;
    // One stride to stand and one to place both paws on the rim.
    static constexpr int end=count+2;
    static float weightShift(float s) {
        return s>0 && s<count?std::sin(2*pi*s):0.f;
    }
    static void sample(Scene& scene,float progress) {
        auto& p=scene.pose;
        float rise=ease(progress),atEdge=ease(progress-count-1);
        scene.depart=rise;
        scene.close=atEdge;
        p.chest=p.head=p.reach=rise;
        p.shoulder=p.hip=.82f*rise-.12f*atEdge;
        float s=std::clamp(progress-1,0.f,float(count));
        scene.root=track(s);
        float wave=weightShift(s);
        p.balance=3.6f*wave;
        p.breath-=.65f*wave*wave;
        p.yaw+=.38f*(track(s+.20f).heading-scene.root.heading)*ease(s*3);
        for(int i=0;i<4;i++) {
            Vec rest=stance(i,progress<1?0:count);
            auto& control=p.articulation[i];
            control.tuck=1;
            if(progress<1) {
                float step=ease((progress-.36f*(i%2))/.64f);
                control.tuck=step;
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
                // Hind left, fore left, hind right, fore right. Aim
                // at the middle of the next support interval so a
                // planted paw can stay fixed through a change of heading.
                auto timing=i<2?foreStep:hindStep;
                int cycle=std::min(int(s),count-1);
                float start=cycle+.5f*(i%2+float(timing.lift));
                float swingTime=.5f*float(timing.land-timing.lift);
                float step=ease((s-start)/swingTime);
                float swing=4*step*(1-step);
                float mid=start+swingTime*.5f;
                auto a=track(cycle==0?0:mid-.5f);
                auto b=track(cycle==count-1?float(count):mid+.5f);
                Vec goal=blend(a.world(stance(i,cycle)),b.world(stance(i,cycle+1)),step);
                goal.y+=(i<2?12:10)*swing;
                p.paw[i]=scene.root.local(goal);
                control.anchorYaw=a.heading+(b.heading-a.heading)*step-scene.root.heading;
                control.pitch=.32f*swing*(1-2*step);
                for(auto& toe:control.toe) toe.curl=.25f*swing*(1-step);
            }
        }
    }
};

class Workbench {
    Motion signals;
    Spring look,tail[6];
    static constexpr double dt=1./240;
    double carry=0,time=0,beat=0;
    bool typing=true;
    int routeTick=0,direction=0;
    float mousePhase=0;
    // 2/3 second from one paw contact to the next contact of that paw.
    static constexpr int stride=160,stand=126,reach=90;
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
        // Finish a key release even on a mid-stroke call.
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
        // Use the 3D route clock here. The 2D portrait pivots at other
        // times and its projected head turn would snap the skull sideways.
        look.follow(signals.state().gaze.x,12,dt);
        double sweep=.10*std::sin(time*2.42)+.035*std::sin(time*4.13)
                     -.085*Route::weightShift(progress()-1);
        for(auto& joint:tail) sweep=joint.follow(sweep,21,dt);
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
    // Leave time to look around after the longer route around the keyboard.
    void beckon(Point point) {signals.beckon(point,8.);}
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
        p.yaw=.38f*float(look.x);
        p.nod=.145f*float(cue.gaze.y);
        p.gazeX=float(cue.gaze.x);
        p.gazeY=float(cue.gaze.y);
        Route::sample(scene,progress());
        if(!routeTick) work(scene);
        for(int i=0;i<6;i++)
            p.tail[i]={p.chest,p.hip,float(tail[i].x),.10f*std::sin(float(time)*3-.4f*i)};
        return scene;
    }
};
} // namespace paw::npr
