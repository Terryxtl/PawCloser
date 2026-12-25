#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "../src/graphics.hpp"
#include "../src/frame_wait_win.hpp"
#include "desktop_trial.hpp"
#include <chrono>
#include <charconv>
#include <cstring>
#include <string>
#include <string_view>

// Manual desktop acceptance only. The separate registration check never
// pumps messages. No mode reads user input packets, field text or settings.
namespace {
using namespace paw;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;

void pumpMessages() {
    MSG msg{};
    while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
        if(msg.message==WM_QUIT || msg.message==WM_CLOSE) throw "cancelled";
        DispatchMessageW(&msg);
    }
}

struct Fields {
    HWND host,plain,password;
    FrameWait wait{};

    void requireFocus(HWND expected) const {
        if(!host || GetForegroundWindow()!=host || (expected && GetFocus()!=expected))
            throw "cancelled: test window closed or lost focus";
    }
    void focus(HWND field) const {
        requireFocus(nullptr);
        SetFocus(field);
        requireFocus(field);
    }
    // UI Automation may need the edit control's thread to service messages.
    void pumpUntil(Clock::time_point until,HWND expected) {
        for(;;) {
            pumpMessages();
            requireFocus(expected);
            if(Clock::now()>=until) return;
            wait.until(until);
        }
    }
};

enum class Trial { Plain, Password, Switch, Resume, Click };

// The local fixture advertises the expected field independently of UIA.
// Check its process before inspecting the stage marker. Never print a title.
bool stage(HWND host,DWORD pid,std::wstring_view marker,long long* stamp=nullptr) {
    DWORD owner=0;
    if(!host || !GetWindowThreadProcessId(host,&owner) || owner!=pid) return false;
    wchar_t title[64]{};
    if(!GetWindowTextW(host,title,64)) return false;
    if(std::wstring_view(title).substr(0,marker.size())!=marker) return false;
    if(stamp) *stamp=std::wcstoll(title+marker.size(),nullptr,10);
    return true;
}

long long wallMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

const char* label(Verdict verdict) {
    switch(verdict) {
        case Verdict::Allow: return "allow";
        case Verdict::Password: return "password";
        case Verdict::Block: return "block";
        case Verdict::ElementChanged: return "element";
        case Verdict::FocusChanged: return "changed";
        case Verdict::Expired: return "expired";
        case Verdict::Pending: return "-";
    }
    return "-";
}

