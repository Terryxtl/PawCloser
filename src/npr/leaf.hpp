#pragma once
#include "mouse.hpp"
#include "rig.hpp"
#include "murmur.hpp"
#include "eyes.hpp"
#include "../behavior.hpp"

namespace paw::npr {
// Turn aside from the keyboard before lying down, so the flank and the face
// both show from the front. Every paw takes two steps between floor prints.
struct Den {
    static constexpr float heading=.96f;
    // Fore right, hind right, hind left, fore left, then once more.
    static constexpr float onset[]={.315f,0,.21f,.105f};
    static constexpr float swing=.205f,pause=.42f;
    float face,height;
    Placement at(float f) const {
        return {Vec{-30,0,-80}*f+turn({0,0,-48*f*(1-f)},face*f),face*f};
    }
    // On raised legs the prints move back under the shoulders and hips.
    Vec stance(int i,float f) const {
        float side=i%2?1.f:-1.f,m=4*f*(1-f);
        float up=ease(height/.6f)*f;
        return i<2?Vec{side*(26-5*f+10*m),12,56+68*f-11*m-52*up}:Vec{side*(56-23*f+21*m),11,35-72*f-24*m-40*up};
    }
    struct Print {Vec point;float yaw;};
    Print print(int i,float f) const {
        auto body=at(f);
        return {body.world(stance(i,f)),body.heading};
    }
    void pose(Scene& scene,float u) const {
        auto& p=scene.pose;
        float f=ease(u),bump=4*f*(1-f);
        scene.root=at(f);
        p.chest=p.head=p.reach=f;
        // Look where the body is about to turn. The chest follows the head.
        float ahead=face*(ease(u+.16f)-f)*ease(u*6)*ease((1-u)*6);
        p.yaw+=1.3f*ahead;p.twist+=.5f*ahead;
        p.hip=height*f+.48f*bump*(1-height);
        p.shoulder=height*f+.38f*bump*(1-height);
        for(auto& j:p.tail) {j.unfold=f;j.lift=p.hip;}
        for(int i=0;i<4;i++) {
            auto& control=p.articulation[i];
            auto start=print(i,0),middle=print(i,ease(onset[i]+.5f*(swing+pause)-.048f)),end=print(i,1);
            float a=std::clamp((u-onset[i])/swing,0.f,1.f);
            float b=std::clamp((u-onset[i]-pause)/swing,0.f,1.f);
            float one=ease(a),two=ease(b);
            Vec foot=blend(blend(start.point,middle.point,one),end.point,two);
            foot.y+=(i<2?14:13)*float(pawLift(a)+pawLift(b));
            p.paw[i]=scene.root.local(foot);
            float yaw=start.yaw+(middle.yaw-start.yaw)*one;
            control.anchorYaw=yaw+(end.yaw-yaw)*two-scene.root.heading;
            control.tuck=0;
        }
    }
};
// Stand the tail up from the base and leave a hook at the tip.
inline void raiseTail(Posture& p,float k) {
    for(auto& j:p.tail) j.up=std::max(j.up,k*(1-j.down-j.wrap));
}
// One leaf being performed at time t: its clocks, the shared envelopes and the
// moves that several leaves are built from.
struct Leaf {
    Scene& scene;
    Posture& p;
    const Behavior action;
    const float t;
    const Style& style;
    // While a leaf dwells the envelopes stand still and only its rhythm runs.
    // Whatever moves then must repeat within dwell(action).period.
    const float run=t+style.lap;
    // The rhythm repeats, the way it is played does not. Flow never jumps back,
    // so irregularities drawn from it carry on from lap to lap.
    const float period=dwell(action).period;
    const float flow=run+style.laps*period;
    const float hold=carried(0,.28f,.72f,1);
    const float lead=carried(0,.20f,.66f,.92f),late=carried(.08f,.38f,.74f,1);
    // Steps to and from a short outing, on an even clock.
    const float outing=std::clamp(std::min(t,1-t)/.34f,0.f,1.f);
    Leaf(Scene& scene,Behavior action,float t,const Style& style):
        scene(scene),p(scene.pose),action(action),t(t),style(style) {}

