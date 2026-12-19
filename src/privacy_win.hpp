#pragma once
#include "desktop_session.hpp"
#include <windows.h>
#include <ole2.h>
#include <uiautomation.h>
#include <cwchar>
#include <wrl/client.h>
#include <atomic>
#include <memory>
#include <new>

namespace paw {
// Never request a control's name, text, value or selection. Only an explicit
// non-password response is accepted. Missing property support is not false.
inline bool ordinaryField(HRESULT status,const VARIANT& value) {
    return status==S_OK && value.vt==VT_BOOL && value.boolVal==VARIANT_FALSE;
}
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
    bool accepts(FocusSnapshot now,ULONGLONG elapsed) const {
        return elapsed<120 && control && control==now.control && active==now.active;
    }
};

class FocusProbe {
    struct Request {
        FocusSnapshot focus=FocusSnapshot::current();
        ULONGLONG start=GetTickCount64();
        std::atomic<bool> cancelled{false};
        std::atomic<Verdict> result{Verdict::Pending};
        bool valid() const {
            return !cancelled && focus.accepts(FocusSnapshot::current(),GetTickCount64()-start);
        }
    };
    using Job=std::shared_ptr<Request>;
    Job job;
    static bool checkField(const Request& request) {
        Microsoft::WRL::ComPtr<IUIAutomation> automation;
        Microsoft::WRL::ComPtr<IUIAutomationElement> element;
        if(!request.valid() ||
           FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&automation))) ||
           !request.valid() || FAILED(automation->GetFocusedElement(&element)) ||
           !element || !request.valid()) return false;
        VARIANT property{};
        auto status=element->GetCurrentPropertyValueEx(UIA_IsPasswordPropertyId,TRUE,&property);
        bool allowed=ordinaryField(status,property);
        VariantClear(&property);
        return allowed;
    }
    static void CALLBACK inspect(PTP_CALLBACK_INSTANCE,void* context) {
        // The callback owns its reference even if the window is destroyed
        // while an accessibility provider is stalled. Never wait on the UI.
        std::unique_ptr<Job> owner(static_cast<Job*>(context));
        auto& request=**owner;
        bool allow=false;
        if(!request.cancelled && SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) {
            allow=checkField(request);
            CoUninitialize();
        }
        request.result=allow?Verdict::Allow:Verdict::Block;
    }
public:
    ~FocusProbe() {cancel();}
    void cancel() {
        if(!job) return;
        job->cancelled=true;
        if(job->result!=Verdict::Pending) job.reset();
    }
    void begin() {
        // At most one outstanding cross-process call, even after a timeout,
        // foreground change, session lock or rapid disable/enable cycle.
        if(job && job->result==Verdict::Pending) return;
        job=std::make_shared<Request>();
        if(!job->focus.control) {job->result=Verdict::Block;return;}
        auto context=new(std::nothrow) Job(job);
        if(!context || !TrySubmitThreadpoolCallback(inspect,context,nullptr)) {
            delete context;
            job->result=Verdict::Block;
        }
    }
    Verdict poll() {
        auto result=job->result.load();
        if(result==Verdict::Block || !job->valid()) {
            cancel();
            return Verdict::Block;
        }
        if(result==Verdict::Allow) job.reset();
        return result;
    }
};
} // namespace paw
