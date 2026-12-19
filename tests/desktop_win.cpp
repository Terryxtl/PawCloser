#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "../src/desktop_win.hpp"
#include <stdexcept>

using namespace paw;

static void check(bool state) {
    if(!state) throw std::runtime_error("native desktop event check");
}

// Synthetic packets only. Running tests must never subscribe to actual input,
// play audio, change foreground focus or move the system pointer.
static void expect(const RAWINPUT& packet,DeskSound wanted) {
    npr::Workbench desk;
    desk.setLive(true);
    for(int i=0;i<80;i++) desk.advance(1./240);
    DesktopInput::apply(packet,desk);
    int count=0;
    for(int i=0;i<300;i++) {
        auto scene=desk.advance(1./240);
        if(wanted==DeskSound::Silent) check(scene.grip==0);
        auto sound=desk.takeSound();
        if(sound!=DeskSound::Silent) {
            check(sound==wanted);
            ++count;
        }
    }
    check(count==(wanted==DeskSound::Silent?0:1));
}
int main() {
    // A maximized client that stops at the taskbar is not full-screen.
    RECT primary{0,0,1920,1080},left{-2560,-360,0,1080};
    check(coversMonitor({0,0},{1920,1080},primary));
    check(!coversMonitor({0,0},{1920,1040},primary));
    check(!coversMonitor({0,0},{1920,1080},left));
    check(coversMonitor({-2560,-360},{0,1080},left));
    check(!coversMonitor({-2560,-359},{0,1080},left));
    check(coversMonitor({-2560,-360},{1920,1080},primary));
    DesktopInput input;
    check(!input.enabled());
    RAWINPUT key{};
    key.header.dwType=RIM_TYPEKEYBOARD;
    key.data.keyboard.Flags=RI_KEY_BREAK;
    expect(key,DeskSound::Silent);
    key.data.keyboard.Flags=RI_KEY_E0;
    expect(key,DeskSound::Tap);
    RAWINPUT mouse{};
    mouse.header.dwType=RIM_TYPEMOUSE;
    auto& m=mouse.data.mouse;
    m.usFlags=MOUSE_MOVE_ABSOLUTE;
    m.lLastX=65535;
    expect(mouse,DeskSound::Silent);
    for(int i=0;i<5;i++) {
        m.usButtonFlags=USHORT(2u<<(2*i));
        expect(mouse,DeskSound::Silent);
        m.usButtonFlags=USHORT(1u<<(2*i));
        expect(mouse,DeskSound::Click);
    }
    m.usButtonData=WORD(-120);
    m.usButtonFlags=RI_MOUSE_WHEEL;
    expect(mouse,DeskSound::Wheel);
    m.usButtonFlags=RI_MOUSE_HWHEEL;
    expect(mouse,DeskSound::Wheel);
    auto clip=DeskAudio::make(565,145);
    check(std::memcmp(clip.data(),"RIFF",4)==0 && std::memcmp(clip.data()+36,"data",4)==0);
    check(clip.size()==1644 && std::any_of(clip.begin()+44,clip.end(),[](char c){return c!=0;}));
}
