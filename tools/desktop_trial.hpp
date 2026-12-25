#pragma once
#include "../src/desktop_win.hpp"
#include <array>
#include <chrono>

namespace paw {
// The probe alone records stage completion times. A pending or cancelled
// request may still be in a provider when the test window goes away.
struct FocusTiming {
    using Clock=std::chrono::steady_clock;
    std::array<Clock::time_point,6> stamps{};
    Verdict unnotified=Verdict::Pending;
    void withoutNotice(Verdict result) {unnotified=result;}
    void mark(FocusStage stage) {stamps[size_t(stage)]=Clock::now();}
    double elapsed(FocusStage stage,Clock::time_point start) const {
        auto time=stamps[size_t(stage)];
        return time<start?-1.:std::chrono::duration<double,std::milli>(time-start).count();
    }
};

// Extra delay for the browser test. The UI still dispatches events.
template<FocusStage PauseAfter,DWORD pauseMs=65>
struct DelayedTiming : FocusTiming {
    void mark(FocusStage stage) {
        FocusTiming::mark(stage);
        if(stage==PauseAfter) FrameWait::workerUntil(Clock::now()+std::chrono::milliseconds(pauseMs));
    }
};

enum class SwitchAt { Settled, Rapid, Later, BeforeFocus, EarlyExit, DuringQuery, BeforePoll, NextFrame, LateFrame };

// Page markers use negative Unix milliseconds for a planned switch and
// positive milliseconds for the actual DOM focus. Reject ambiguous samples.
struct RapidSwitch {
    static bool announced(long long stamp,long long now) {
        return stamp<0 && stamp>=-now-1000 && stamp<=-now;
    }
    static bool sampled(long long focused,long long sent,bool later=false) {
        if(focused<=0 || sent<=focused) return false;
        auto lag=sent-focused;
        return later?lag>=15 && lag<=25:lag<=14;
    }
    // Verify both the observed veto and the independent fallback. A
    // notification alone used to pass early_exit and next_frame.
    static bool protectedSwitch(SwitchAt phase,Verdict observed,Verdict withoutNotice) {
        if(phase==SwitchAt::DuringQuery || phase==SwitchAt::NextFrame)
            return observed==Verdict::ElementChanged && withoutNotice==Verdict::ElementChanged;
        return observed==Verdict::FocusChanged && withoutNotice==Verdict::Expired;
    }
    static bool overlapped(SwitchAt phase,long long focused,long long sent,
                           const FocusTiming& trace,FocusTiming::Clock::time_point begin,double decision) {
        if(sent<=0 || focused<=sent || focused-sent>100 || decision<0 || decision>=120) return false;
        double change=double(focused-sent);
        auto before=FocusStage::Ready;
        double after=decision;
        if(phase==SwitchAt::EarlyExit || phase==SwitchAt::NextFrame || phase==SwitchAt::LateFrame) {
            // A late decision tests expiry, not reliance on the notification.
            if(decision>=approvalLimit.count()) return false;
        }
        if(phase==SwitchAt::BeforeFocus || phase==SwitchAt::EarlyExit) {
            before=FocusStage::Initialized;
            after=trace.elapsed(FocusStage::Focused,begin);
        } else if(phase==SwitchAt::DuringQuery) {
            before=FocusStage::Focused;
            after=trace.elapsed(FocusStage::Checked,begin);
        } else if(phase==SwitchAt::NextFrame) {
            // The switch must fit between the first property and the
            // scheduled comparison, still close to a normal 60 Hz poll.
            before=FocusStage::Checked;
            after=trace.elapsed(FocusStage::Recheck,begin);
            if(decision-change>10) return false;
        } else if(phase!=SwitchAt::BeforePoll && phase!=SwitchAt::LateFrame) return false;
        // Allow for millisecond rounding between the two wall clocks.
        double start=trace.elapsed(before,begin);
        return start>=0 && start+2<change && change+2<after && after<=decision;
    }
};

// One synthetic event and an idle reference running on the same frame clock.
// Never count silence alone as proof that a field check actually blocked.
class DesktopTrial {
    npr::Workbench idle;
    int taps=0,clicks=0;
    bool stroke=false,grip=false,feedback=false,legend=false;
public:
    npr::Workbench desk;
    Verdict decision=Verdict::Pending;
    DesktopTrial() {
        desk.setLive(true);
        for(int i=0;i<30;++i) desk.advance(1./60); // finish the demonstration stroke
        idle=desk;
    }
    // Observe TapGuard's verdict without changing the production input path.
    bool listening() const {return desk.listening();}
    void tap(KeyCue cue) {decision=Verdict::Allow;desk.tap(cue);}
    void suppressTyping() {decision=Verdict::Block;desk.suppressTyping();}

    template<class Guard>
    void send(Guard& guard,bool mouse,FocusTiming::Clock::time_point next) {
        RAWINPUT packet{};
        packet.header.dwType=mouse?RIM_TYPEMOUSE:RIM_TYPEKEYBOARD;
        if(mouse) packet.data.mouse.usButtonFlags=RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_LEFT_BUTTON_UP;
        else packet.data.keyboard.MakeCode=30; // synthetic A, never inject a key
        DesktopInput::apply(packet,desk,guard,next,true);
    }
    npr::Scene advance(double dt) {
        auto scene=desk.advance(dt);
        auto baseline=idle.advance(dt);
        feedback|=scene.pose.ears[0]>baseline.pose.ears[0]+.005f;
        stroke|=scene.bench.press[0].key.row>=0 || scene.bench.press[1].key.row>=0;
        auto press=scene.bench.press[1];
        legend|=press.legend && !std::wcscmp(press.legend,L"A") &&
                press.key.row==2 && press.key.col==1 && press.drop>2;
        grip|=scene.grip==1;
        auto sound=desk.takeSound();
        taps+=sound==DeskSound::Tap;
        clicks+=sound==DeskSound::Click;
        return scene;
    }
    bool responded() const {return feedback;}
    bool browserPassed(DeskSound expected,Verdict observed) const {
        // A provider failure must suppress feedback, but cannot establish
        // that a browser actually exposes its password field.
        return passed(expected) && (expected!=DeskSound::Silent || observed==Verdict::Password);
    }
    bool passed(DeskSound expected) const {
        if(expected==DeskSound::Click)
            return decision==Verdict::Pending && feedback && grip && !stroke && clicks==1 && !taps;
        if(expected==DeskSound::Tap)
            return decision==Verdict::Allow && feedback && stroke && legend && !grip && taps==1 && !clicks;
        return decision==Verdict::Block && !feedback && !stroke && !grip && !taps && !clicks;
    }
};
}
