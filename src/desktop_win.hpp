#pragma once
#include "npr/workbench.hpp"
#include "privacy_win.hpp"
#include "screens.hpp"
#include <wtsapi32.h>
#include "audio_menu_win.hpp"

namespace paw {
// Raw Input uses one target per device class per process. Only the interactive
// host owns it. Never suppress legacy events or request device metadata.
struct RawRegistration {
    using Host=HWND;
    static bool devices(HWND target) {
        DWORD flags=target?(RIDEV_INPUTSINK|RIDEV_DEVNOTIFY):RIDEV_REMOVE;
        RAWINPUTDEVICE list[]={{1,2,flags,target},{1,6,flags,target}};
        return RegisterRawInputDevices(list,2,sizeof(RAWINPUTDEVICE))!=FALSE;
    }
    // One interactive window, two independent grants. Pausing or revoking
    // either must not drop lock notifications for the other.
    inline static HWND watched=nullptr;
    inline static unsigned subscribers=0;
    static bool watch(HWND host) {
        if(subscribers && host!=watched) return false;
        if(!subscribers && !WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION)) return false;
        watched=host;++subscribers;
        return true;
    }
    static void unwatch(HWND host) {
        if(host==watched && subscribers && !--subscribers) {
            WTSUnRegisterSessionNotification(host);
            watched=nullptr;
        }
    }
    static bool subscribe(HWND host) {return devices(host);}
    static void remove() {devices(nullptr);}
};

// Give keyboard-only users the same provider startup as a click. Sample
// twice to skip transient switches, then try once per foreground window.
class ForegroundPreparation {
    HWND candidate=nullptr;
    ULONGLONG next=0;
    bool attempted=false;
public:
    template<class Guard,class Foreground>
    bool poll(Guard& guard,HWND host,ULONGLONG now,Foreground foreground) {
        if(now<next) return false;
        next=now+100;
        HWND window=foreground();
        if(window!=candidate) {
            candidate=window;
            attempted=false;
            return false;
        }
        if(!window || window==host || attempted) return false;
        attempted=true;
        return guard.prepare(window);
    }
};

class DesktopInput {
    DesktopSession<RawRegistration> session;
    TapGuard<FocusProbe> guard;
    ForegroundPreparation foreground;
    bool details=false;
    const KeyNames* names=nullptr;
    void reset() {foreground={};guard.reset();}
public:
    bool receiving() const {return session.receiving();}
    bool enabled() const {return session.enabled();}
    bool showingKeys() const {return details;}
    // Must outlive the session. Legends point into it.
    void label(const KeyNames& layout,npr::Workbench& desk) {
        if(names==&layout) return;
        clear(desk);
        names=&layout;
    }
    void showKeys(bool on,npr::Workbench& desk) {
        clear(desk);
        details=on && session.receiving();
    }
    void pause() {reset();session.pause();details=false;}
    bool start(HWND host,bool hidden) {
        if(hidden) {reset();details=false;}
        return session.start(host,hidden);
    }
    void stop(HWND host) {reset();details=false;session.stop(host);}
    void interrupt(npr::Workbench& desk) {reset();desk.cancelPending();}
    void clear(npr::Workbench& desk) {reset();desk.clearIntent();}
    void poll(HWND host,npr::Workbench& desk) {
        guard.poll(desk);
        if(session.receiving() && desk.listening())
            foreground.poll(guard,host,GetTickCount64(),GetForegroundWindow);
        else foreground={};
    }
    template<class Guard>
    static void apply(const RAWINPUT& packet,npr::Workbench& desk,Guard& check,
                      std::chrono::steady_clock::time_point next,bool showKeys=false,
                      const KeyNames* names=nullptr) {
        if(packet.header.dwType==RIM_TYPEKEYBOARD) {
            auto& key=packet.data.keyboard;
            if(key.Flags&RI_KEY_BREAK) return;
            KeyCue cue;
            // Pause arrives as E1 1D followed by a filler packet.
            if(showKeys && (key.Flags&RI_KEY_E1)) {
                if(key.MakeCode==0x1d) cue=desk.board().find(0x45,true);
            } else if(showKeys && key.VKey!=255)
                cue=desk.board().find(key.MakeCode,(key.Flags&RI_KEY_E0)!=0,names);
            check.request(cue,next);
        } else if(packet.header.dwType==RIM_TYPEMOUSE) {
            auto& m=packet.data.mouse;
            MouseChange change;
            if(!(m.usFlags&MOUSE_MOVE_ABSOLUTE)) {
                change.dx=int(m.lLastX);
                change.dy=int(m.lLastY);
            }
            // RAWMOUSE packs down/up pairs in alternating bits.
            for(unsigned i=0;i<5;i++) {
                if(m.usButtonFlags&(1u<<(2*i))) change.down|=1u<<i;
                if(m.usButtonFlags&(2u<<(2*i))) change.up|=1u<<i;
            }
            if(m.usButtonFlags&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL))
                change.wheel=static_cast<SHORT>(m.usButtonData);
            // A click may move the focus into a password field.
            if(change.down) check.cancel();
            desk.mouse(change);
            if(change.up&1u) check.prepare();
        }
    }
    void receive(LPARAM handle,npr::Workbench& desk,std::chrono::steady_clock::time_point next) {
        if(!session.receiving() || !desk.listening()) return;
        RAWINPUT packet{};
        UINT size=sizeof(packet);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(handle),RID_INPUT,&packet,&size,
                           sizeof(RAWINPUTHEADER))!=UINT(-1)) apply(packet,desk,guard,next,details,names);
        SecureZeroMemory(&packet,sizeof(packet));
    }
};

