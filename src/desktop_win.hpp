#pragma once
#include "npr/workbench.hpp"
#include "privacy_win.hpp"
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
    static bool watch(HWND host) {
        return WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION)!=FALSE;
    }
    static void unwatch(HWND host) {WTSUnRegisterSessionNotification(host);}
    static bool subscribe(HWND host) {return devices(host);}
    static void remove() {devices(nullptr);}
};

class DesktopInput {
    DesktopSession<RawRegistration> session;
    TapGuard<FocusProbe> guard;
public:
    bool enabled() const {return session.enabled();}
    void pause() {guard.cancel();session.pause();}
    bool start(HWND host,bool hidden) {
        if(hidden) guard.cancel();
        return session.start(host,hidden);
    }
    void stop(HWND host) {guard.cancel();session.stop(host);}
    void clear(npr::Workbench& desk) {guard.cancel();desk.clearIntent();}
    void poll(npr::Workbench& desk) {guard.poll(desk);}
    template<class Guard>
    static void apply(const RAWINPUT& packet,npr::Workbench& desk,Guard& check) {
        if(packet.header.dwType==RIM_TYPEKEYBOARD) {
            if(!(packet.data.keyboard.Flags&RI_KEY_BREAK)) check.request();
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
            if(change.down || change.wheel) check.cancel();
            desk.mouse(change);
        }
    }
    void receive(LPARAM handle,npr::Workbench& desk) {
        if(!session.receiving() || !desk.listening()) return;
        RAWINPUT packet{};
        UINT size=sizeof(packet);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(handle),RID_INPUT,&packet,&size,
                           sizeof(RAWINPUTHEADER))!=UINT(-1)) apply(packet,desk,guard);
        SecureZeroMemory(&packet,sizeof(packet));
    }
};

// Scale around the bottom right corner, including on negative-coordinate displays.
inline bool placeDesktop(HWND window,POINT anchor,int percent) {
    int w=MulDiv(400,percent,100),h=MulDiv(340,percent,100);
    return SetWindowPos(window,HWND_TOPMOST,anchor.x-w,anchor.y-h,w,h,SWP_NOACTIVATE)!=FALSE;
}

inline bool setTransparent(HWND window,bool on) {
    auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
    if(on) style|=WS_EX_TRANSPARENT;
    else style&=~LONG_PTR(WS_EX_TRANSPARENT);
    SetLastError(ERROR_SUCCESS);
    return SetWindowLongPtrW(window,GWL_EXSTYLE,style)!=0 || GetLastError()==ERROR_SUCCESS;
}

inline bool coversMonitor(POINT a,POINT b,RECT r) {
    return a.x<=r.left && a.y<=r.top && b.x>=r.right && b.y>=r.bottom;
}

inline bool fillsMonitor(HWND host) {
    HWND other=GetForegroundWindow();
    if(!other || other==host || other==GetDesktopWindow() || other==GetShellWindow()
       || IsIconic(other) || !IsWindowVisible(other)) return false;
    auto monitor=MonitorFromWindow(host,MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize=sizeof(info);
    RECT client{};
    if(!GetMonitorInfoW(monitor,&info) || !GetClientRect(other,&client)) return false;
    POINT a{client.left,client.top},b{client.right,client.bottom};
    if(!ClientToScreen(other,&a) || !ClientToScreen(other,&b)) return false;
    return coversMonitor(a,b,info.rcMonitor);
}
} // namespace paw
