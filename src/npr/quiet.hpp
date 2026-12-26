#pragma once
#include "../motion.hpp"
#include <cmath>

namespace paw::npr {
// A spring that has all but arrived stops there. Left to die away it would run
// into subnormal numbers, which the processor handles many times slower.
inline void quiet(Spring& s,double goal=0) {
    if(std::abs(s.x-goal)<1.e-6 && std::abs(s.v)<1.e-6) {s.x=goal;s.v=0;}
}
} // namespace paw::npr
