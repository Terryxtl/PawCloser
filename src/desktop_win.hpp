#pragma once
#include "npr/workbench.hpp"
#include <windows.h>
#include <wtsapi32.h>
#include <mmsystem.h>
#include <cstring>

namespace paw {
// Raw Input uses one target per device class per process. Only the interactive
// host owns it. Never suppress legacy events or request device metadata.
class DesktopInput {
    bool registered=false,watching=false;
    static bool devices(HWND target) {
        DWORD flags=target?(RIDEV_INPUTSINK|RIDEV_DEVNOTIFY):RIDEV_REMOVE;
        RAWINPUTDEVICE list[]={{1,2,flags,target},{1,6,flags,target}};
        return RegisterRawInputDevices(list,2,sizeof(RAWINPUTDEVICE))!=FALSE;
    }
public:
    bool enabled() const {return watching;}
    void pause() {
        if(registered) devices(nullptr);
        registered=false;
    }
    bool start(HWND host,bool hidden) {
        if(registered) return true;
        if(!watching) watching=WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION)!=FALSE;
        if(!watching) return false;
        if(hidden) return true;
        registered=devices(host);
        if(!registered) stop(host);
        return registered;
    }
    void stop(HWND host) {
        // Ignore already queued WM_INPUT even if device removal fails.
        pause();
        if(watching) WTSUnRegisterSessionNotification(host);
        watching=false;
    }
    static void apply(const RAWINPUT& packet,npr::Workbench& desk) {
        if(packet.header.dwType==RIM_TYPEKEYBOARD) {
            if(!(packet.data.keyboard.Flags&RI_KEY_BREAK)) desk.tap();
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
            desk.mouse(change);
        }
    }
    void receive(LPARAM handle,npr::Workbench& desk) const {
        if(!registered || !desk.listening()) return;
        RAWINPUT packet{};
        UINT size=sizeof(packet);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(handle),RID_INPUT,&packet,&size,
                           sizeof(RAWINPUTHEADER))!=UINT(-1)) apply(packet,desk);
        SecureZeroMemory(&packet,sizeof(packet));
    }
};

// Short mono PCM clips live through asynchronous playback. Synthesise them
// once, outside the input callback. Missing playback hardware is nonfatal.
struct DeskAudio {
    using Clip=std::array<char,44+1600>;
    static Clip make(double hz,double decay) {
        Clip data{};
        std::memcpy(data.data(),"RIFF....WAVEfmt ",16);
        auto put=[&](int pos,unsigned value,int bytes) {
            for(int i=0;i<bytes;i++) data[pos+i]=char((value>>(8*i))&255);
        };
        put(4,unsigned(data.size()-8),4);
        put(16,16,4); put(20,1,2); put(22,1,2);
        put(24,16000,4); put(28,32000,4); put(32,2,2); put(34,16,2);
        std::memcpy(data.data()+36,"data",4);
        put(40,unsigned(data.size()-44),4);
        for(int i=0;i<800;i++) {
            double t=i/16000.,a=t*6.28318530718*hz;
            double sample=(std::sin(a)+.42*std::sin(2.63*a))*std::exp(-decay*t);
            put(44+2*i,unsigned(int(6200*sample)),2);
        }
        return data;
    }
    static void play(DeskSound sound) {
        if(sound==DeskSound::Silent) return;
        static const Clip tap=make(565,145),click=make(1210,205),wheel=make(840,280);
        const auto& clip=sound==DeskSound::Tap?tap:sound==DeskSound::Click?click:wheel;
        PlaySoundA(clip.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
    }
    static void stop() {PlaySoundA(nullptr,nullptr,0);}
};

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