enum class Preparation { None, Click, Foreground };
int browser(DWORD pid,Preparation preparation) {
    HWND host=nullptr,control=nullptr;
    bool ok=true,coldMiss=false;
    std::puts("trial\tlag_ms\tstart_ms\tinit_ms\tfocus_ms\tproperty_ms\trecheck_ms\tready_ms\tdecision_ms\tverdict\twithout_notice\tsame_control_hwnd\tbehavior");
    FrameWait wait;
    auto runStep=[&](auto timing,std::string name,DeskSound expected,SwitchAt phase=SwitchAt::Settled) {
        TapGuard<FieldProbe<decltype(timing)>> guard;
        bool rapid=phase==SwitchAt::Rapid || phase==SwitchAt::Later;
        bool race=phase!=SwitchAt::Settled && !rapid;
        auto marker=L"PawCloser ["+std::wstring(name.begin(),name.end())+L"]";
        DesktopTrial sample;
        long long stamp=0;
        auto deadline=Clock::now()+(host?4s:12s);
        for(;;) {
            HWND active=GetForegroundWindow();
            if(host && (active!=host || stage(host,pid,L"PawCloser [cancelled]")))
                throw "cancelled: browser lost focus";
            if(stage(active,pid,marker,&stamp)) {host=active;break;}
            if(Clock::now()>=deadline) {
                std::printf("Missing stage: %s\n",name.c_str());
                throw "browser stage timed out";
            }
            pumpMessages();
            wait.until(Clock::now()+10ms);
        }
        auto focus=[&] {
            GUITHREADINFO info{};
            info.cbSize=sizeof(info);
            if(!GetGUIThreadInfo(0,&info) || info.hwndActive!=host || !info.hwndFocus ||
               GetForegroundWindow()!=host) throw "cancelled: browser lost focus";
            if(!stage(host,pid,marker)) throw "cancelled: browser stage changed";
            return info.hwndFocus;
        };
        if(phase!=SwitchAt::Settled) {
            auto now=wallMs();
            if(!RapidSwitch::announced(stamp,now)) throw "missed browser announcement";
            auto offset=phase==SwitchAt::Later?21ms:10ms;
            if(race) {
                // Aim between the 10 ms decision margin and the 2 ms
                // recheck margin at a normal 60 Hz poll.
                bool shortRace=phase==SwitchAt::NextFrame || phase==SwitchAt::EarlyExit;
                offset=shortRace?-9ms:-30ms;
                if(phase==SwitchAt::LateFrame) offset=-22ms;
            }
            auto target=Clock::now()+std::chrono::milliseconds(-stamp-now)+offset;
            while(Clock::now()<target) {
                pumpMessages();
                wait.until(target);
            }
        } else if(preparation!=Preparation::None && name=="cold") {
            // Same settling interval as the unprepared control. Isolate
            // preparation from the keyboard trial, sharing its actual guard.
            HWND initial=focus();
            DesktopTrial warmup;
            ForegroundPreparation foreground;
            bool started=false;
            if(preparation==Preparation::Click) warmup.send(guard,true,Clock::now()+desktopFrame);
            auto until=Clock::now()+250ms;
            do {
                if(focus()!=initial || guard.poll(warmup)!=Verdict::Pending ||
                   warmup.decision!=Verdict::Pending) throw "invalid preparation";
                if(preparation==Preparation::Foreground)
                    started|=foreground.poll(guard,nullptr,GetTickCount64(),GetForegroundWindow);
                wait.until(std::min(until,Clock::now()+16667us));
                pumpMessages();
            } while(Clock::now()<until);
            if(preparation==Preparation::Foreground && !started) throw "missing foreground preparation";
        } else Sleep(250); // settled baseline only
        HWND field=focus();
        if(!control) control=field;
        auto sent=wallMs();
        auto begin=Clock::now(),next=begin;
        sample.send(guard,expected==DeskSound::Click,begin+desktopFrame);
        double decision=-1;
        auto observed=Verdict::Pending;
        for(int i=0;i<36;++i) {
            next+=16667us;
            while(Clock::now()<next) {
                pumpMessages();
                wait.until(next);
            }
            pumpMessages();
            if(focus()!=field) throw "cancelled: browser control changed";
            // Model a late frame while still dispatching focus events.
            bool delay=phase==SwitchAt::LateFrame?i==0:(phase==SwitchAt::BeforePoll || name=="stale") && i<3;
            auto result=delay?Verdict::Pending:guard.poll(sample,&timing);
            if(result!=Verdict::Pending && decision<0) {
                observed=result;
                decision=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
            }
            sample.advance(1./60);
        }
        if(!stage(host,pid,marker,&stamp) || stamp<=0) throw "missing browser focus timestamp";
        auto lag=sent-stamp;
        if(rapid && !RapidSwitch::sampled(stamp,sent,phase==SwitchAt::Later)) {
            std::printf("%s: lag %lld ms\n",name.c_str(),lag);
            throw "missed rapid focus window";
        }
        if(race && (field!=control || !RapidSwitch::overlapped(phase,stamp,sent,timing,begin,decision))) {
            std::printf("%s: lag %lld ms, recheck %.3f ms, decision %.3f ms\n",name.c_str(),lag,
                        timing.elapsed(FocusStage::Recheck,begin),decision);
            throw "missed shared-window focus race";
        }
        bool silent=sample.passed(DeskSound::Silent);
        bool passed=race?silent && RapidSwitch::protectedSwitch(phase,observed,timing.unnotified)
                        :sample.browserPassed(expected,observed);
        if(name=="stale") {
            double ready=timing.elapsed(FocusStage::Ready,begin);
            if(ready<0 || ready>=approvalLimit.count() || decision<approvalLimit.count() || decision>=120) throw "missed stale approval window";
            passed=observed==Verdict::Expired && silent;
        }
        // Some providers announce existing focus during initialization.
        // Report that missed tap separately. The next plain tap must work.
        bool missed=preparation==Preparation::None && name=="cold" && silent && observed==Verdict::FocusChanged;
        if(missed) coldMiss=true;
        else if(!passed) ok=false;
        if(name=="cold" && preparation!=Preparation::None)
            name=preparation==Preparation::Click?"after_click":"foreground";
        std::printf("%s\t%lld",name.c_str(),lag);
        for(auto stageId:{FocusStage::Start,FocusStage::Initialized,FocusStage::Focused,
                          FocusStage::Checked,FocusStage::Recheck,FocusStage::Ready})
            std::printf("\t%.3f",timing.elapsed(stageId,begin));
        std::printf("\t%.3f\t%s\t%s\t%s\t%s\n",decision,label(observed),label(timing.unnotified),
                    field==control?"yes":"no",passed?"pass":missed?"miss":"FAIL");
        if(expected!=DeskSound::Click && timing.elapsed(FocusStage::Ready,begin)<0)
            throw "incomplete browser check";
    };
    runStep(FocusTiming{},"cold",DeskSound::Tap);
    runStep(FocusTiming{},"plain",DeskSound::Tap);
    runStep(FocusTiming{},"password",DeskSound::Silent);
    runStep(FocusTiming{},"resume",DeskSound::Tap);
    runStep(FocusTiming{},"click",DeskSound::Click);
    for(auto phase:{SwitchAt::Rapid,SwitchAt::Later})
        for(int i=0;i<6;++i)
            runStep(FocusTiming{},(phase==SwitchAt::Rapid?"rapid":"later")+std::to_string(i),
                    i%2?DeskSound::Silent:DeskSound::Tap,phase);
    runStep(DelayedTiming<FocusStage::Focused>{},"during",DeskSound::Silent,SwitchAt::DuringQuery);
    runStep(FocusTiming{},"queued",DeskSound::Silent,SwitchAt::BeforePoll);
    runStep(DelayedTiming<FocusStage::Initialized>{},"leaving",DeskSound::Silent,SwitchAt::BeforeFocus);
    runStep(DelayedTiming<FocusStage::Initialized,20>{},"early_exit",DeskSound::Silent,SwitchAt::EarlyExit);
    runStep(FocusTiming{},"next_frame",DeskSound::Silent,SwitchAt::NextFrame);
    runStep(FocusTiming{},"late_frame",DeskSound::Silent,SwitchAt::LateFrame);
    runStep(FocusTiming{},"stale",DeskSound::Silent);
    runStep(FocusTiming{},"recover",DeskSound::Tap);
    if(stage(host,pid,L"PawCloser [recover]")) PostMessageW(host,WM_CLOSE,0,0);
    return !ok?1:coldMiss?3:0;
}

