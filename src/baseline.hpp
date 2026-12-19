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
    bool timingPassed=true;
    static bool meetsTiming(const Metrics::Summary& s) {
        return s.p95>0 && s.p95<=18 && s.slowPercent<1;
    }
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
        timingPassed=timingPassed && meetsTiming(summary);
        ++completed;
        first=start=-1;
        return true;
    }
};

// Each leg starts with a successful presentation. Stop timing while the
// device is rebuilt and resume only once the same pose has been presented.
struct RecoveryProbe {
    enum class Step { Running, Reconnect, Done };
    static constexpr double legMs=20000;
    Metrics metrics;
    double start=-1;
    bool recovered=false;
    Step step=Step::Running;
    void begin(double now) {
        start=now;
        metrics.start();
        metrics.record(now);
    }
    void reconnected(double now) {
        if(step!=Step::Reconnect) return;
        recovered=true;
        step=Step::Running;
        begin(now);
    }
    Step present(double now) {
        if(step!=Step::Running) return step;
        if(start<0) begin(now);
        else metrics.record(now);
        if(now-start>=legMs) step=recovered?Step::Done:Step::Reconnect;
        return step;
    }
};
}
