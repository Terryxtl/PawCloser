#pragma once

namespace paw {
struct AutonomyOptions {
    bool enabled=true,approach=true,quiet=false;
    int frequency=1;
};

// Each leaf has a finite duration. The route controller owns travel to
// and from the rim, including any redirection at stride boundaries.
enum class Behavior {
    None, Breath, Blink, EarFlick, Yawn, LickPaw, WashFace, Groom, Shake, Scratch,
    Sit, Lie, Loaf, SideRest, Curl, Roll, Wake, Stretch,
    Look, Sniff, TrackMouse, Explore, Crawl,
    TailPlay, TailPounce, Knead, KeyPlay, MousePlay, Pounce,
    Tilt, TailUp, Shy, TailFlick, EarsBack, Puff,
    Approach, Rub, SlowBlink, WaitPet, Return,
    Type, Slack, Daydream, Observe, Resume, Count
};
// Nominal milliseconds for one pass without a dwell (travel uses watchdogs).
inline constexpr int behaviorMs[]={
    0,4200,460,900,4200,3900,3900,4400,1300,2900,
    2900,2800,5200,4600,4300,4400,2400,6800,
    4200,3200,3600,8000,7200,
    4200,2200,4800,2400,3000,2400,
    3100,3400,3600,2000,2700,2100,
    12000,4800,3400,4600,12000,
    2400,4400,5000,3800,2600
};
static_assert(sizeof(behaviorMs)/sizeof(int)==int(Behavior::Count));
// Lasting leaves stop their clock at phase `at`, where every envelope is flat.
// Without a period the pose is held for low to high seconds. With one, the
// rhythm goes on for low to high laps, each `period` of the phase long.
struct Dwell {
    float at=0,period=0;
    int low=0,high=0;
    constexpr bool still() const {return high && period==0;}
    constexpr bool loops() const {return period>0;}
};
constexpr Dwell dwell(Behavior b) {
    using B=Behavior;
    switch(b) {
    case B::Loaf: return {.565f,0,30,90};
    case B::SideRest: case B::Curl: return {.5f,0,40,120};
    case B::Daydream: return {.5f,0,10,30};
    case B::Observe: return {.58f,0,10,30};
    case B::LickPaw: return {.42f,.10f,6,20};
    case B::WashFace: return {.5f,.155f,4,12};
    case B::Groom: return {.5f,.48f,2,6};
    case B::Knead: return {.42f,.5f,3,10};
    case B::Type: return {.5f,.25f,4,14};
    case B::WaitPet: return {.38f,.5f,2,5};
    default: return {};
    }
}
// How one performance differs from the last. Drawn by the scheduler when a
// leaf starts, so a replay from the same seed repeats it exactly.
struct Style {
    float vigor=1; // scales the size of head and body gestures
    float sway=0;  // plays the first half slower (+) or faster (-)
    bool mirror=false;
    float lap=0;  // how far the rhythm of a dwelling leaf has run on
    int laps=0;   // whole laps behind it. No two strokes are alike.
    float whim=0; // where this performance starts in the irregularities
};
// How far the cartoon goes beyond the anatomy. The knobs do not depend on each
// other. One is the authored look and zero leaves that part of it out.
struct Cartoon {
    float exaggeration=1; // Size of head and body gestures.
    float squash=1;       // Squash and stretch of the trunk.
    float anticipation=1; // The small move the other way before a gesture.
    float follow=1;       // Ears, tail and loose flesh trail behind the bones.
    float tempo=1;        // Speed of a performance. Walks and jumps keep theirs.
};
} // namespace paw
