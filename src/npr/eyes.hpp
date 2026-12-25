#pragma once
#include "motion.hpp"
#include "../behavior.hpp"

namespace paw::npr {
// What the lids and the light in the eyes say during a behaviour. Closing the
// eyes stays with the behaviour itself, the pupils with pupil.hpp. Lids cannot
// do without a reason: every expression here names what the cat feels.
inline void express(EyeShape& e,Behavior action,float t) {
    using B=Behavior;
    auto window=[t](float a,float b,float c,float d) {
        return ease((t-a)/(b-a))*ease((d-t)/(d-c));
    };
    const float hold=window(0,.24f,.72f,1),lead=window(0,.14f,.70f,.94f);
    switch(action) {
    case B::Breath: e.smile+=.30f*window(.45f,.70f,.80f,1);break;
    case B::EarFlick: e.wide+=.7f*window(.05f,.22f,.50f,.95f);break;
    case B::Yawn:
        // Squeezed shut, and watery afterwards.
        e.smile+=.75f*window(.16f,.40f,.66f,.84f);
        e.spark+=.9f*window(.78f,.86f,.92f,1);break;
    case B::LickPaw: e.smile+=.35f*lead;break;
    case B::WashFace: e.smile+=.65f*window(.08f,.24f,.80f,.95f);break;
    case B::Groom: e.smile+=.45f*lead;break;
    case B::Shake: e.smile+=.6f*window(.02f,.14f,.60f,.78f);e.wide+=window(.74f,.84f,.90f,1);break;
    case B::Scratch: e.smile+=.95f*lead;break;
    case B::Sit: e.smile+=.45f*window(.52f,.68f,.76f,.95f);break;
    case B::Lie: e.smile+=.30f*window(.60f,.82f,.88f,1);break;
    case B::Loaf: e.smile+=.30f*window(.05f,.30f,.78f,1);break;
    case B::Curl: case B::SideRest: e.smile+=.25f*hold;break;
    case B::Roll: e.smile+=.35f*hold;e.spark+=window(.26f,.42f,.60f,.78f);e.wide+=.5f*window(.30f,.44f,.58f,.72f);break;
    // One eye opens before the other.
    case B::Wake: e.wink+=.85f*window(.03f,.12f,.24f,.40f);break;
    case B::Stretch: e.smile+=window(.28f,.48f,.64f,.80f);break;
    case B::Look:
        // Wide at each new thing, then a closer look.
        e.wide+=.8f*window(.04f,.12f,.17f,.30f)+.8f*window(.48f,.56f,.61f,.74f);
        e.smile+=.22f*(window(.22f,.30f,.36f,.44f)+window(.64f,.70f,.76f,.86f));break;
    case B::Sniff: e.cross+=.75f*window(.10f,.24f,.70f,.88f);e.wide+=.8f*lead;break;
    case B::TrackMouse: e.wide+=.5f*hold;e.spark+=.6f*hold;break;
    case B::Explore: e.wide+=.7f*window(.12f,.20f,.30f,.40f)+.7f*window(.48f,.56f,.64f,.72f);e.spark+=.4f*hold;break;
    // Low and intent: both lids close in on wide pupils.
    case B::Crawl: e.wide-=.30f*hold;e.smile+=.28f*hold;break;
    case B::TailPlay:
        e.wide+=.8f*window(0,.12f,.76f,.95f);e.spark+=.8f*window(.04f,.18f,.76f,.95f);break;
    case B::TailPounce:
        e.wide+=-.35f*window(.04f,.18f,.34f,.40f)+window(.38f,.44f,.62f,.86f);
        e.smile+=.35f*window(.04f,.18f,.34f,.40f);break;
    case B::Pounce:
        e.wide+=-.35f*window(.04f,.18f,.36f,.43f)+window(.41f,.48f,.80f,1);
        e.smile+=.35f*window(.04f,.18f,.36f,.43f);e.spark+=.8f*window(.74f,.82f,.90f,1);break;
    case B::Knead: e.smile+=.85f*window(.04f,.24f,.76f,.97f);break;
    case B::KeyPlay: case B::MousePlay: e.wide+=.6f*hold;e.spark+=.6f*hold;break;
    case B::Tilt:
        e.wide+=window(.03f,.16f,.40f,.52f)+.7f*window(.54f,.66f,.80f,.98f);
        e.spark+=.9f*window(.04f,.20f,.80f,1);break;
    case B::TailUp: e.smile+=.95f*window(.20f,.44f,.68f,.92f);e.spark+=.7f*lead;break;
    case B::Shy: {
        // Soft lids from below, never a scowl. The peek is all eyes.
        float peek=window(.46f,.55f,.62f,.72f);
        e.smile+=.55f*hold*(1-peek);e.wide+=.6f*hold+.5f*peek;e.spark+=.5f*hold+.5f*peek;break;
    }
    case B::TailFlick: e.wide-=.55f*lead;break;
    case B::EarsBack: e.wide-=.35f*hold;break;
    case B::Puff: e.wide+=1.2f*window(0,.06f,.45f,1);break;
    case B::Rub: e.smile+=window(.02f,.20f,.82f,1);break;
    case B::SlowBlink: e.smile+=.55f*window(0,.36f,.62f,1);break;
    case B::WaitPet: e.wide+=.7f*lead;e.spark+=window(.04f,.22f,.80f,1);break;
    // One lid gives in before the other.
    case B::Slack: e.wink-=.30f*window(.10f,.34f,.74f,.86f);break;
    case B::Daydream: e.wide-=.22f*hold;e.spark+=.35f*hold;break;
    case B::Observe:
        e.wide+=-.30f*window(0,.12f,.28f,.38f)+.6f*window(.34f,.44f,.80f,1);
        e.smile+=.28f*window(0,.12f,.28f,.38f);break;
    case B::Resume: e.wide+=.8f*window(.44f,.56f,.68f,.92f);break;
    default: break;
    }
}
} // namespace paw::npr
