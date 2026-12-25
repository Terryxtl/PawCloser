#pragma once
#include "leaf.hpp"
#include "leaf_grooming.hpp"
#include "leaf_resting.hpp"
#include "leaf_curious.hpp"
#include "leaf_moods.hpp"
#include "leaf_playing.hpp"
#include "leaf_desk.hpp"

namespace paw::npr {
// Layer onto a fresh route sample. All windows have zero speed at their ends.
// Channels never share one envelope. The eyes start, the head follows and
// the body and tail arrive last, so a pose settles instead of switching on.
inline void perform(Scene& scene,Behavior action,float t,const Style& style={}) {
    using B=Behavior;
    auto& p=scene.pose;
    Leaf leaf(scene,action,t,style);
    express(p.eyes,action,t);
    // Reserve headroom before a pronounced tilt or a raised tail.
    switch(action) {
    case B::Breath: case B::Yawn: case B::Scratch: case B::KeyPlay: case B::MousePlay:
    case B::Tilt: case B::WaitPet: case B::Observe:
        scene.margin=.06f*leaf.hold;
        break;
    case B::Pounce: scene.margin=.11f*leaf.hold;break;
    case B::Roll: scene.margin=.13f*leaf.window(0,.24f,.76f,1);break;
    case B::Rub: scene.margin=.03f*leaf.hold;break;
    default: break;
    }
    switch(action) {
    case B::None: case B::Count: case B::Approach: case B::Return: break;
    case B::Breath: leaf.breath();break;
    case B::Blink: leaf.eyes(leaf.window(.12f,.34f,.42f,.92f));break;
    case B::EarFlick:
        // Twice in quick succession, then the other ear once.
        p.ears[0]+=1.7f*leaf.window(0,.13f,.16f,.32f)+1.1f*leaf.window(.27f,.38f,.41f,.60f);
        p.ears[1]+=1.2f*leaf.window(.46f,.60f,.65f,1);
        p.tilt+=.05f*leaf.window(.05f,.30f,.40f,.95f);break;
    case B::Yawn: leaf.yawn();break;
    case B::LickPaw: leaf.lickPaw();break;
    case B::WashFace: leaf.washFace();break;
    case B::Groom: leaf.groom();break;
    case B::Shake: leaf.shake();break;
    case B::Scratch: leaf.scratch();break;
    case B::Sit: leaf.sit();break;
    case B::Lie:
        leaf.fold(t,0);
        p.nod+=.13f*leaf.window(0,.20f,.34f,.70f)+.10f*leaf.window(.70f,.85f,.88f,1);
        leaf.eyes(.5f*leaf.window(.62f,.82f,.86f,1));break;
    case B::Wake:
        leaf.fold(1-t,0);
        p.nod-=.15f*leaf.window(.10f,.36f,.60f,1);
        leaf.eyes(.75f*leaf.window(0,.10f,.14f,.30f)+.7f*leaf.window(.34f,.42f,.45f,.60f));break;
    case B::Loaf: leaf.loaf();break;
    case B::Curl: leaf.curled();break;
    case B::SideRest: case B::Roll: leaf.sprawl();break;
    case B::Stretch: leaf.stretch();break;
    case B::Look: leaf.look();break;
    case B::Sniff: leaf.sniff();break;
    case B::TrackMouse: leaf.trackMouse();break;
    case B::Explore: case B::Crawl: leaf.explore();break;
    case B::TailPlay: leaf.tailPlay();break;
    case B::TailPounce: leaf.tailPounce();break;
    case B::Knead: leaf.knead();break;
    case B::Type: case B::KeyPlay: case B::MousePlay: leaf.workDesk();break;
    case B::Pounce: leaf.pounce();break;
    case B::Tilt: leaf.curious();break;
    case B::TailUp:
        // Straight up with a soft hook, and a happy quiver.
        raiseTail(p,leaf.hold);
        for(int i=2;i<6;i++) p.tail[i].sweep+=.10f*leaf.wave(11,.03f*i)*leaf.window(.28f,.38f,.62f,.76f);
        p.nod-=.08f*leaf.lead;p.squash-=.03f*leaf.lead;p.tilt+=.07f*leaf.late;leaf.eyes(leaf.window(.34f,.50f,.62f,.80f));break;
    case B::Shy: leaf.shy();break;
    case B::TailFlick:
        leaf.tail(3,(.88f+.22f*leaf.vary(.17f,1))*leaf.hold,.20f*leaf.hold);
        for(auto& ear:p.ears) ear-=.7f*leaf.lead;
        leaf.eyes(.28f*leaf.lead);p.gazeX+=.35f*leaf.lead;break;
    case B::EarsBack:
        for(int i=0;i<2;i++) p.ears[i]-=2.5f*(i?leaf.hold:leaf.lead);
        p.nod+=.11f*leaf.hold;p.lean-=7*leaf.late;p.squash+=.05f*leaf.late;p.yaw-=.12f*leaf.late;
        p.gazeX+=.30f*leaf.lead;leaf.eyes(.42f*leaf.late);break;
    case B::Puff: leaf.puff();break;
    case B::Rub: leaf.rub();break;
    case B::SlowBlink:
        leaf.eyes(leaf.window(0,.39f,.58f,1));p.nod+=.09f*leaf.late;p.tilt+=.06f*leaf.late;break;
    case B::WaitPet: leaf.waitPet();break;
    case B::Slack: leaf.slack();break;
    case B::Daydream:
        p.gazeX+=.45f*leaf.lead;p.gazeY-=.62f*leaf.lead;p.yaw+=.34f*leaf.hold;p.nod-=.10f*leaf.hold;
        p.tilt-=.17f*leaf.late;
        leaf.eyes(leaf.window(.52f,.57f,.59f,.68f));break;
    case B::Observe:
        p.nod-=.11f*leaf.lead;p.attention+=leaf.lead;p.lean+=4*leaf.late;
        p.ears[0]+=.9f*leaf.window(.05f,.18f,.34f,.52f)+.4f*leaf.late;
        p.ears[1]+=.9f*leaf.window(.38f,.52f,.66f,.84f)+.4f*leaf.late;break;
    case B::Resume: leaf.resume();break;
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
