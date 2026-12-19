#pragma once
#include "metrics.hpp"

namespace paw {
// Timestamp the returns of successful Presents. Each round gets its own
// warm-up and its own first timestamp, never an interval across two rounds.
struct Baseline {
    static constexpr int rounds=3;
    static constexpr double warmupMs=60000, sampleMs=600000;
    Metrics metrics;
    int completed=0;
    double first=-1, start=-1;
    Metrics::Summary summary{};
    bool present(double now) {
        if(completed==rounds) return false;
        if(first<0) first=now;
        if(now-first<warmupMs) return false;
        if(start<0) {
            start=now;
            metrics.start();
        }
        metrics.record(now);
        if(now-start<sampleMs) return false;
        summary=metrics.finish();
        ++completed;
        first=start=-1;
        return true;
    }
};
}
