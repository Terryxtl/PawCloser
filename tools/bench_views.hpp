#pragma once
#include "../src/npr/study.hpp"

namespace paw::npr {
// Sample after the indicated number of 60 Hz ticks, using one continuous run.
struct BenchView {
    int frame;
    float angle;
    const char* name;
};
inline constexpr BenchView views[]={
    {3,0,"keys"}, {110,0,"mouse"}, {343,pi/2,"profile"}, {549,0,"ledge"},
    {722,0,"return"}, {808,0,"pivot"}, {1058,0,"seated"}
};
} // namespace paw::npr
