#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include "motion.hpp"
#include "metrics.hpp"
#include "graphics.hpp"
#include "benchmark_win.hpp"
#include "desktop_win.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <chrono>
#include <cwchar>

namespace {
using namespace paw;
constexpr UINT trayMessage=WM_APP+1;
enum Command : UINT {
    Call=1,Return,Tap,Pass,Reset,Quit,SavePower,Measure,Report,
    SyncInput,HideFullscreen,
    AutoGPU=20,FastGPU,LowGPU,SystemGPU,
    Small=30,Normal,Large,
    Preview=40,Spin,Front,Quarter,Profile,Back,Workbench3D,
    Cycle=50,Sit,Lie,Crawl,Stand,PauseMotion
};
class App {
    HWND hwnd=nullptr;
    Motion motion;
    Metrics metrics;
    Benchmark benchmark;
    std::unique_ptr<Graphics> graphics;
    Preference pref=Preference::Auto;
    bool saver=false,typing=true,pass=false,drag=false,pressed=false;
    bool rebuild=true,suspended=false;
    bool preview=false,spin=true,dirty=true;
    float angle=0;
    npr::Animator animator;
    npr::Workbench workbench;
    DesktopInput input;
    DeskAudio audio;
    bool autoHide=false,hidden=false,inMenu=false;
    static constexpr UINT_PTR desktopTimer=1;
    bool working=false;
    bool paused=false;
    POINT origin{},down{};
    int percent=100;
    UINT taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    NOTIFYICONDATAW icon{};
    void tray() {
        icon.cbSize=sizeof(icon); icon.hWnd=hwnd; icon.uID=1;
        icon.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
        icon.uCallbackMessage=trayMessage;
        icon.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        wcscpy_s(icon.szTip,L"PawCloser · 凑凑");
        Shell_NotifyIconW(NIM_ADD,&icon);
    }
    void updateTip() {
        wcscpy_s(icon.szTip,input.enabled()?L"PawCloser · 键鼠同步（隐私模式）":L"PawCloser · 凑凑");
        Shell_NotifyIconW(NIM_MODIFY,&icon);
    }
    void sync(bool on) {
        if(!on) {
            input.stop(hwnd);
            DeskAudio::stop();
        } else if(!input.start(hwnd,hidden)) {
            MessageBoxW(nullptr,L"无法启用键鼠同步，已保留模拟工作台。",L"PawCloser",MB_ICONWARNING);
        }
        workbench.setLive(input.enabled());
        updateTip();
    }
    void visibility() {
        if(inMenu || suspended) return;
        bool hide=autoHide && fillsMonitor(hwnd);
        if(hide==hidden) return;
        hidden=hide;
        if(hidden) {
            metrics.pause();
            input.pause();
            input.clear(workbench);
            DeskAudio::stop();
            if(pressed) ReleaseCapture();
            ShowWindow(hwnd,SW_HIDE);
        } else {
            if(input.enabled()) sync(true);
            ShowWindow(hwnd,SW_SHOWNOACTIVATE);
            dirty=true;
        }
    }
    void resize(POINT anchor,int scale) {
        if(!placeDesktop(hwnd,anchor,scale)) return;
        percent=scale;
        rebuild=true;
    }
    void home(int scale) {
        RECT area{};
        if(SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0))
            resize({area.right-20,area.bottom-12},scale);
    }
    Point pointer() const {
        POINT p{}; GetCursorPos(&p); ScreenToClient(hwnd,&p);
        return {p.x/(2.*percent)-1.,p.y/(1.7*percent)-1.};
    }
    void setPass(bool on) {
        if(setTransparent(hwnd,on)) pass=on;
    }
    void report() {
        auto stats=metrics.finish();
        wchar_t message[420]{};
        swprintf_s(message,L"%ls\n%u 个呈现间隔 · %d%%\nP50 %.2f ms   P95 %.2f ms   P99 %.2f ms\n超过 33.3 ms 的比例 %.2f%%",
                   graphics?graphics->description.c_str():L"",unsigned(metrics.intervals.size()),percent,
                   stats.p50,stats.p95,stats.p99,stats.slowPercent);
        MessageBoxW(nullptr,message,L"PawCloser · 主机呈现统计",MB_OK);
    }
    void menu() {
        metrics.pause();
        HMENU root=CreatePopupMenu();
        if(!root) return;
        auto item=[&](UINT id,const wchar_t* label,bool checked=false){
            AppendMenuW(root,MF_STRING|(checked?MF_CHECKED:0),id,label);
        };
        auto sep=[&]{AppendMenuW(root,MF_SEPARATOR,0,nullptr);};
        item(Preview,L"3D 奶牛猫转台",preview && !working);
        item(Workbench3D,L"3D 互动工作台",working);
        if(preview && !working) {
            auto chosen=[&](npr::Action a){return !animator.cycling() && animator.target()==a;};
            item(Cycle,L"自动演示动作",animator.cycling());
            item(Sit,L"坐下",chosen(npr::Action::Sit));
            item(Lie,L"趴下",chosen(npr::Action::Lie));
            item(Crawl,L"低身爬行",chosen(npr::Action::Crawl));
            item(Stand,L"站起",chosen(npr::Action::Stand));
        } else {
            item(Call,L"凑过来"); item(Return,L"回去工作");
            if(working) {
                item(SyncInput,input.enabled()?L"停止全局键鼠同步":L"全局键鼠同步（隐私拍击）",input.enabled());
                audio.menu(root,hidden || suspended);
            }
            if(!input.enabled()) item(Tap,working?L"模拟敲键（关闭后握鼠标）":L"模拟敲键",typing);
        }
        if(preview) {
            if(!working) item(PauseMotion,paused?L"继续演示":L"暂停演示");
            sep();
            item(Spin,L"自动旋转",spin);
            item(Front,L"正面");item(Quarter,L"斜侧面");
            item(Profile,L"侧面");item(Back,L"背面");
        }
        item(HideFullscreen,L"本屏全屏时隐藏并静音",autoHide);
        item(Pass,L"鼠标穿透",pass); item(Reset,L"恢复位置和交互");
        sep();
        item(Small,L"40%",percent==40); item(Normal,L"100%",percent==100);
        item(Large,L"140%",percent==140);
        sep();
        if(graphics) AppendMenuW(root,MF_DISABLED|MF_GRAYED,0,graphics->description.c_str());
        item(AutoGPU,L"自动 · 优先独显",pref==Preference::Auto);
        item(FastGPU,L"优先独显",pref==Preference::Discrete);
        item(LowGPU,L"优先核显",pref==Preference::Integrated);
        item(SystemGPU,L"系统顺序",pref==Preference::System);
        item(SavePower,L"自动模式下用电池时优先核显",saver);
        sep();
        item(Measure,metrics.recording?L"重新开始帧间隔统计":L"开始帧间隔统计",metrics.recording);
        item(Report,L"停止并查看统计");
        sep(); item(Quit,L"退出");
        POINT pos{}; GetCursorPos(&pos);
        inMenu=true;
        if(input.enabled()) input.clear(workbench);
        SetForegroundWindow(hwnd);
        UINT cmd=TrackPopupMenu(root,TPM_RETURNCMD|TPM_RIGHTBUTTON,pos.x,pos.y,0,hwnd,nullptr);
        inMenu=false;
        DestroyMenu(root);
        PostMessageW(hwnd,WM_NULL,0,0);
        dirty=true;
        if(working && cmd>=DeskAudio::Toggle && cmd<DeskAudio::End) {
            DeskAudio::stop();
            audio.play(audio.select(cmd),true,hidden || suspended);
            return;
        }
        switch(cmd){
        case SyncInput: sync(!input.enabled()); break;
        case HideFullscreen:
            if(autoHide) {KillTimer(hwnd,desktopTimer);autoHide=false;}
            else autoHide=SetTimer(hwnd,desktopTimer,350,nullptr)!=0;
            visibility();
            break;
        case Preview: case Workbench3D:
            if(input.enabled()) sync(false);
            else if(working) DeskAudio::stop();
            preview=!preview || working!=(cmd==Workbench3D);
            working=preview && cmd==Workbench3D;
            spin=false; angle=working?0.f:npr::pi/3; rebuild=true;
            paused=false; animator=npr::Animator{};
            workbench=npr::Workbench{};
            workbench.setTyping(typing);
            motion.resume(); break;
        case Cycle: animator.cycle(); paused=false; break;
        case Sit: case Lie: case Crawl: case Stand:
            animator.select(cmd==Sit?npr::Action::Sit:cmd==Lie?npr::Action::Lie:
                            cmd==Crawl?npr::Action::Crawl:npr::Action::Stand);
            paused=false; break;
        case PauseMotion: paused=!paused; break;
        case Spin: spin=!spin; break;
        case Front: case Quarter: case Profile: case Back:
            angle=cmd==Front?0.f:cmd==Quarter?npr::pi/4:cmd==Profile?npr::pi/2:npr::pi;
            spin=false; break;
        case Call: if(working) workbench.beckon(pointer()); else motion.beckon(pointer()); break;
        case Return: if(working) workbench.retreat(); else motion.retreat(); break;
        case Tap: typing=!typing; motion.setTyping(typing); workbench.setTyping(typing); break;
        case Pass: setPass(!pass); break;
        case Reset: setPass(false); home(100); break;
        case Measure: metrics.start(); break;
        case Report: report(); break;
        case Quit: DestroyWindow(hwnd); break;
        case SavePower: saver=!saver; rebuild=true; break;
        case Small: case Normal: case Large:{
            RECT r{};
            if(GetWindowRect(hwnd,&r)) resize({r.right,r.bottom},cmd==Small?40:cmd==Normal?100:140);
            break;
        }
        case AutoGPU: case FastGPU: case LowGPU: case SystemGPU:
            pref=Preference(cmd-AutoGPU); rebuild=true; break;
        }
    }
    LRESULT event(UINT msg,WPARAM w,LPARAM l) {
        if(msg==taskbar){tray();updateTip();return 0;}
        // A user cancellation or environment change invalidates the run.
        // Never mix a different size, device or power state into a round.
        if(benchmark.active()) {
            if(msg==WM_RBUTTONUP || msg==WM_CLOSE || msg==WM_DISPLAYCHANGE ||
               (msg==trayMessage && l==WM_RBUTTONUP) ||
               (msg==WM_POWERBROADCAST && (w==PBT_APMSUSPEND || (w==PBT_APMPOWERSTATUSCHANGE && benchmark.powerChanged())))) {
                PostQuitMessage(2);
                return TRUE;
            }
            if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==trayMessage) return 0;
        }
        switch(msg) {
        case WM_CREATE: tray();return 0;
        case WM_INPUT:
            if(!hidden && !suspended && !inMenu && !pressed) input.receive(l,workbench);
            // Foreground raw input requires the system's cleanup path.
            return DefWindowProcW(hwnd,msg,w,l);
        case WM_INPUT_DEVICE_CHANGE:
            if(w==GIDC_REMOVAL) input.clear(workbench);
            return 0;
        case WM_WTSSESSION_CHANGE:
            if(w==WTS_SESSION_LOCK || w==WTS_CONSOLE_DISCONNECT || w==WTS_REMOTE_DISCONNECT)
                sync(false);
            return 0;
        case WM_TIMER:
            if(w==desktopTimer) visibility();
            return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST: return pass?HTTRANSPARENT:HTCLIENT;
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN:{
            if(input.enabled()) input.clear(workbench);
            RECT r{};GetWindowRect(hwnd,&r);GetCursorPos(&down);
            origin={r.left,r.top};pressed=true;drag=false;SetCapture(hwnd);return 0;
        }
        case WM_MOUSEMOVE:
            if(pressed){
                POINT p{};GetCursorPos(&p);
                int dx=p.x-down.x,dy=p.y-down.y;
                if(std::abs(dx)+std::abs(dy)>5 && !drag){drag=true;motion.retreat();workbench.retreat();}
                if(drag) SetWindowPos(hwnd,nullptr,origin.x+dx,origin.y+dy,0,0,
                                     SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
            return 0;
        case WM_CAPTURECHANGED:
            if(input.enabled()) input.clear(workbench);
            pressed=false;return 0;
        case WM_LBUTTONUP:
            if(pressed && !drag) {
                if(working) {
                    if(workbench.approaching()) workbench.retreat();
                    else workbench.beckon(pointer());
                } else if(preview){paused=!paused;dirty=true;}
                else if(motion.approaching()) motion.retreat();
                else motion.beckon(pointer());
            }
            pressed=false;ReleaseCapture();return 0;
        case WM_RBUTTONUP: menu();return 0;
        case trayMessage:
            if(l==WM_RBUTTONUP) menu();
            if(l==WM_LBUTTONUP) {setPass(false);home(percent);}
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            BeginPaint(hwnd,&paint); EndPaint(hwnd,&paint);
            dirty=true; return 0;
        }
        case WM_DISPLAYCHANGE: rebuild=true;return 0;
        case WM_POWERBROADCAST:
            if(w==PBT_APMSUSPEND) {
                if(input.enabled()) sync(false);
                else if(working) DeskAudio::stop();
                metrics.pause();suspended=true;motion.resume();workbench.retreat();
            }
            if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND){
                suspended=false;motion.resume();rebuild=true;
            }
            if(w==PBT_APMPOWERSTATUSCHANGE && saver && pref==Preference::Auto) rebuild=true;
            return TRUE;
        case WM_DESTROY:
            input.stop(hwnd);
            DeskAudio::stop();
            Shell_NotifyIconW(NIM_DELETE,&icon); PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
    static LRESULT CALLBACK dispatch(HWND h,UINT msg,WPARAM w,LPARAM l) {
        App* app=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            app->hwnd=h;
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));
        }
        return app?app->event(msg,w,l):DefWindowProcW(h,msg,w,l);
    }
