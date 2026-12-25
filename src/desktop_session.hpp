#pragma once
#include "desk_input.hpp"

namespace paw {
// Session notifications must outlive a full-screen pause. Unregister input
// before dropping consent, including on partial registration failures.
template<class Platform>
class DesktopSession {
    bool watching=false,registered=false;
public:
    using Host=typename Platform::Host;
    bool enabled() const {return watching;}
    bool receiving() const {return registered;}
    void pause() {
        bool remove=registered;
        registered=false;
        if(remove) Platform::remove();
    }
    void stop(Host host) {
        pause();
        if(watching) Platform::unwatch(host);
        watching=false;
    }
    bool start(Host host,bool hidden) {
        if(!watching) watching=Platform::watch(host);
        if(!watching) return false;
        if(hidden) {pause();return true;}
        if(registered) return true;
        registered=Platform::subscribe(host);
        if(!registered) {
            Platform::remove();
            stop(host);
        }
        return registered;
    }
};

// One check authorizes at most the original tap. No cached permission for
// the next make event, even if a browser reuses its HWND across fields.
// Only Allow authorizes a tap. Distinguish a confirmed password property
// from an unavailable, stale or otherwise inconclusive check.
enum class Verdict { Pending, Block, Password, FocusChanged, ElementChanged, Expired, Allow };
template<class Probe>
class TapGuard {
    Probe probe;
    KeyCue pending{};
    enum class State { Idle, Preparing, Checking };
    State state=State::Idle;
public:
    void cancel() {
        pending={};
        if(state!=State::Idle) probe.cancel();
        state=State::Idle;
    }
    template<class... Args>
    bool prepare(Args... args) {
        if(state!=State::Idle || !probe.prepare(args...)) return false;
        state=State::Preparing;
        return true;
    }
    void reset() {
        cancel();
        probe.forget();
    }
    template<class... Args>
    void request(KeyCue cue,Args... args) {
        if(state==State::Checking) return;
        cancel(); // A preparation can never stand in for a make event.
        pending=cue;
        probe.begin(args...);
        state=State::Checking;
    }
    template<class Desk,class... Diagnostics>
    Verdict poll(Desk& desk,Diagnostics*... diagnostics) {
        if(state==State::Idle) return Verdict::Pending;
        if(!desk.listening()) {cancel();return Verdict::Block;}
        if(state==State::Preparing) {
            if(probe.poll()!=Verdict::Pending) state=State::Idle;
            return Verdict::Pending;
        }
        auto result=probe.poll(diagnostics...);
        if(result==Verdict::Pending) return result;
        state=State::Idle;
        if(result==Verdict::Allow) desk.tap(pending);
        else desk.suppressTyping();
        pending={};
        return result;
    }
};
} // namespace paw
