#pragma once
#include <algorithm>
#include <vector>
#include <cmath>

namespace paw {
// Intervals between successful Present returns. This is a host-side metric,
// not an estimate of camera latency or the display's physical scanout.
struct Metrics {
    std::vector<double> intervals;
    double previous=-1;
    bool recording=false;
    void start() {
        intervals.clear();
        intervals.reserve(60000);
        previous=-1; recording=true;
    }
    void pause() { previous=-1; }
    void record(double nowMs) {
        if(!recording) return;
        if(previous>=0 && nowMs>previous) intervals.push_back(nowMs-previous);
        previous=nowMs;
        if(intervals.size()>=60000) recording=false;
    }
    struct Summary {
        double p50=0,p95=0,p99=0,slowPercent=0;
    };
    Summary finish() {
        recording=false;
        if(intervals.empty()) return {};
        std::sort(intervals.begin(),intervals.end());
        auto pct=[&](double f){return intervals[size_t(std::ceil(f*intervals.size()))-1];};
        auto slow=intervals.end()-std::upper_bound(intervals.begin(),intervals.end(),33.3);
        return {pct(.50),pct(.95),pct(.99),100.*slow/intervals.size()};
    }
};
}
