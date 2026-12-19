#pragma once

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

// One check authorizes at most one anonymous tap. No cached permission for
// the next make event, even if a browser reuses its HWND across fields.
enum class Verdict { Pending, Block, Allow };
template<class Probe>
class TapGuard {
    Probe probe;
    bool waiting=false;
public:
    void cancel() {
        if(waiting) probe.cancel();
        waiting=false;
    }
    void request() {
        if(!waiting) {
            probe.begin();
            waiting=true;
        }
    }
    template<class Desk>
    void poll(Desk& desk) {
        if(!waiting) return;
        if(!desk.listening()) {cancel();return;}
        auto result=probe.poll();
        if(result==Verdict::Pending) return;
        waiting=false;
        if(result==Verdict::Allow) desk.tap();
        else desk.suppressTyping();
    }
};
} // namespace paw
