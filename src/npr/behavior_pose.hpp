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
// Layer onto a fresh route sample. All windows have zero speed at their ends.
// Channels never share one envelope. The eyes start, the head follows and
// the body and tail arrive last, so a pose settles instead of switching on.
inline void perform(Scene& scene,Behavior action,float t,const Style& style={}) {
    using B=Behavior;
    auto& p=scene.pose;
    auto window=[&](float a,float b,float c,float d) {
        return ease((t-a)/(b-a))*ease((d-t)/(d-c));
    };
    // While a leaf dwells the envelopes stand still and only its rhythm runs.
    // Whatever moves then must repeat within dwell(action).period.
    const float run=t+style.lap;
    // The rhythm repeats, the way it is played does not. Flow never jumps back,
    // so irregularities drawn from it carry on from lap to lap.
    const float period=dwell(action).period;
    const float flow=run+style.laps*period;
    auto vary=[&](float every,uint32_t channel) {return murmur(style.whim+flow/every,channel);};
    // Zero until the dwell has gone on for some laps, for what only a long one shows.
    auto after=[&](float laps) {
        return period>0?ease(style.laps+style.lap/period-laps):0.f;
    };
    auto wave=[&](float cycles,float delay=0) {return std::sin(2*pi*(cycles*run-delay));};
    // For the head and the body. Paws, lids and the jaw keep the plain window.
    auto carried=[&](float a,float b,float c,float d) {
        return arrive((t-a)/(b-a))*(1-arrive((t-c)/(d-c)));
    };
    float hold=carried(0,.28f,.72f,1);
    float lead=carried(0,.20f,.66f,.92f),late=carried(.08f,.38f,.74f,1);
    // Steps to and from a short outing, on an even clock.
    float outing=std::clamp(std::min(t,1-t)/.34f,0.f,1.f);
    express(p.eyes,action,t);
    // Reserve headroom before a pronounced tilt or a raised tail.
    switch(action) {
    case B::Breath: case B::Yawn: case B::Scratch: case B::KeyPlay: case B::MousePlay:
    case B::Tilt: case B::WaitPet: case B::Observe:
        scene.margin=.06f*hold;
        break;
    case B::Pounce: scene.margin=.11f*hold;break;
    case B::Roll: scene.margin=.13f*window(0,.24f,.76f,1);break;
    case B::Rub: scene.margin=.03f*hold;break;
    default: break;
    }
    float beat=.5f-.5f*wave(4,-.25f);
    auto eyes=[&](float x){p.blink=std::max(p.blink,std::min(x,1.f));};
    // Pass the swing down the chain, growing towards the tip.
    auto tail=[&](float cycles,float sweep,float curl) {
        for(int i=0;i<6;i++) {
            p.tail[i].sweep+=sweep*(cycles?(.45f+.17f*i)*wave(cycles,.075f*i):.7f+.12f*i);
            // Seated, sweep is mostly depth. Curl shows the swing from the front.
            p.tail[i].curl+=curl+(cycles?.4f*sweep*(.45f+.17f*i)*wave(cycles,.075f*i+.15f)*(1-p.tail[i].unfold):0);
        }
    };
    // Hold a forepaw against the head. The hold is given in the rest space of
    // the skull and read once the head channels are set, so contact follows
    // every nod. Swing the paw out in front of the thigh on its way.
    struct Hold {Vec sole,back,toes;};
    auto merge=[](Hold a,Hold b,float t) {
        return Hold{blend(a.sole,b.sole,t),blend(a.back,b.back,t),blend(a.toes,b.toes,t)};
    };
    auto carry=[&](int i,Hold hold,float k,Vec elbow) {
        HeadFrame head(p);
        auto& a=p.articulation[i];
        a.presentPad=k;a.groom=1;
        a.back=unit(head.turn(hold.back));a.toes=unit(head.turn(hold.toes));a.elbow=elbow;
        // Rise clear of the keys before reaching out over them.
        float out=6.75f*k*k*(1-k);
        p.paw[i]=blend(p.paw[i],head.point(hold.sole)+Vec{0,12,0},k)+Vec{(i?1:-1)*2*out,0,26*out};
        for(auto& toe:a.toe) toe.curl+=.16f*k;
    };
    // One lap: reach down, draw the tongue up over the fur and flick it back in.
    // Returns the nod that goes with it, from -1 at the bottom to 1 at the top.
    auto lick=[&](float u,float k,float reach=1) {
        float out=ease(u/.24f)*ease((1-u)/.26f),rise=ease((u-.26f)/.46f);
        p.tongue=std::max(p.tongue,reach*k*out);
        p.lick+=k*out*(-.85f+1.35f*rise);
        p.jaw=std::max(p.jaw,k*(.16f+.34f*out));
        return -std::cos(2*pi*(u-.22f))*k;
    };
    auto cycle=[](float x) {return x-std::floor(x);};
    auto fold=[&](float u,float height,float face=Den::heading) {
        Den{face,height}.pose(scene,u);
    };
    switch(action) {
    case B::None: case B::Count: case B::Approach: case B::Return: break;
    case B::Breath: {
        // A sigh. Fill slowly, drop the shoulders and let the head sink.
        float in=window(0,.42f,.48f,.80f),out=window(.50f,.74f,.78f,1);
        p.breath+=2.6f*in-.8f*out;p.shoulder+=.045f*in-.015f*out;
        p.nod+=.07f*out-.06f*in;p.lean+=3*out;eyes(.45f*out);
        break;
    }
    case B::Blink: eyes(window(.12f,.34f,.42f,.92f));break;
    case B::EarFlick:
        // Twice in quick succession, then the other ear once.
        p.ears[0]+=1.7f*window(0,.13f,.16f,.32f)+1.1f*window(.27f,.38f,.41f,.60f);
        p.ears[1]+=1.2f*window(.46f,.60f,.65f,1);
        p.tilt+=.05f*window(.05f,.30f,.40f,.95f);break;
    case B::Yawn: {
        // Tuck the chin, stretch up into the yawn, then smack the lips.
        float tuck=window(0,.14f,.16f,.38f),open=window(.16f,.46f,.62f,.78f);
        float smack=window(.84f,.89f,.90f,.96f)+.7f*window(.92f,.955f,.96f,1);
        p.jaw=open+.26f*smack;
        // The tip of the tongue wets the lips.
        p.tongue=std::max(p.tongue,.42f*window(.835f,.88f,.90f,.95f));p.lick+=.5f*window(.86f,.90f,.91f,.95f);
        p.nod+=.13f*tuck-.34f*open+.09f*window(.74f,.87f,.90f,1);
        p.lean+=9*open-4*tuck;p.squash+=.05f*tuck-.055f*open;p.tilt+=.10f*open;
        // The stretch trembles at its peak.
        float shiver=window(.42f,.50f,.58f,.66f)*wave(27);
        p.nod+=.007f*shiver;p.tilt+=.006f*shiver;
        p.neck.y+=3*open;p.breath+=1.6f*open;
        for(auto& ear:p.ears) ear-=1.7f*open;
        for(int i=0;i<2;i++) for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.12f*(j-1.5f)*open;
        eyes(window(.12f,.34f,.72f,.96f));
        break;
    }
    case B::LickPaw: {
        // Hold the paw below the chin and bring the tongue to it. Four long
        // strokes, a short look at the result, then two more.
        float raise=window(0,.17f,.85f,1);
        float first=window(.15f,.19f,.53f,.55f),second=window(.62f,.65f,.81f,.83f);
        float u=t<.58f?cycle((run-.15f)/.10f+.11f*vary(.10f,1)):cycle((t-.62f)/.105f);
        // During a long wash it stops now and then to look the paw over.
        float muse=ease((vary(.45f,2)-.30f)/.30f)*after(2);
        float size=.86f+.20f*vary(.10f,3);
        float stroke=size*lick(u,std::max(first,second)*(1-muse));
        float rest=std::max(window(.52f,.58f,.60f,.66f),.8f*muse);
        p.nod+=(.26f-.075f*stroke-.16f*rest)*lead;p.lean+=(4-2*stroke)*lead;
        p.neck.y-=(6-4*rest)*lead;p.squash+=.04f*late;p.tilt+=(.12f+.04f*stroke)*lead;p.yaw-=(.16f-.05f*vary(.23f,4))*lead;p.tilt+=.05f*vary(.31f,5)*lead;
        p.balance+=6*late;p.bend+=.05f*late;p.twist-=.06f*late;
        eyes(lead*(.92f-.55f*rest));
        carry(0,{{-10+2.5f*vary(.17f,6),126,114},{-.55f,-.30f,.85f},{.20f,1,.30f}},raise,{-.9f,-.7f,.1f});
        // Spread the toes to get at the fur between them.
        for(int j=0;j<4;j++) p.articulation[0].toe[j].splay+=.10f*(j-1.5f)*raise*(.5f+.5f*vary(.19f,7));
        break;
    }
    case B::WashFace: {
        // Wet the paw, then wipe from the brow to the muzzle three times. It
        // leaves the fur on the way back up.
        // In a long wash the paw goes back to the tongue every few wipes.
        float again=ease((vary(.62f,1)-.05f)/.55f)*after(1)*window(.30f,.42f,.70f,.84f);
        float raise=window(0,.15f,.84f,1),wet=std::max(1-ease((t-.29f)/.07f),again);
        float stroke=lick(again>0?cycle((run-.13f)/.0775f):cycle((t-.13f)/.09f),
                          std::max(window(.12f,.16f,.29f,.31f),ease((again-.7f)/.3f)));
        // Down is a firm drag, up a quick return. Some wipes stop short.
        float wash=window(.30f,.38f,.80f,.90f)*(1-again),turn=2*pi*((run-.36f)/.155f+.05f*vary(.155f,2));
        turn-=.28f*std::sin(turn);
        float low=wash*(.5f-.5f*std::cos(turn))*(.90f+.10f*vary(.155f,3)),away=wash*std::max(0.f,-std::sin(turn));
        p.tilt-=(.10f*lead+.17f*wash*(1-low));p.nod+=(.24f-.07f*stroke)*lead-.10f*wash*(1-low);
        p.yaw+=(.14f+.08f*low)*lead;p.balance-=7*late;p.neck.y-=4*lead;
        p.ears[1]-=.9f*wash*(1-low);eyes(window(.06f,.20f,.82f,.95f));
        // Each wipe starts somewhere else between the brow and the ear.
        float up=vary(.155f,4);
        Hold brow{{46+4*up,226+6*up,90-5*up},{.45f,.10f,1},{-.50f,.85f,-.1f}},cheek{{30,163,99},{.30f,-.25f,1},{-.75f,.62f,.1f}};
        auto wipe=merge(brow,cheek,low);
        wipe.sole=wipe.sole+Vec{9,0,17}*away;
        carry(1,merge(wipe,{{10,126,114},{.55f,-.30f,.85f},{-.20f,1,.30f}},wet),raise,{.9f,-.65f,.25f});
        break;
    }
    case B::Groom: {
        // Long licks up the shoulder, with the torso curving out to meet them.
        float stroke=(.88f+.20f*vary(.12f,1))*lick(cycle((run-.20f)/.12f+.10f*vary(.12f,2)),window(.18f,.23f,.78f,.81f),.72f);
        // Work along the shoulder instead of on one spot.
        float place=vary(.33f,3);
        p.yaw+=(.68f+.05f*place)*hold;p.nod+=(.34f-.09f*stroke+.025f*place)*hold;p.balance-=9*late;
        p.twist-=.16f*late;p.bend-=(.09f+.02f*stroke)*late;
        p.neck=p.neck+Vec{8,0,5}*hold;p.tilt-=(.10f-.05f*stroke)*hold;
        p.lean-=4*hold;eyes(lead);
        p.ears[1]-=.6f*lead;tail(1/.48f,.16f*late,0);break;
    }
    case B::Shake: {
        // The twist starts at the nose and runs out along the tail.
        float swing=window(.10f,.22f,.42f,.94f);
        p.nod+=.18f*window(0,.13f,.60f,.95f);eyes(window(.02f,.12f,.74f,.98f));
        p.yaw-=.42f*wave(5)*swing;p.tilt+=.30f*wave(5,.10f)*swing;
        p.twist-=.16f*wave(5,.16f)*swing;p.bend+=.05f*wave(5,.22f)*swing;
        p.balance+=7*wave(5,.20f)*swing;
        for(int i=0;i<2;i++) p.ears[i]+=(i?1.1f:-1.1f)*wave(5,.18f)*swing;
        tail(5,.40f*swing,0);
        // A last little flick of the ears once the head is still.
        p.ears[0]+=.8f*window(.86f,.90f,.91f,1);
        break;
    }
    case B::Scratch: {
        // Rub behind the cheek with the pad, leaning the head into it. Two bouts,
        // with a moment to enjoy the first.
        float bout=window(.14f,.24f,.42f,.48f)+window(.53f,.60f,.74f,.82f);
        float rub=.5f+.5f*std::sin(2*pi*(9*run+.12f*vary(.11f,1)))*bout*(.85f+.15f*vary(.11f,2));
        p.tilt+=(.30f+.05f*rub)*lead;p.nod+=.10f*lead;p.balance+=8*late;
        p.bend+=.08f*late;p.neck.x-=4*lead;p.yaw+=.10f*lead;
        p.tilt+=.05f*window(.44f,.51f,.54f,.62f);
        p.ears[0]-=(.8f+.6f*rub)*lead;p.ears[1]-=.5f*late;eyes(lead);
        Hold low{{-68,176,74},{-.75f,-.15f,.8f},{.15f,1,.1f}},high{{-64,206,72},{-.75f,.05f,.8f},{.25f,1,-.05f}};
        carry(0,merge(low,high,rub),window(0,.20f,.80f,1),{-.8f,-.7f,.3f});
        break;
    }
    case B::Sit: {
        // Shuffle the rump into place, drop the weight and sigh into it.
        float raise=window(0,.20f,.40f,.62f),drop=window(.50f,.64f,.68f,1);
        p.hip+=.09f*raise;p.lean+=9*raise-4*drop;p.squash+=.09f*drop-.03f*raise;
        p.hipShift+=8*wave(4)*window(.08f,.20f,.44f,.62f);
        p.bend+=.07f*wave(4,.08f)*window(.10f,.22f,.44f,.64f);
        p.nod+=.12f*drop-.05f*raise;eyes(.9f*window(.56f,.68f,.72f,.90f));
        for(int i=0;i<2;i++) p.paw[i].y+=9*std::max(0.f,(i?-1:1)*wave(2))*window(.10f,.22f,.42f,.52f);
        tail(2,.25f*hold,0);
        break;
    }
    case B::Lie:
        fold(t,0);
        p.nod+=.13f*window(0,.20f,.34f,.70f)+.10f*window(.70f,.85f,.88f,1);
        eyes(.5f*window(.62f,.82f,.86f,1));break;
    case B::Wake:
        fold(1-t,0);
        p.nod-=.15f*window(.10f,.36f,.60f,1);
        eyes(.75f*window(0,.10f,.14f,.30f)+.7f*window(.34f,.42f,.45f,.60f));break;
    case B::Loaf: case B::SideRest: case B::Curl: case B::Roll:
        fold(1,0);
        if(action==B::Loaf) {
            // Fold one forepaw under the chest, then the other, and settle
            // the weight over them with a small shuffle.
            for(int i=0;i<2;i++) {
                float k=window(.09f*i,.20f+.09f*i,.80f+.08f*i,.90f+.08f*i);
                p.paw[i]=blend(p.paw[i],{i?20.f:-20.f,12,62},k);
                p.paw[i].y+=36*k*(1-k);
                p.articulation[i].yaw+=(i?-1:1)*.6f*k;
            }
            float loaf=window(.05f,.36f,.76f,1);
            p.gather=.20f*loaf;p.arch=.10f*loaf;p.neck=Vec{0,15,2}*loaf;
            p.hipShift+=5*wave(5)*window(.18f,.26f,.34f,.42f);
            p.breath+=.9f*wave(3)*loaf;
            // Doze off, catch the falling head and give in again.
            float nap=std::pow(window(.34f,.56f,.57f,.62f),1.6f),again=window(.63f,.76f,.84f,1);
            p.nod+=.20f*nap+.15f*again;p.neck.y-=7*(nap+again);p.tilt+=.09f*nap-.06f*again;
            eyes(.5f*loaf+.5f*std::max(nap,again));
            tail(0,.45f*loaf,.10f*loaf);
        } else if(action==B::Curl) {
            // Tuck the paws, close the ring and rest the chin on the tail.
            float tuck=window(0,.20f,.86f,1),wind=window(0,.34f,.70f,1);
            p.coil=wind;
            for(int i=0;i<4;i++) {
                float side=i%2?1.f:-1.f;
                p.paw[i]=blend(p.paw[i],i<2?Vec{side*20,12,86}:Vec{side*24,11,-46},tuck);
                p.articulation[i].pitch+=.3f*tuck;
            }
            p.squash=.30f*wind;p.nod+=.16f*wind;p.neck.y-=5*wind;
            p.yaw-=.10f*wind;p.tilt-=.16f*wind;p.breath+=.9f*wave(3)*wind;
            for(auto& ear:p.ears) ear-=.5f*wind;
            eyes(window(.12f,.40f,.80f,1));
        } else {
            bool belly=action==B::Roll;
            float over=belly?window(0,.40f,.60f,1):window(0,.28f,.72f,1);
            float roll=belly?2.75f:1.42f;
            // The body flops a little too far and rocks back.
            p.bodyRoll=-roll*(over+.05f*(belly?window(.34f,.42f,.43f,.55f):window(.22f,.30f,.31f,.42f)));
            // Loose legs hang out from the flank instead of standing on air.
            p.hip=.26f*over;p.shoulder=.24f*over;
            for(int i=0;i<4;i++) {
                float side=i%2?1.f:-1.f;
                auto& paw=p.paw[i];
                paw=blend(paw,i<2?Vec{side*22,12,60+side*8}:Vec{side*22,14-side*3,-70+side*12},over);
                p.articulation[i].pitch+=.40f*over;
                for(auto& toe:p.articulation[i].toe) toe.curl+=.35f*over;
            }
            p.tilt+=(belly?1.05f:.62f)*over;p.yaw-=.30f*over;
            // Once on its back it turns the face to the viewer.
            // The forepaws curl up on the chest to make room for it.
            if(belly) {
                float face=window(.28f,.45f,.57f,.74f);
                p.yaw+=.70f*face;
                for(int i=0;i<2;i++) {p.paw[i].z-=16*face;p.articulation[i].pitch+=.10f*face;}
            }p.nod+=.10f*over;
            p.breath+=.9f*wave(3)*over;
            eyes(belly?.55f*over:over);
            if(belly) {
                // Wriggle on the spine and bat at the air.
                float play=window(.34f,.46f,.56f,.68f);
                p.bend+=(.27f+.07f*vary(.08f,1))*wave(3)*play;p.yaw+=.22f*wave(3,.1f)*play;
                for(int i=0;i<2;i++) p.paw[i].z+=14*std::max(0.f,(i?1:-1)*wave(4,.03f*i))*play*(.8f+.3f*vary(.07f,2+i));
            }
        }
        break;
    case B::Stretch: {
        // Bow deep over the forepaws, hold, then come up slowly.
        fold(outing,0);
        float reach=window(.30f,.50f,.64f,.78f);
        p.hip+=.72f*window(.24f,.44f,.62f,.80f);p.lean+=13*hold+1.2f*wave(9)*reach;p.nod-=.17f*reach;
        for(auto& ear:p.ears) ear-=1.1f*reach;
        for(int i=0;i<2;i++) for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.13f*(j-1.5f)*reach;
        eyes(reach);tail(0,0,.34f*late);
        break;
    }
    case B::Look: {
        // Glance, hold and glance back. The eyes arrive before the head.
        auto glance=[&](float u,float quick=1) {
            auto to=[&](float a,float b){return arrive((u-a)/((b-a)*quick));};
            return .9f*to(.06f,.19f)-1.75f*to(.40f,.57f)+.85f*to(.78f,.93f);
        };
        float turn=glance(t);
        // The eyes leap ahead and roll back as the head catches up with them.
        p.gazeX+=1.05f*glance(t+.03f,.35f)-.62f*turn;p.yaw+=.70f*turn;p.tilt-=.10f*turn;
        p.twist+=.20f*glance(t-.05f);p.balance+=5*glance(t-.06f);p.neck.y+=3*std::abs(turn);
        p.ears[0]+=.35f*std::abs(turn);p.ears[1]+=.35f*std::abs(turn);
        eyes(.9f*window(.40f,.46f,.47f,.55f));
        break;
    }
    case B::Sniff: {
        // Work from one side to the other.
        auto glide=[](float u) {return (ease((u-.10f)/.18f)-2*ease((u-.44f)/.16f)+ease((u-.80f)/.15f));};
        float whiff=(.35f*std::max(0.f,wave(7))+.45f*std::max(0.f,wave(14)))*(1+.4f*vary(.07f,1))*(window(.14f,.22f,.40f,.50f)+window(.54f,.60f,.72f,.80f));
        p.lean+=17*hold+4*whiff;p.nod+=.20f*lead-.07f*whiff;p.squash+=.04f*hold;
        p.yaw+=.22f*glide(t);p.twist+=.08f*glide(t-.04f);p.tilt+=.08f*late;
        for(auto& ear:p.ears) ear+=.35f*lead;
        break;
    }
    case B::TrackMouse: {
        float x=float(scene.pointer.x),y=float(scene.pointer.y);
        p.gazeX+=(x-p.gazeX)*hold;
        p.gazeY+=(y-p.gazeY)*hold;
        p.yaw+=(.62f*x-p.yaw)*hold;
        p.nod+=(.26f*y-p.nod)*hold;
        p.lean+=8*hold;
        break;
    }
    case B::Explore: case B::Crawl:
        fold(outing,action==B::Crawl?.23f:.67f);
        {
            // Turn to one thing after another and take a moment over each. A cat
            // that sweeps its head about evenly looks like a lamp.
            auto to=[&](float a,float b,float u) {return arrive((u-a)/(b-a));};
            auto scan=[&](float u,float quick=1) {
                return .38f*to(.12f,.12f+.09f*quick,u)-.20f*to(.31f,.31f+.06f*quick,u)-.80f*to(.45f,.45f+.11f*quick,u)
                       +.25f*to(.66f,.66f+.06f*quick,u)+.37f*to(.80f,.80f+.11f*quick,u);
            };
            float turn=scan(t);
            p.yaw+=.80f*turn;p.gazeX+=1.1f*scan(t+.012f,.35f)-.5f*turn;
            p.twist+=.12f*scan(t-.03f);p.tilt-=.08f*turn;
            // A closer look at the floor between two of them.
            float down=carried(.37f,.42f,.445f,.50f)+.8f*carried(.70f,.75f,.77f,.83f);
            p.nod+=.10f*lead+.10f*down;p.gazeY+=.3f*down;
            for(int i=0;i<2;i++) p.ears[i]+=.5f*carried(.28f+.03f*i,.33f+.03f*i,.38f,.46f)+.4f*carried(.63f,.67f,.71f,.80f);
            eyes(.9f*window(.455f,.475f,.480f,.505f));
        }
        tail(3,.20f*hold,0);
        // Shift from foot to foot in the order of a walk, one paw at a time.
        for(int i=0;i<4;i++) {
            constexpr float order[]={.25f,.75f,0,.5f};
            float u=cycle(4*t-order[i]-.4f),beat=ease(u/.34f);
            float swing=4*beat*(1-beat)*window(.35f,.42f,.58f,.65f);
            p.paw[i].y+=13*swing;
            p.paw[i].z+=9*swing*(1-2*beat);
            p.articulation[i].pitch+=.35f*swing*(1-beat);
            for(auto& toe:p.articulation[i].toe) toe.curl+=.3f*swing*(1-beat);
            // The weight leaves a foot before it lifts.
            if(i<2) p.balance+=(i?-4:4)*swing;
            else p.hipShift+=(i==3?-4:4)*swing;
        }
        break;
    case B::TailPlay: {
        // Notice the tip, follow it with the eyes and bat at it when it comes
        // round. The body turns so the near paw can reach.
        float pat[3]={window(.24f,.33f,.35f,.44f),window(.42f,.50f,.52f,.60f),window(.62f,.70f,.73f,.84f)};
        float hit=pat[0]+pat[1]+pat[2];
        for(int i=0;i<6;i++) {
            p.tail[i].sweep+=(.75f+.10f*i)*hold+.35f*wave(3,.05f*i)*late;
            p.tail[i].curl-=.16f*hold;
        }
        p.yaw-=(.55f+.05f*wave(3))*lead;p.twist-=.30f*late;p.bend-=.07f*late;
        // The paw and the head draw back before each blow.
        float cock=window(.17f,.24f,.25f,.33f)+window(.36f,.42f,.43f,.50f)+window(.54f,.62f,.63f,.70f);
        p.nod+=(.30f+.05f*hit-.05f*cock)*lead;p.tilt+=(.14f+.05f*cock)*lead;p.balance+=7*late;
        p.gazeX-=(.55f+.25f*wave(3,.02f))*lead;p.gazeY+=.50f*lead;p.attention+=.6f*lead;
        float up=window(.10f,.24f,.84f,.97f);
        p.paw[0]=blend(p.paw[0],{-66+7*pat[1],40-22*hit+7*cock,58-3*cock},up);
        p.articulation[0].pitch+=(.40f-.55f*hit)*up;
        for(auto& toe:p.articulation[0].toe) toe.curl+=(.34f-.40f*hit)*up;
        p.ears[0]+=.6f*lead;p.ears[1]+=.4f*lead;
        break;
    }
    case B::TailPounce: {
        // Gather over the haunches, wiggle and drop both paws on the tail.
        float crouch=window(0,.20f,.36f,.46f),strike=window(.38f,.50f,.70f,.92f);
        for(int i=0;i<6;i++) {
            p.tail[i].sweep+=(.75f+.10f*i)*window(0,.22f,.80f,1);
            p.tail[i].curl-=.16f*hold;
        }
        p.squash+=.08f*crouch+.05f*window(.50f,.56f,.60f,.80f);p.lean+=10*strike-8*crouch;
        p.hipShift+=6*wave(8)*window(.10f,.18f,.30f,.40f);
        p.yaw-=.52f*lead;p.twist-=.32f*strike+.10f*crouch;p.bend-=.08f*strike;
        p.nod+=.30f*crouch+.30f*strike;p.gazeX-=.45f*lead;p.gazeY+=.45f*lead;
        p.attention+=lead;
        for(int i=0;i<2;i++) {
            float a=ease((t-.39f-.03f*i)/.13f)*ease((.93f-.05f*i-t)/.16f);
            p.paw[i]=blend(p.paw[i],i?Vec{18,12,57}:Vec{-52,12,55},a);
            p.paw[i].y+=(i?26:34)*4*a*(1-a);
        }
        for(auto& ear:p.ears) ear+=.5f*lead-.9f*crouch;
        eyes(.6f*window(.60f,.68f,.72f,.82f));
        break;
    }
    case B::Knead: {
        // Push from the shoulder. The weight arrives after the paw and the
        // whole back rocks with it.
        for(int i=0;i<2;i++) {
            float k=window(0,.28f,.72f,1)*std::max(0.f,(i?1:-1)*std::sin(2*pi*(4*run+.035f*vary(.125f,1))))*(.82f+.24f*vary(.125f,2+i));
            // The paw that bears down opens its toes into the cushion.
            float push=window(0,.28f,.72f,1)*std::max(0.f,(i?-1:1)*wave(4));
            for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.10f*(j-1.5f)*push;
            p.paw[i].y+=24*k;p.paw[i].z-=5*k;p.articulation[i].pitch+=.42f*k;
            for(auto& toe:p.articulation[i].toe) toe.curl+=.48f*k;
        }
        p.balance-=7*wave(4,.07f)*hold;p.bend-=.07f*wave(4,.09f)*hold;
        p.twist+=.06f*wave(4,.05f)*hold;p.tilt+=.06f*wave(2,.1f)*hold;
        p.nod+=(.10f+(.04f+.02f*vary(.125f,4))*wave(8,.1f)+.04f*vary(.6f,5))*lead;p.neck.y-=4*lead;p.tilt+=.05f*vary(.8f,6)*lead;
        eyes(window(.06f,.26f,.74f,.95f)*(1-.5f*window(.44f,.50f,.54f,.62f)));tail(2,.22f*late,0);
        for(auto& ear:p.ears) ear-=.35f*late;
        break;
    }
    case B::Type: case B::KeyPlay: case B::MousePlay:
        // The arm is at its full length, so nothing may carry past the goal.
        hold=window(0,.28f,.72f,1);
        for(int i=0;i<2;i++) {
            bool mouse=action==B::MousePlay;
            if(action!=B::Type && (i==Bench::mouseHand)!=mouse) continue;
            Key key=scene.bench.board->like({3,i?3:9});
            Vec target=Bench::key(key,*scene.bench.board);
            float land=window(.22f,.32f,.68f,.78f);
            float strike=window(.32f,.38f,.62f,.68f)*(i?1-beat:beat);
            float drop=Bench::stroke*strike;
            if(mouse) {
                scene.grip=land;
                Vec slide=Vec{-6*wave(3),0,8*wave(1)}*window(.32f,.42f,.58f,.68f);
                scene.bench.mouse=Bench::mouseRest+slide;
                scene.bench.mouseYaw=MouseShape::swing*slide.x;
                target=MouseShape::contact(scene.bench);
                MouseShape::hold(p.articulation[i],scene.bench,land);
                p.balance-=18*hold;p.bend-=.12f*hold;p.twist-=.16f*hold;p.yaw-=.24f*hold;drop=0;
            } else {
                scene.bench.press[i]={key,drop};
                if(action==B::KeyPlay) p.tilt-=.39f*hold;
            }
            auto& foot=p.paw[i];
            foot=blend(foot,target,window(.10f,.30f,.70f,.90f));
            foot.y=12+34*window(0,.13f,.87f,1)-(34-target.y)*land-drop;
            p.articulation[i].support=target.y*land;
            p.articulation[i].travel=drop;
        }
        break;
    case B::Pounce: {
        // Sink, wiggle the rump, then release. Land soft and look up.
        float crouch=window(0,.20f,.38f,.48f),spring=window(.42f,.54f,.57f,.72f);
        float land=window(.66f,.75f,.78f,1);
        p.nod+=.24f*crouch-.26f*spring+.16f*land;
        p.squash+=.13f*crouch-.08f*spring+.11f*land;
        p.lean+=20*spring-12*crouch+7*land;p.shoulder+=.12f*spring;p.neck.y+=2*spring;
        p.hipShift+=7*wave(11)*window(.12f,.20f,.32f,.41f);
        p.bend+=.05f*wave(11,.15f)*window(.12f,.20f,.32f,.41f);
        tail(5,.34f*crouch,0);
        for(auto& ear:p.ears) ear+=.9f*spring-.8f*crouch-.4f*land;
        for(int i=0;i<2;i++) {
            float up=window(.42f+.015f*i,.54f,.56f,.70f+.02f*i);
            p.paw[i].y+=40*up;p.paw[i].z+=5*up;
            p.articulation[i].pitch-=.25f*up;
            for(int j=0;j<4;j++) p.articulation[i].toe[j].splay+=.14f*(j-1.5f)*up;
        }
        p.attention+=std::max(crouch,spring);
        eyes(.7f*window(.68f,.74f,.76f,.86f));
        break;
    }
    case B::Tilt: {
        // One curious tilt, then a smaller one to double-check. The shoulders
        // lean a little the other way.
        float first=carried(.03f,.20f,.46f,.62f),second=carried(.52f,.68f,.80f,.98f);
        p.tilt+=.50f*first-.32f*second;p.nod-=.05f*lead;
        p.bend+=.07f*window(.08f,.28f,.48f,.68f)-.05f*window(.58f,.74f,.82f,1);
        p.neck.x+=5*first-3*second;p.yaw+=.10f*first-.08f*second;
        p.ears[0]+=.7f*first-.3f*second;p.ears[1]+=.7f*second-.3f*first;p.attention+=.8f*lead;
        eyes(window(.44f,.50f,.51f,.58f));
        break;
    }
    case B::TailUp:
        // Straight up with a soft hook, and a happy quiver.
        raiseTail(p,hold);
        for(int i=2;i<6;i++) p.tail[i].sweep+=.10f*wave(11,.03f*i)*window(.28f,.38f,.62f,.76f);
        p.nod-=.08f*lead;p.squash-=.03f*lead;p.tilt+=.07f*late;eyes(window(.34f,.50f,.62f,.80f));break;
    case B::Shy: {
        // Look away first. Peek back once before facing you again.
        float peek=carried(.46f,.53f,.62f,.74f);
        p.gazeX-=(.8f-1.3f*peek)*lead;p.gazeY+=(.38f-.60f*peek)*lead;
        p.nod+=(.27f-.07f*peek)*hold;p.yaw-=(.38f-.12f*peek)*hold;p.tilt+=.12f*late;
        for(auto& ear:p.ears) ear-=.9f*hold;
        eyes(.10f*hold*(1-peek));tail(0,.35f*late,0);
        break;
    }
    case B::TailFlick:
        tail(3,(.88f+.22f*vary(.17f,1))*hold,.20f*hold);
        for(auto& ear:p.ears) ear-=.7f*lead;
        eyes(.28f*lead);p.gazeX+=.35f*lead;break;
    case B::EarsBack:
        for(int i=0;i<2;i++) p.ears[i]-=2.5f*(i?hold:lead);
        p.nod+=.11f*hold;p.lean-=7*late;p.squash+=.05f*late;p.yaw-=.12f*late;
        p.gazeX+=.30f*lead;eyes(.42f*late);break;
    case B::Puff: {
        // A sudden start and a slow recovery.
        float start=window(0,.10f,.40f,1);
        p.fluff=start;p.squash-=.07f*start;p.lean-=9*start;p.nod-=.08f*start;p.arch+=.5f*start;
        for(auto& ear:p.ears) ear-=1.1f*start;
        p.attention+=start;raiseTail(p,.75f*start);
        p.balance+=1.6f*wave(14)*window(.10f,.16f,.30f,.44f);
        break;
    }
    case B::Rub: {
        // A slow figure of eight, cheek first.
        // Linger where the cheek presses on.
        auto press=[&](float delay) {float s=wave(1,delay);return s*(1.4f-.4f*s*s);};
        p.lean+=18*hold;p.tilt+=.40f*press(0)*hold;p.balance-=14*press(.05f)*hold;
        p.yaw+=.20f*wave(2,.12f)*hold;p.nod+=.08f*wave(2)*hold;
        for(auto& ear:p.ears) ear-=.7f*hold;
        eyes(window(.04f,.24f,.80f,1));break;
    }
    case B::SlowBlink:
        eyes(window(0,.39f,.58f,1));p.nod+=.09f*late;p.tilt+=.06f*late;break;
    case B::WaitPet: {
        float glance=window(.40f,.52f,.62f,.76f);
        p.nod-=.17f*lead;p.tilt+=(.20f*carried(.06f,.28f,.48f,.64f)-.12f*glance)*hold;
        p.lean+=5*late;p.attention+=.6f*lead;tail(2,.28f*hold,0);
        eyes(.95f*window(.70f,.78f,.80f,.92f));
        break;
    }
    case B::Slack: {
        // Sag in two steps and catch the chin just before the desk.
        float first=window(.04f,.34f,.80f,1),second=std::pow(window(.42f,.68f,.70f,.76f),1.6f);
        p.nod+=.18f*first+.16f*second;p.lean-=8*first;p.tilt+=.12f*second;
        p.squash+=.07f*first+.03f*second;p.neck.y-=5*first+6*second;p.bend+=.06f*second;
        eyes(std::max(.55f*first,window(.40f,.58f,.72f,.80f)));
        for(auto& ear:p.ears) ear-=.6f*first;
        break;
    }
    case B::Daydream:
        p.gazeX+=.45f*lead;p.gazeY-=.62f*lead;p.yaw+=.34f*hold;p.nod-=.10f*hold;
        p.tilt-=.17f*late;
        eyes(window(.52f,.57f,.59f,.68f));break;
    case B::Observe:
        p.nod-=.11f*lead;p.attention+=lead;p.lean+=4*late;
        p.ears[0]+=.9f*window(.05f,.18f,.34f,.52f)+.4f*late;
        p.ears[1]+=.9f*window(.38f,.52f,.66f,.84f)+.4f*late;break;
    case B::Resume: {
        // Shake off the pause, roll the shoulders and square up.
        float shake=window(.06f,.18f,.30f,.48f);
        p.yaw+=.16f*wave(6)*shake;p.tilt+=.08f*wave(6,.12f)*shake;p.lean+=12*hold;p.nod+=.16f*late;
        p.twist+=.14f*wave(1.5f,.35f)*window(.36f,.52f,.70f,.96f);
        p.paw[1].y+=22*window(.34f,.54f,.62f,.90f);p.articulation[1].pitch+=.35f*window(.34f,.54f,.62f,.90f);
        p.balance-=6*window(.30f,.50f,.62f,.94f);
        break;
    }
    }
}
// Swap left and right. The tail keeps its side, so only seated leaves
// without a prop or a tail target are mirrored.
inline void mirror(Posture& p) {
    std::swap(p.paw[0],p.paw[1]);std::swap(p.paw[2],p.paw[3]);
    std::swap(p.articulation[0],p.articulation[1]);std::swap(p.articulation[2],p.articulation[3]);
    std::swap(p.ears[0],p.ears[1]);
    for(auto& foot:p.paw) foot.x=-foot.x;
    for(auto& a:p.articulation) {
        for(Vec* v:{&a.back,&a.toes,&a.elbow}) v->x=-v->x;
        a.yaw=-a.yaw;a.roll=-a.roll;a.anchorYaw=-a.anchorYaw;
        std::swap(a.toe[0],a.toe[3]);std::swap(a.toe[1],a.toe[2]);
        for(auto& toe:a.toe) toe.splay=-toe.splay;
    }
    for(auto k:{&Posture::balance,&Posture::hipShift,&Posture::yaw,&Posture::tilt,
                &Posture::gazeX,&Posture::twist,&Posture::bend}) p.*k=-(p.*k);
    p.eyes.wink=-p.eyes.wink;
    p.neck.x=-p.neck.x;
}
inline bool symmetric(Behavior b) {
    using B=Behavior;
    return (b>=B::Breath && b<=B::Sit) || b==B::Look || b==B::Sniff || b==B::Knead ||
           b==B::Pounce || b==B::Tilt || b==B::Shy ||
           (b>=B::EarsBack && b<=B::Puff) || (b>=B::Rub && b<=B::WaitPet) ||
           (b>=B::Slack && b<=B::Resume);
}
// These leaves meet a paw, a prop or the pointer. Keep their full reach.
inline bool exact(Behavior b) {
    using B=Behavior;
    return b==B::LickPaw || b==B::WashFace || b==B::Scratch || b==B::Groom || b==B::TrackMouse ||
           (b>=B::Lie && b<=B::Stretch) || (b>=B::Explore && b<=B::TailPounce) ||
           (b>=B::KeyPlay && b<=B::MousePlay) || b==B::Type;
}
// The ears and tail trail the skull and a gesture starts with a small move the
// other way. Differencing the pose keeps both free of state, so replays at any
// refresh rate see the same motion.
inline void behaviorPose(Scene& scene,Behavior action,float t,Style style={},const Cartoon& cartoon={}) {
    // Stretch the clock without moving either end.
    auto clock=[&](float u) {return u-style.sway*std::sin(2*pi*u)/(2*pi);};
    bool flip=style.mirror && symmetric(action);
    auto play=[&](Scene& s,float u) {
        if(flip) mirror(s.pose);
        auto rest=s.pose;
        perform(s,action,clock(std::max(0.f,u)),style);
        if(!exact(action)) {
            for(auto k:{&Posture::yaw,&Posture::nod,&Posture::tilt,&Posture::lean,&Posture::balance,
                        &Posture::hipShift,&Posture::bend,&Posture::twist,&Posture::hip})
                s.pose.*k=rest.*k+(s.pose.*k-rest.*k)*style.vigor*cartoon.exaggeration;
            s.pose.squash=rest.squash+(s.pose.squash-rest.squash)*cartoon.squash;
        }
        if(flip) mirror(s.pose);
    };
    const bool wind=cartoon.anticipation!=0 && !exact(action);
    // Flesh trails by a time, not by a share of the leaf.
    const float second=1000.f/std::max(1,behaviorMs[int(action)]);
    const float trail=std::min(.05f,.11f*second),ahead=std::min(.06f,.15f*second);
    Scene past=scene,older=scene,next=scene;
    play(scene,t);
    play(past,t-trail);
    play(older,t-2*trail);
    if(wind) play(next,std::min(1.f,t+ahead));
    auto& p=scene.pose;
    auto &q=past.pose,&o=older.pose;
    if(Settle::active(p)) return;
    // Let the follow-through run out before the last contact.
    float loose=ease(t/.06f)*ease((1-t)/.12f);
    if(wind) for(auto k:{&Posture::nod,&Posture::lean,&Posture::tilt,&Posture::squash})
        p.*k-=.3f*cartoon.anticipation*loose*(next.pose.*k-p.*k);
    loose*=cartoon.follow;
    float roll=loose*std::clamp(p.tilt-q.tilt,-.12f,.12f),spin=loose*std::clamp(p.yaw-q.yaw,-.15f,.15f);
    float dip=loose*std::clamp(p.nod-q.nod,-.10f,.10f);
    p.ears[0]+=2.2f*roll-1.2f*dip+.8f*spin;
    p.ears[1]+=-2.2f*roll-1.2f*dip-.8f*spin;
    // The far end of the tail still follows what the head did before.
    const float roll2=loose*std::clamp(q.tilt-o.tilt,-.12f,.12f),spin2=loose*std::clamp(q.yaw-o.yaw,-.15f,.15f);
    for(int i=0;i<6;i++) {
        const float k=i/5.f,s=spin+(spin2-spin)*k,r=roll+(roll2-roll)*k;
        p.tail[i].sweep-=.22f*i*s+.10f*i*r;
        p.tail[i].curl+=.10f*i*r*(1-p.tail[i].unfold);
    }
}
} // namespace paw::npr
