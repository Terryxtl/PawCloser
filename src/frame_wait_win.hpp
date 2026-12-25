#pragma once
#include <windows.h>
#include <algorithm>
#include <chrono>

namespace paw {
inline constexpr auto desktopFrame=std::chrono::microseconds(16667);

// Present every other frame while only breath, blinks and the tail move.
// A key check assumes the following frame is one desktopFrame away, so any
// input restores the full rate before its deadline is read, and holds it
// until the check has either approved a strike or expired.
class FramePace {
    using Clock=std::chrono::steady_clock;
    static constexpr auto hold=std::chrono::milliseconds(500);
    Clock::time_point awake{};
    bool slow=false;
public:
    Clock::time_point next{};
    void reset(Clock::time_point now) {next=now;slow=false;}
    void wake(Clock::time_point now) {
        awake=now+hold;
        if(slow) next=std::max(next-desktopFrame,now);
        slow=false;
    }
    // Returns whether the coming interval belongs to the active frame rate.
    bool advance(Clock::time_point now,bool calm) {
        slow=calm && now>=awake;
        next=std::max(next+(slow?2:1)*desktopFrame,now);
        return !slow;
    }
};

// One deadline per frame. Messages can wake the host many times before it
// expires, so keep the timer armed across input bursts. No periodic wakeups.
class FrameWait {
    using Clock=std::chrono::steady_clock;
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                       TIMER_MODIFY_STATE|SYNCHRONIZE);
    Clock::time_point armed{};
    bool arm(Clock::time_point deadline,Clock::duration remaining) {
        if(!timer) return false;
        if(armed==deadline) return true;
        LARGE_INTEGER due{};
        due.QuadPart=-std::chrono::ceil<std::chrono::duration<LONGLONG,std::ratio<1,10000000>>>(remaining).count();
        if(!SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)) {
            CloseHandle(timer);
            timer=nullptr;
            return false;
        }
        armed=deadline;
        return true;
    }
public:
    FrameWait()=default;
    FrameWait(const FrameWait&)=delete;
    FrameWait& operator=(const FrameWait&)=delete;
    ~FrameWait() {if(timer) CloseHandle(timer);}

    // Accessibility worker only. Never wait for window messages here.
    static void workerUntil(Clock::time_point deadline) {
        auto remaining=deadline-Clock::now();
        if(remaining<=Clock::duration::zero()) return;
        FrameWait wait;
        // If unavailable, check immediately. The normal age limit still applies.
        if(wait.arm(deadline,remaining))
            WaitForSingleObject(wait.timer,DWORD(std::chrono::ceil<std::chrono::milliseconds>(remaining).count())+16);
    }

    void until(Clock::time_point deadline) {
        using namespace std::chrono;
        auto remaining=deadline-Clock::now();
        if(remaining<=Clock::duration::zero()) return;
        if(arm(deadline,remaining)) {
            auto result=MsgWaitForMultipleObjectsEx(1,&timer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(result==WAIT_OBJECT_0) armed={};
            if(result!=WAIT_FAILED) return;
            CloseHandle(timer);
            timer=nullptr;
        }
        // Older Windows builds may not support high-resolution timers.
        MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(ceil<milliseconds>(remaining).count()),
                                    QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
};
}