public:
    int run(HINSTANCE instance) {
        int argc=0;
        auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        if(!argv) return 1;
        bool ok=false;
        try { ok=benchmark.open(argc,argv,pref,percent); }
        catch(HRESULT) { ok=false; }
        LocalFree(argv);
        if(!ok) return 1;
        if(benchmark.active()) {preview=working=true; spin=false;}
        WNDCLASSW wc{};wc.lpfnWndProc=dispatch;wc.hInstance=instance;
        wc.hCursor=LoadCursorW(nullptr,IDC_HAND);wc.lpszClassName=L"PawCloser";
        if(!RegisterClassW(&wc)) return 1;
        if(!CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP,
               wc.lpszClassName,L"PawCloser",WS_POPUP,0,0,400,340,nullptr,nullptr,instance,this)) return 1;
        home(percent);
        ShowWindow(hwnd,SW_SHOWNOACTIVATE);
        using Clock=std::chrono::steady_clock;
        auto last=Clock::now(),next=last;
        try {
            for(;;) {
                MSG msg{};
                // Bound message processing even with an 8 kHz mouse.
                for(int n=0;n<256 && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++n){
                    if(msg.message==WM_QUIT) {
                        if(benchmark.active()) {
                            benchmark.line(L"status\tcancelled");
                            DestroyWindow(hwnd);
                        }
                        return int(msg.wParam);
                    }
                    TranslateMessage(&msg);DispatchMessageW(&msg);
                }
                if(suspended || hidden || (preview && !working && (paused || (!spin && !animator.active())) && !dirty && !rebuild)){
                    metrics.pause();
                    MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    last=next=Clock::now(); continue;
                }
                auto now=Clock::now();
                if(now<next) {
                    auto wait=std::chrono::ceil<std::chrono::milliseconds>(next-now).count();
                    MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(wait),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    continue;
                }
                double dt=std::chrono::duration<double>(now-last).count();
                Pose pose{};
                npr::Posture posture{};
                npr::Scene scene;
                if(preview) {
                    if(benchmark.active()) scene=benchmark.study.advance(dt);
                    else if(working) {
                        input.poll(workbench);
                        workbench.aim(pointer());
                        scene=workbench.advance(dt);
                        auto sound=workbench.takeSound();
                        if(input.enabled()) audio.play(sound,false,hidden || suspended);
                    } else posture=animator.advance(paused?0.:dt);
                    if(spin && !paused) angle=std::fmod(angle+float(std::min(.1,dt))*npr::pi/4,2*npr::pi);
                } else {
                    motion.aim(pointer());
                    pose=motion.advance(dt);
                }
                last=now;
                dirty=false;
                std::optional<AdapterId> lost;
                if(!rebuild) {
                    try { graphics->present(pose,angle,posture,working?&scene:nullptr); }
                    catch(HRESULT) {
                        if(benchmark.active()) throw;
                        lost=graphics->selected.id; rebuild=true;
                    }
                }
                if(rebuild){
                    graphics.reset();
                    try {
                        graphics=connect(hwnd,pref,saver,lost,pose,preview,angle,posture,
                                         working?&scene:nullptr,benchmark.active()?&benchmark.attempts:nullptr);
                        if(benchmark.active()) benchmark.connected(graphics->description,graphics->selected);
                    }
                    catch(HRESULT) {
                        if(!preview || benchmark.active()) throw;
                        if(input.enabled()) sync(false);
                        preview=working=false;
                        graphics=connect(hwnd,pref,saver,std::nullopt,motion.advance(0),false,0);
                        MessageBoxW(nullptr,L"3D 初始化失败，已返回 2D 工作台。",L"PawCloser",MB_OK);
                    }
                    rebuild=false;
                    if(lost) {
                        // Keep interactive recovery consistent with the probe.
                        last=now=Clock::now();
                        next=now;
                    }
                }
                double stamp=std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();
                if(benchmark.active()) {
                    auto action=benchmark.present(stamp);
                    if(action==Benchmark::Next::Retry) {
                        // Exercise the lost-LUID path without resetting a physical device.
                        benchmark.line(L"simulated_loss\t"+graphics->description);
                        auto id=graphics->selected.id;
                        auto begin=Clock::now();
                        graphics.reset();
                        graphics=connect(hwnd,pref,saver,id,pose,true,angle,posture,&scene,&benchmark.attempts);
                        auto ready=Clock::now();
                        benchmark.reconnected(graphics->description,graphics->selected,
                            std::chrono::duration<double,std::milli>(ready.time_since_epoch()).count(),
                            std::chrono::duration<double,std::milli>(ready-begin).count());
                        // Freeze the scene across the rebuild. Do not catch up missed frames.
                        last=ready;
                        next=ready+std::chrono::microseconds(16667);
                        continue;
                    }
                    if(action==Benchmark::Next::Done) {
                        benchmark.line(L"status\tcomplete");
                        DestroyWindow(hwnd);
                        return 0;
                    }
                } else metrics.record(stamp);
                next=std::max(next+std::chrono::microseconds(16667),now);
            }
        } catch(HRESULT code) {
            if(benchmark.active()) {
                wchar_t reason[64]{};
                swprintf_s(reason,L"status\tfailed\t0x%08X",unsigned(code));
                try { benchmark.line(benchmark.attempts+reason); } catch(HRESULT) {}
                DestroyWindow(hwnd);
                return 1;
            }
            wchar_t error[160]{};
            swprintf_s(error,L"无法创建或恢复透明图形设备 (0x%08X)。请检查显卡驱动。",unsigned(code));
            MessageBoxW(nullptr,error,L"PawCloser",MB_ICONERROR);
            DestroyWindow(hwnd);return 1;
        }
    }
};
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    SetProcessDPIAware();
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(hr)) return 1;
    int result=App{}.run(instance);
    CoUninitialize(); return result;
}
