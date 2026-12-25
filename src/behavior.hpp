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
// How one performance differs from the last. Drawn by the scheduler when a
// leaf starts, so a replay from the same seed repeats it exactly.
struct Style {
    float vigor=1; // scales the size of head and body gestures
    float sway=0;  // plays the first half slower (+) or faster (-)
    bool mirror=false;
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
