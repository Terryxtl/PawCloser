#pragma once
#include "desktop_session.hpp"
#include "frame_wait_win.hpp"
#include <windows.h>
#include <ole2.h>
#include <uiautomation.h>
#include <cwchar>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <memory>
#include <new>

namespace paw {
// Never request a control's name, text, value or selection. Only an explicit
// non-password response is accepted. Missing property support is not false.
inline Verdict fieldVerdict(HRESULT status,const VARIANT& value) {
    if(status!=S_OK || value.vt!=VT_BOOL) return Verdict::Block;
    if(value.boolVal==VARIANT_TRUE) return Verdict::Password;
    return value.boolVal==VARIANT_FALSE?Verdict::Allow:Verdict::Block;
}
inline Verdict focusVerdict(HRESULT status,BOOL same) {
    if(status!=S_OK) return Verdict::Block;
    return same?Verdict::Allow:Verdict::ElementChanged;
}
inline constexpr auto approvalLimit=std::chrono::milliseconds(40);
struct FocusWindow {
    using Clock=std::chrono::steady_clock;
    Clock::time_point start,first{},recheck{};

    Clock::time_point target(Clock::time_point next) const {
        // Leave time for the provider. A key just before presentation
        // is unlikely to finish this frame; target the following one.
        if(next<start+std::chrono::milliseconds(3)) next+=desktopFrame;
        return next-std::chrono::milliseconds(4);
    }
    Verdict verdict(Verdict result,Clock::time_point now) const {
        if(result!=Verdict::Allow) return result;
        // Bound the blind intervals on either side of the two UIA samples.
        if(first<start || recheck<first || now<recheck ||
           first-start>=std::chrono::milliseconds(16) ||
           now-recheck>=std::chrono::milliseconds(8) || now-start>=approvalLimit)
            return Verdict::Expired;
        return Verdict::Allow;
    }
};
inline bool nativePassword(HWND control) {
    wchar_t name[64]{};
    if(!GetClassNameW(control,name,64)) return true;
    if(_wcsicmp(name,L"Edit") && _wcsnicmp(name,L"RichEdit",8)) return false;
    SetLastError(ERROR_SUCCESS);
    auto style=GetWindowLongPtrW(control,GWL_STYLE);
    return (!style && GetLastError()!=ERROR_SUCCESS) || (style&ES_PASSWORD)!=0;
}

struct FocusSnapshot {
    HWND active=nullptr,control=nullptr;
    static FocusSnapshot current() {
        GUITHREADINFO info{};
        info.cbSize=sizeof(info);
        if(!GetGUIThreadInfo(0,&info) || !info.hwndFocus || !info.hwndActive ||
           info.hwndActive!=GetForegroundWindow() || nativePassword(info.hwndFocus)) return {};
        return {info.hwndActive,info.hwndFocus};
    }
    bool accepts(FocusSnapshot now,std::chrono::steady_clock::duration elapsed) const {
        return elapsed<std::chrono::milliseconds(120) && control && control==now.control && active==now.active;
    }
};

// Browser fields can share an HWND. Watch only the focused control's process
// for the lifetime of a check. Out-of-context callbacks run on the installing
// message-loop thread. They never access the worker or inspect event data.
class FocusWatch {
    static inline thread_local FocusWatch* active=nullptr;
    HWINEVENTHOOK hook=nullptr;
    bool changed=false;
    static void CALLBACK notify(HWINEVENTHOOK source,DWORD,HWND,LONG,LONG,DWORD,DWORD) {
        if(active && active->hook==source) active->changed=true;
    }
public:
    FocusWatch()=default;
    FocusWatch(const FocusWatch&)=delete;
    FocusWatch& operator=(const FocusWatch&)=delete;
    ~FocusWatch() {stop();}
    bool start(HWND control) {
        DWORD pid=0;
        if(active || !control || !GetWindowThreadProcessId(control,&pid) || !pid) return false;
        hook=SetWinEventHook(EVENT_OBJECT_FOCUS,EVENT_OBJECT_FOCUS,nullptr,notify,
                             pid,0,WINEVENT_OUTOFCONTEXT);
        if(!hook) return false;
        changed=false;
        active=this;
        return true;
    }
    void stop() {
        if(!hook) return;
        UnhookWinEvent(hook);
        active=nullptr;
        hook=nullptr;
    }
    Verdict finish(Verdict result) {
        if(!hook) return Verdict::Block;
        stop();
        return changed && result==Verdict::Allow?Verdict::FocusChanged:result;
    }
};

enum class FocusStage { Start, Initialized, Focused, Checked, Recheck, Ready };
struct NoFocusTrace {
    void mark(FocusStage) {}
    void withoutNotice(Verdict) {}
};

template<class Trace>
class FieldProbe {
    using Clock=std::chrono::steady_clock;
    struct Request : Trace {
        FocusWindow window;
        Clock::time_point next;
        FocusSnapshot focus;
        bool preparing;
        Request(Clock::time_point time,FocusSnapshot snapshot,bool prepare,Clock::time_point frame)
            :window{time},next(frame),focus(snapshot),preparing(prepare) {}
        std::atomic<bool> cancelled{false};
        std::atomic<Verdict> result{Verdict::Pending};
        bool valid() const {
            return !cancelled && focus.accepts(FocusSnapshot::current(),Clock::now()-window.start);
        }
    };
    using Job=std::shared_ptr<Request>;
    Job job;
    FocusWatch watch;
    HWND lastControl=nullptr;
    static Verdict password(IUIAutomationElement* element) {
        VARIANT property{};
        auto status=element->GetCurrentPropertyValueEx(UIA_IsPasswordPropertyId,TRUE,&property);
        auto result=fieldVerdict(status,property);
        VariantClear(&property);
        return result;
    }
    static Verdict checkField(Request& request) {
        Microsoft::WRL::ComPtr<IUIAutomation> automation;
        Microsoft::WRL::ComPtr<IUIAutomationElement> element;
        if(!request.valid() ||
           FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&automation))) || !automation) return Verdict::Block;
        request.mark(FocusStage::Initialized);
        if(!request.valid() || automation->GetFocusedElement(&element)!=S_OK ||
           !element || !request.valid()) return Verdict::Block;
        request.window.first=Clock::now();
        request.mark(FocusStage::Focused);
        // Trigger lazy provider startup only. No property or permission is
        // needed until a real make event starts its own watched request.
        if(request.preparing) return Verdict::Block;
        auto result=password(element.Get());
        request.mark(FocusStage::Checked);
        if(result!=Verdict::Allow) return result;
        FrameWait::workerUntil(request.window.target(request.next));
        if(!request.valid()) return Verdict::Block;
        request.window.recheck=Clock::now();
        request.mark(FocusStage::Recheck);
        // A provider can move focus within one HWND without delivering
        // a WinEvent in time. Compare on this worker before publishing.
        Microsoft::WRL::ComPtr<IUIAutomationElement> current;
        if(automation->GetFocusedElement(&current)!=S_OK || !current) return Verdict::Block;
        BOOL same=FALSE;
        auto status=automation->CompareElements(element.Get(),current.Get(),&same);
        result=focusVerdict(status,same);
        // The same control may have switched to password mode in place.
        if(result!=Verdict::Allow) return result;
        return request.valid()?password(current.Get()):Verdict::Block;
    }
    static void CALLBACK inspect(PTP_CALLBACK_INSTANCE,void* context) {
        // The callback owns its reference even if the window is destroyed
        // while an accessibility provider is stalled. Never wait on the UI.
        std::unique_ptr<Job> owner(static_cast<Job*>(context));
        auto& request=**owner;
        request.mark(FocusStage::Start);
        auto result=Verdict::Block;
        if(!request.cancelled && SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) {
            result=checkField(request);
            CoUninitialize();
        }
        request.mark(FocusStage::Ready);
        request.result=result;
    }
