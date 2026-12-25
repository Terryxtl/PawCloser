#pragma once
#include "model.hpp"
#include <cstdint>

namespace paw::npr {
// Smooth noise in -1 to 1 with one independent value per unit of x. It depends
// on x alone, so any refresh rate sees the same irregularity.
inline float murmur(float x,uint32_t channel) {
    const float cell=std::floor(x);
    auto at=[&](int i) {
        uint32_t h=uint32_t(i)*2654435761u^(channel+1)*2246822519u;
        h^=h>>15;h*=2246822519u;h^=h>>13;h*=3266489917u;h^=h>>16;
        return float(h>>8)*(2.f/16777216)-1;
    };
    const int i=int(cell);
    const float a=at(i),b=at(i+1);
    return a+(b-a)*ease(x-cell);
}
// Muscles set off briskly, carry a little past the goal and settle back.
inline float arrive(float u) {
    u=std::clamp(u,0.f,1.f);
    const float w=std::max(0.f,2*u-1);
    return ease(1.35f*u)+.8f*w*w*(1-w)*(1-w);
}
} // namespace paw::npr