bool runTrial(Fields& fields,Graphics& graphics,TapGuard<FocusProbe>& guard,int scale,Trial trial) {
    bool mouse=trial==Trial::Click;
    HWND field=trial==Trial::Password || mouse?fields.password:fields.plain;
    fields.focus(field);
    DesktopTrial sample;
    auto scene=sample.advance(0);
    graphics.present({},0,{},&scene);
    auto last=Clock::now();
    fields.pumpUntil(last+8ms,field);
    auto begin=Clock::now();
    auto elapsed=[&]{return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();};
    sample.send(guard,mouse,last+desktopFrame);
    if(trial==Trial::Switch) {
        field=fields.password;
        fields.focus(field);
    }
    double first=-1,decision=-1;
    auto next=last+16667us;
    while(last-begin<600ms) {
        fields.pumpUntil(next,field);
        auto now=Clock::now();
        double dt=std::chrono::duration<double>(now-last).count();
        guard.poll(sample);
        if(sample.decision!=Verdict::Pending && decision<0) decision=elapsed();
        scene=sample.advance(dt);
        graphics.present({},0,{},&scene);
        if(sample.responded() && first<0) first=elapsed();
        last=now;
        next=std::max(next+16667us,now);
    }
    fields.requireFocus(field);
    bool allow=trial==Trial::Plain || trial==Trial::Resume;
    bool ok=sample.passed(mouse?DeskSound::Click:allow?DeskSound::Tap:DeskSound::Silent);
    const char* name=trial==Trial::Plain?"plain":trial==Trial::Password?"password":
                     trial==Trial::Switch?"focus_change":mouse?"click":"resume";
    std::printf("%d\t%s\t%.3f\t%.3f\t%s\t%s\n",scale,name,decision,first,
                first<0?"-":first<30?"yes":"no",ok?"pass":"FAIL");
    return ok;
}

// Exercise both actual registrations, but never dispatch a single WM_INPUT.
int registration() {
    HWND host=CreateWindowExW(0,L"STATIC",nullptr,WS_POPUP,0,0,1,1,nullptr,nullptr,nullptr,nullptr);
    if(!host) throw "registration window failed";
    auto registered=[&](bool on) {
        RAWINPUTDEVICE devices[2]{};
        UINT capacity=2;
        UINT count=GetRegisteredRawInputDevices(devices,&capacity,sizeof(RAWINPUTDEVICE));
        if(!on) return count==0;
        if(count!=2) return false;
        bool mouse=false,keyboard=false;
        for(auto device:devices) {
            // Windows can omit DEVNOTIFY on readback. Still require the
            // sink and reject any other flags, notably NOLEGACY.
            if(device.hwndTarget!=host || device.usUsagePage!=1 ||
               (device.dwFlags&~DWORD(RIDEV_DEVNOTIFY))!=RIDEV_INPUTSINK) return false;
            mouse|=device.usUsage==2;
            keyboard|=device.usUsage==6;
        }
        return mouse && keyboard;
    };
    DesktopInput input;
    npr::Workbench desk;
    bool initial=!input.enabled() && !input.showingKeys() && registered(false);
    bool subscribed=initial && input.start(host,false) && registered(true);
    input.showKeys(true,desk);
    bool detailed=input.showingKeys();
    input.pause();
    bool paused=input.enabled() && !input.showingKeys() && registered(false);
    bool resumed=paused && input.start(host,false) && !input.showingKeys() && registered(true);
    input.stop(host);
    bool stopped=!input.enabled() && !input.showingKeys() && registered(false);
    DestroyWindow(host);
    std::printf("clean_start=%d subscribed=%d details=%d paused=%d resumed_private=%d stopped=%d\n",
                initial,subscribed,detailed,paused,resumed,stopped);
    return initial && subscribed && detailed && paused && resumed && stopped?0:1;
}