    float window(float a,float b,float c,float d) const {
        return ease((t-a)/(b-a))*ease((d-t)/(d-c));
    }
    float vary(float every,uint32_t channel) const {return murmur(style.whim+flow/every,channel);}
    // Zero until the dwell has gone on for some laps, for what only a long one shows.
    float after(float laps) const {
        return period>0?ease(style.laps+style.lap/period-laps):0.f;
    }
    float wave(float cycles,float delay=0) const {return std::sin(2*pi*(cycles*run-delay));}
    // For the head and the body. Paws, lids and the jaw keep the plain window.
    float carried(float a,float b,float c,float d) const {
        return arrive((t-a)/(b-a))*(1-arrive((t-c)/(d-c)));
    }
    void eyes(float x){p.blink=std::max(p.blink,std::min(x,1.f));}
    // Pass the swing down the chain, growing towards the tip.
    void tail(float cycles,float sweep,float curl) {
        for(int i=0;i<6;i++) {
            p.tail[i].sweep+=sweep*(cycles?(.45f+.17f*i)*wave(cycles,.075f*i):.7f+.12f*i);
            // Seated, sweep is mostly depth. Curl shows the swing from the front.
            p.tail[i].curl+=curl+(cycles?.4f*sweep*(.45f+.17f*i)*wave(cycles,.075f*i+.15f)*(1-p.tail[i].unfold):0);
        }
    }
    // Hold a forepaw against the head. The hold is given in the rest space of
    // the skull and read once the head channels are set, so contact follows
    // every nod. Swing the paw out in front of the thigh on its way.
    struct Hold {Vec sole,back,toes;};
    static Hold merge(Hold a,Hold b,float t) {
        return Hold{blend(a.sole,b.sole,t),blend(a.back,b.back,t),blend(a.toes,b.toes,t)};
    }
    void carry(int i,Hold hold,float k,Vec elbow) {
        HeadFrame head(p);
        auto& a=p.articulation[i];
        a.presentPad=k;a.groom=1;
        a.back=unit(head.turn(hold.back));a.toes=unit(head.turn(hold.toes));a.elbow=elbow;
        // Rise clear of the keys before reaching out over them.
        float out=6.75f*k*k*(1-k);
        p.paw[i]=blend(p.paw[i],head.point(hold.sole)+Vec{0,12,0},k)+Vec{(i?1:-1)*2*out,0,26*out};
        for(auto& toe:a.toe) toe.curl+=.16f*k;
    }
    // One lap: reach down, draw the tongue up over the fur and flick it back in.
    // Returns the nod that goes with it, from -1 at the bottom to 1 at the top.
    float lick(float u,float k,float reach=1) {
        float out=ease(u/.24f)*ease((1-u)/.26f),rise=ease((u-.26f)/.46f);
        p.tongue=std::max(p.tongue,reach*k*out);
        p.lick+=k*out*(-.85f+1.35f*rise);
        p.jaw=std::max(p.jaw,k*(.16f+.34f*out));
        return -std::cos(2*pi*(u-.22f))*k;
    }
    static float cycle(float x) {return x-std::floor(x);}
    void fold(float u,float height,float face=Den::heading) {
        Den{face,height}.pose(scene,u);
    }

    // The larger leaves, grouped by theme in the leaf_*.hpp headers.
    void yawn(),lickPaw(),washFace(),groom(),shake(),scratch();
    void breath(),sit(),loaf(),curled(),sprawl(),stretch(),knead();
    void look(),sniff(),explore(),curious();
    void shy(),puff(),rub(),waitPet(),slack(),resume();
    void tailPlay(),tailPounce(),pounce();
    void workDesk(),trackMouse();
};
} // namespace paw::npr
