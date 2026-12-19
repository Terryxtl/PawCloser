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
struct TestProbe {
    static inline Verdict result=Verdict::Allow;
    void begin() {}
    void cancel() {}
    Verdict poll() {return result;}
};
static void expect(const RAWINPUT& packet,DeskSound wanted) {
    npr::Workbench desk;
    desk.setLive(true);
    for(int i=0;i<80;i++) desk.advance(1./240);
    TapGuard<TestProbe> guard;
    DesktopInput::apply(packet,desk,guard);
    guard.poll(desk);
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
static void privacyAndWindow() {
    VARIANT value{};
    check(!ordinaryField(S_OK,value));
    value.vt=VT_BOOL;
    value.boolVal=VARIANT_TRUE;
    check(!ordinaryField(S_OK,value));
    value.boolVal=VARIANT_FALSE;
    check(!ordinaryField(E_ACCESSDENIED,value));
    check(ordinaryField(S_OK,value));
    // Exercise actual window styles without bringing a window to the front.
    HINSTANCE instance=GetModuleHandleW(nullptr);
    DWORD styles=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP;
    HWND host=CreateWindowExW(styles,L"STATIC",nullptr,WS_POPUP,
                              0,0,400,340,nullptr,nullptr,instance,nullptr);
    check(host!=nullptr);
    auto field=[&](DWORD flags) {
        return CreateWindowExW(0,L"EDIT",nullptr,WS_CHILD|flags,0,0,100,20,
                               host,nullptr,instance,nullptr);
    };
    HWND plain=field(0),secret=field(ES_PASSWORD);
    check(plain && secret && !nativePassword(plain) && nativePassword(secret));
    check(nativePassword(nullptr));
    FocusSnapshot original{host,plain};
    check(original.accepts({host,plain},119));
    check(!original.accepts({host,plain},120));
    check(!original.accepts({host,secret},1));
    check(!original.accepts({nullptr,plain},1));
    check(!original.accepts({},1));
    for(int percent:{40,100,140,40}) {
        check(placeDesktop(host,{-20,600},percent));
        RECT r{};
        check(GetWindowRect(host,&r) && r.right==-20 && r.bottom==600);
        check(r.right-r.left==4*percent && r.bottom-r.top==34*percent/10);
        for(bool pass:{true,false}) {
            check(setTransparent(host,pass));
            auto style=GetWindowLongPtrW(host,GWL_EXSTYLE);
            check(((style&WS_EX_TRANSPARENT)!=0)==pass);
            check((style&styles)==styles);
        }
    }
    check(!IsWindowVisible(host));
    check(DestroyWindow(host)!=FALSE);
}
static void soundMenu() {
    DeskAudio audio;
    using A=DeskAudio;
    auto inspect=[&](bool quiet) {
        HMENU parent=CreatePopupMenu();
        check(parent!=nullptr);
        audio.menu(parent,quiet);
        auto root=GetSubMenu(parent,0);
        check(root!=nullptr);
        auto state=[](HMENU menu,UINT id,UINT flag) {
            UINT flags=GetMenuState(menu,id,MF_BYCOMMAND);
            check(flags!=UINT(-1));
            return (flags&flag)!=0;
        };
        check(state(root,A::Toggle,MF_CHECKED)==audio.mix.enabled);
        for(UINT i=0;i<3;i++)
            check(state(GetSubMenu(root,2),A::Classic+i,MF_CHECKED)==(i==UINT(audio.mix.tone)));
        for(UINT i=0;i<5;i++) {
            check(state(GetSubMenu(root,3),A::KeyLevel+i,MF_CHECKED)==(i==audio.mix.keyboard));
            check(state(GetSubMenu(root,4),A::MouseLevel+i,MF_CHECKED)==(i==audio.mix.mouse));
        }
        check(state(root,A::TryKey,MF_GRAYED)==(quiet || !audio.mix.keyboard));
        check(state(root,A::TryButton,MF_GRAYED)==(quiet || !audio.mix.mouse));
        check(state(root,A::TryWheel,MF_GRAYED)==(quiet || !audio.mix.mouse));
        check(DestroyMenu(parent)!=FALSE);
    };
    inspect(false);
    inspect(true);
    check(audio.select(A::TryKey)==DeskSound::Tap);
    check(audio.select(A::TryButton)==DeskSound::Click);
    check(audio.select(A::TryWheel)==DeskSound::Wheel);
    check(!audio.mix.enabled);
    audio.select(A::Toggle);
    check(audio.mix.enabled);
    for(UINT i=0;i<5;i++) {
        audio.select(A::Classic+i%3);
        audio.select(A::KeyLevel+i);
        audio.select(A::MouseLevel+4-i);
        check(audio.mix.keyboard==i && audio.mix.mouse==4-i && UINT(audio.mix.tone)==i%3);
        inspect(false);
    }
    audio.select(A::Toggle);
    check(!audio.mix.enabled && audio.mix.mouse==0);
}

int main() {
    privacyAndWindow();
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
    TestProbe::result=Verdict::Block;
    expect(key,DeskSound::Silent);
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
    soundMenu();
}
