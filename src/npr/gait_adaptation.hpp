#pragma once
#include "model.hpp"

namespace paw::npr {
// How a stride changes with the speed of the cat and the bend of its path.
// A speed of one is the walk as it was drawn, bends included.
struct GaitAdaptation {
    float reach=0; // units the paw lands further along
    float lift=1,sway=1;
    // `turn` is the heading gained over the stride, `side` +1 for paws at +X.
    // A positive heading turns towards +X, so the paws at -X run outside.
    // The drawn forepaws already trail as far as the leg allows, so theirs only
    // move ahead, and not far. A higher swing would cost them some of that
    // reach, so it may only drop.
    GaitAdaptation(float speed,float turn=0,float side=0,bool fore=false) {
        const float quick=std::clamp(speed,.75f,1.45f)-1;
        const float outer=std::clamp(-side*turn,-.6f,.6f);
        // A fast cat reaches ahead, picks its hind paws up and sways less.
        // The outside of a bend stretches with the speed and the inside does not.
        reach=(9+8*outer)*quick;
        if(fore) reach=std::clamp(reach,0.f,3.f);
        lift=1+.35f*(fore?std::min(quick,0.f):quick);
        sway=1-.45f*quick;
    }
};
} // namespace paw::npr