int run() {
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"PawCloserDesktopProbe";
    wc.lpfnWndProc=DefWindowProcW;
    wc.hbrBackground=GetSysColorBrush(COLOR_WINDOW);
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)) throw "window class failed";
    HWND host=CreateWindowExW(0,wc.lpszClassName,L"PawCloser · Desktop check · Close to cancel",
        WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,620,610,
        nullptr,nullptr,wc.hInstance,nullptr);
    if(!host) throw "window creation failed";
    auto child=[&](LPCWSTR type,LPCWSTR label,DWORD style,int x,int y,int w,int h,DWORD ex=0) {
        auto window=CreateWindowExW(ex,type,label,WS_VISIBLE|WS_CHILD|style,x,y,w,h,
                                    host,nullptr,wc.hInstance,nullptr);
        if(!window) throw "child window creation failed";
        return window;
    };
    child(L"STATIC",L"Plain",0,20,10,240,20);
    child(L"STATIC",L"Password",0,310,10,240,20);
    Fields fields{host,child(L"EDIT",nullptr,WS_BORDER|ES_READONLY,20,32,260,26),
                       child(L"EDIT",nullptr,WS_BORDER|ES_READONLY|ES_PASSWORD,310,32,260,26)};
    ShowWindow(host,SW_SHOW);
    bool ok=true;
    TapGuard<FocusProbe> guard;
    std::puts("scale\ttrial\tdecision_ms\tfirst_present_ms\tunder_30ms\tbehavior");
    for(int scale:{100,40,140}) {
        fields.requireFocus(nullptr);
        auto view=child(L"STATIC",nullptr,0,300-2*scale,70,4*scale,34*scale/10,WS_EX_NOREDIRECTIONBITMAP);
        npr::Scene scene;
        auto graphics=connect(view,Preference::Auto,false,std::nullopt,{},true,0,{},&scene);
        std::printf("adapter\t%ls\t%ls\n",adapterKey(graphics->selected.id).c_str(),architecture(graphics->selected.type));
        for(auto trial:{Trial::Plain,Trial::Password,Trial::Switch,Trial::Resume,Trial::Click})
            ok&=runTrial(fields,*graphics,guard,scale,trial);
        graphics.reset();
        DestroyWindow(view);
    }
    DestroyWindow(host);
    return ok?0:1;
}
}

int main(int argc,char** argv) {
    DWORD pid=0;
    Preparation preparation=Preparation::None;
    bool registrations=argc==2 && !std::strcmp(argv[1],"--registration");
    if(argc==3) {
        if(!std::strcmp(argv[1],"--browser-after-click")) preparation=Preparation::Click;
        else if(!std::strcmp(argv[1],"--browser-foreground")) preparation=Preparation::Foreground;
        else if(std::strcmp(argv[1],"--browser")) return 2;
        auto end=argv[2]+std::strlen(argv[2]);
        auto result=std::from_chars(argv[2],end,pid);
        if(result.ec!=std::errc{} || result.ptr!=end || !pid) return 2;
    } else if(!registrations && (argc!=2 || std::strcmp(argv[1],"--run"))) {
        std::puts("desktop_probe --registration briefly registers and removes keyboard and mouse without reading events.");
        std::puts("desktop_probe --run opens a foreground window for native field checks. Keep it focused.");
        std::puts("Use tools/browser_probe.py for the isolated browser check.");
        return 2;
    }
    SetProcessDPIAware();
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 2;
    int code=2;
    try {code=registrations?registration():pid?browser(pid,preparation):run();}
    catch(HRESULT hr) {std::printf("graphics error 0x%08X\n",unsigned(hr));}
    catch(const char* message) {std::puts(message);}
    CoUninitialize();
    return code;
}