// The window of a benchmark. It has the same number of pixels on every machine,
// whatever the size of the cat on the desktop.
inline bool placeDesktop(HWND window,POINT anchor,int percent) {
    int w=4*percent,h=34*percent/10;
    return SetWindowPos(window,HWND_TOPMOST,anchor.x-w,anchor.y-h,w,h,SWP_NOACTIVATE)!=FALSE;
}

// Keep only these columns of a window, for the mouse as well as the picture.
// The empty sides then belong to whatever lies below, in any process.
inline bool keepColumns(HWND window,int left,int right) {
    RECT r{};
    if(!GetWindowRect(window,&r)) return false;
    if(left<=0 && right>=r.right-r.left) return SetWindowRgn(window,nullptr,TRUE)!=0;
    HRGN region=CreateRectRgn(left,0,right,r.bottom-r.top);
    if(!region) return false;
    if(SetWindowRgn(window,region,TRUE)) return true; // now owned by the system
    DeleteObject(region);
    return false;
}

inline bool setTransparent(HWND window,bool on) {
    // HTTRANSPARENT only continues hit testing on the same thread.
    // Layered transparency also skips the overlay in other processes.
    constexpr LONG_PTR flags=WS_EX_TRANSPARENT|WS_EX_LAYERED;
    auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
    SetLastError(ERROR_SUCCESS);
    if(!SetWindowLongPtrW(window,GWL_EXSTYLE,on?style|flags:style&~flags) &&
       GetLastError()!=ERROR_SUCCESS) return false;
    if(!on || SetLayeredWindowAttributes(window,0,255,LWA_ALPHA)) return true;
    SetWindowLongPtrW(window,GWL_EXSTYLE,style);
    return false;
}

inline bool coversMonitor(POINT a,POINT b,RECT r) {
    return a.x<=r.left && a.y<=r.top && b.x>=r.right && b.y>=r.bottom;
}

inline bool coveredBy(HWND other,const RECT& monitor) {
    if(!other || other==GetDesktopWindow() || other==GetShellWindow()
       || IsIconic(other) || !IsWindowVisible(other)) return false;
    RECT client{};
    if(!GetClientRect(other,&client)) return false;
    POINT a{client.left,client.top},b{client.right,client.bottom};
    if(!ClientToScreen(other,&a) || !ClientToScreen(other,&b)) return false;
    return coversMonitor(a,b,monitor);
}
inline bool fillsMonitor(HWND host,HWND other) {
    if(other==host) return false;
    MONITORINFO info{};
    info.cbSize=sizeof(info);
    return GetMonitorInfoW(MonitorFromWindow(host,MONITOR_DEFAULTTONEAREST),&info) && coveredBy(other,info.rcMonitor);
}
} // namespace paw
