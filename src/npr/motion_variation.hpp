#pragma once
#include "murmur.hpp"

namespace paw::npr {
// No two walks are the same. Landings and their timing are fixed, so only the
// height of a swing and the sway of the trunk vary, by a sixth at most.
// All of it depends on the outing and the clock, never on the frame rate.
struct MotionVariation {
    float whim=0;   // differs from one outing to the next
    float amount=0; // 0 is the walk as it was drawn
    // Only ever lowers the arc.
    float lift(int stride,int paw) const {
        return 1-.14f*amount*(.5f+.5f*murmur(whim+float(stride),uint32_t(paw)+40));
    }
    float sway(double clock) const {
        const double at=.8*clock,cell=std::floor(at);
        // The count starts over in time without a step in the value.
        auto value=[&](double i) {return murmur(whim+float(std::fmod(i,4096.)),44);};
        const float a=value(cell),b=value(cell+1);
        return 1+.16f*amount*(a+(b-a)*ease(float(at-cell)));
    }
};
} // namespace paw::npr
