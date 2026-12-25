#pragma once
#include <cstdint>

namespace paw::npr {
// Small seeded generator. It is copied with the workbench, so a replay from
// the same state draws the same life at any refresh rate.
class Chance {
    uint32_t state;
public:
    explicit Chance(uint32_t seed):state(seed*2654435761u|1u) {}
    float operator()() {
        state^=state<<13;state^=state>>17;state^=state<<5;
        return float(state>>8)*(1.f/16777216);
    }
    float operator()(float a,float b) {return a+(b-a)*(*this)();}
};
} // namespace paw::npr