public:
    ~FieldProbe() {cancel();}
    void cancel() {
        watch.stop();
        if(!job) return;
        job->cancelled=true;
        if(job->result!=Verdict::Pending) job.reset();
    }
    void forget() {lastControl=nullptr;}
    bool prepare(HWND expected=nullptr) {
        if(job && job->result==Verdict::Pending) return false;
        auto focus=FocusSnapshot::current();
        if(!focus.control || focus.control==lastControl || (expected && focus.active!=expected)) return false;
        submit(Clock::now(),focus,true,{});
        return true;
    }
    void begin(Clock::time_point next) {
        // At most one outstanding cross-process call, even after a timeout,
        // foreground change, session lock or rapid disable/enable cycle.
        if(job && job->result==Verdict::Pending) return;
        auto start=Clock::now();
        submit(start,FocusSnapshot::current(),false,next);
    }
private:
    void submit(Clock::time_point start,FocusSnapshot focus,bool preparing,Clock::time_point next) {
        lastControl=focus.control;
        job=std::make_shared<Request>(start,focus,preparing,next);
        if(!preparing && !watch.start(focus.control)) {job->result=Verdict::Block;return;}
        auto context=new(std::nothrow) Job(job);
        if(!context || !TrySubmitThreadpoolCallback(inspect,context,nullptr)) {
            delete context;
            watch.stop();
            job->result=Verdict::Block;
        }
    }
public:
    Verdict poll(Trace* trace=nullptr) {
        auto result=job->result.load();
        // Only the terminal atomic store publishes the worker's trace.
        if(trace && result!=Verdict::Pending) *trace=*job;
        if(result==Verdict::Block || !job->valid()) {
            cancel();
            return Verdict::Block;
        }
        if(result==Verdict::Pending) return result;
        auto window=job->window;
        job.reset();
        auto watched=watch.finish(result);
        auto now=Clock::now();
        // Diagnostic only: never disable the hook to test a missing event.
        if(trace) trace->withoutNotice(window.verdict(result,now));
        return window.verdict(watched,now);
    }
};
using FocusProbe=FieldProbe<NoFocusTrace>;
} // namespace paw
