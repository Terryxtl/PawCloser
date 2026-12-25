#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "../src/visit_win.hpp"
#include "../tools/desktop_trial.hpp"
#include "../src/frame_wait_win.hpp"
#include <stdexcept>

using namespace paw;

static void check(bool state) {
    if(!state) throw std::runtime_error("native desktop event check");
}

// Synthetic packets only. Running tests must never subscribe to actual input,
// play audio, change foreground focus or move the system pointer.
struct TestProbe {
    static inline Verdict result=Verdict::Allow;
    static inline int preparations=0;
    bool prepare() {++preparations;return true;}
    void begin(FocusTiming::Clock::time_point) {}
    void cancel() {}
    void forget() {}
    Verdict poll(FocusTiming* timing=nullptr) {
        if(timing && result!=Verdict::Pending) timing->mark(FocusStage::Ready);
        return result;
    }
};
static void browserTiming() {
    constexpr long long now=1800000000000LL;
    check(RapidSwitch::announced(-now-500,now));
    check(!RapidSwitch::announced(now,now));
    check(!RapidSwitch::announced(-now+1,now));
    check(!RapidSwitch::announced(-now-1001,now));
    check(!RapidSwitch::sampled(-now,now));
    check(!RapidSwitch::sampled(0,now));
    check(!RapidSwitch::sampled(now,now-1));
    check(!RapidSwitch::sampled(now,now));
    check(RapidSwitch::sampled(now,now+1));
    check(RapidSwitch::sampled(now,now+14));
    check(!RapidSwitch::sampled(now,now+15));
    check(!RapidSwitch::sampled(now,now+14,true));
    check(RapidSwitch::sampled(now,now+15,true));
    check(RapidSwitch::sampled(now,now+25,true));
    check(!RapidSwitch::sampled(now,now+26,true));

    FocusTiming timing;
    auto begin=FocusTiming::Clock::now();
    using namespace std::chrono;
    auto race=[&](SwitchAt phase,long long offset,double decision=84.) {
        return RapidSwitch::overlapped(phase,now+offset,now,timing,begin,decision);
    };
    check(!race(SwitchAt::DuringQuery,30));
    check(!race(SwitchAt::BeforePoll,30));
    timing.stamps[size_t(FocusStage::Focused)]=begin+1ms;
    timing.stamps[size_t(FocusStage::Checked)]=begin+65ms;
    timing.stamps[size_t(FocusStage::Ready)]=begin+66ms;
    check(race(SwitchAt::DuringQuery,30));
    check(!race(SwitchAt::DuringQuery,3));
    check(!race(SwitchAt::DuringQuery,64));
    check(!race(SwitchAt::BeforePoll,30));
    check(race(SwitchAt::BeforePoll,75));
    check(!race(SwitchAt::BeforePoll,83));
    check(!race(SwitchAt::BeforePoll,75,120));
    check(!race(SwitchAt::BeforePoll,-1));
    timing.stamps[size_t(FocusStage::Checked)]=begin+2ms;
    timing.stamps[size_t(FocusStage::Recheck)]=begin+13ms;
    timing.stamps[size_t(FocusStage::Ready)]=begin+15ms;
    check(race(SwitchAt::LateFrame,22,34));
    check(!race(SwitchAt::LateFrame,22,40));
    check(!race(SwitchAt::LateFrame,16,34));
    check(!race(SwitchAt::NextFrame,11,17));
    check(race(SwitchAt::NextFrame,8,17));
    check(!race(SwitchAt::NextFrame,8,19));
    check(!race(SwitchAt::NextFrame,15,17));
    check(!race(SwitchAt::NextFrame,4,13));
    check(!race(SwitchAt::BeforeFocus,30));
    timing.stamps[size_t(FocusStage::Initialized)]=begin+1ms;
    timing.stamps[size_t(FocusStage::Focused)]=begin+65ms;
    check(race(SwitchAt::BeforeFocus,30));
    check(!race(SwitchAt::BeforeFocus,30,-1));
    check(!race(SwitchAt::BeforeFocus,65));
    check(!race(SwitchAt::Settled,75));
    timing.stamps[size_t(FocusStage::Focused)]=begin+20ms;
    check(race(SwitchAt::EarlyExit,10,34));
    check(!race(SwitchAt::EarlyExit,10,40));
    check(!race(SwitchAt::EarlyExit,19,34));
    check(!race(SwitchAt::NextFrame,34,41));

    // Replay the former notification-only approvals without changing a real hook.
    for(auto phase:{SwitchAt::EarlyExit,SwitchAt::NextFrame,SwitchAt::LateFrame})
        check(!RapidSwitch::protectedSwitch(phase,Verdict::FocusChanged,Verdict::Allow));
    FocusWindow slow{begin,begin+28612us,begin+28793us};
    check(RapidSwitch::protectedSwitch(SwitchAt::EarlyExit,Verdict::FocusChanged,
                                      slow.verdict(Verdict::Allow,begin+33865us)));
    FocusWindow stale{begin,begin+1188us,begin+1295us};
    check(RapidSwitch::protectedSwitch(SwitchAt::LateFrame,Verdict::FocusChanged,
                                      stale.verdict(Verdict::Allow,begin+21768us)));
    FocusWindow scheduled{begin,begin+1ms,begin+13ms};
    check(RapidSwitch::protectedSwitch(SwitchAt::NextFrame,Verdict::ElementChanged,
                                      scheduled.verdict(focusVerdict(S_OK,FALSE),begin+17ms)));
    timing={};
    TapGuard<TestProbe> guard;
    DesktopTrial trial;
    trial.send(guard,false,begin+desktopFrame);
    TestProbe::result=Verdict::Pending;
    check(guard.poll(trial,&timing)==Verdict::Pending);
    check(timing.elapsed(FocusStage::Ready,begin)==-1);
    TestProbe::result=Verdict::Password;
    check(guard.poll(trial,&timing)==Verdict::Password);
    auto ready=timing.elapsed(FocusStage::Ready,begin);
    check(ready>=0 && timing.elapsed(FocusStage::Focused,begin)==-1);
    check(guard.poll(trial,&timing)==Verdict::Pending);
    check(timing.elapsed(FocusStage::Ready,begin)==ready);
}
static void trialChecks() {
    for(int hz:{30,60,120,144,165,240}) {
        for(auto verdict:{Verdict::Allow,Verdict::Block,Verdict::Password,Verdict::FocusChanged,
                          Verdict::ElementChanged,Verdict::Expired,Verdict::Pending}) {
            auto expected=verdict==Verdict::Allow?DeskSound::Tap:
                          verdict==Verdict::Pending?DeskSound::Click:DeskSound::Silent;
            TapGuard<TestProbe> guard;
            DesktopTrial trial;
            trial.send(guard,expected==DeskSound::Click,FocusTiming::Clock::now()+desktopFrame);
            TestProbe::result=Verdict::Pending;
            guard.poll(trial);
            trial.advance(1./hz);
            check(!trial.passed(DeskSound::Silent)); // pending is not a denial
            TestProbe::result=verdict;
            auto observed=guard.poll(trial);
            check(observed==verdict);
            for(int i=0;i<hz;++i) {
                guard.poll(trial);
                trial.advance(1./hz);
            }
            for(auto outcome:{DeskSound::Tap,DeskSound::Silent,DeskSound::Click})
                check(trial.passed(outcome)==(expected==outcome));
            check(trial.browserPassed(expected,observed)==
                  (expected!=DeskSound::Silent || verdict==Verdict::Password));
        }
    }
}
static void frameWait(HWND host) {
    using namespace std::chrono;
    FrameWait wait;
    MSG msg{};
    auto deadline=steady_clock::now()+seconds(2);
    for(int i=0;i<2;++i) {
        check(PostMessageW(host,WM_APP,0,0)!=FALSE);
        check(PeekMessageW(&msg,host,WM_APP,WM_APP,PM_NOREMOVE)!=FALSE);
        wait.until(deadline);
        check(steady_clock::now()<deadline);
        check(PeekMessageW(&msg,host,WM_APP,WM_APP,PM_REMOVE)!=FALSE);
    }
    // Replace the outstanding deadline and make progress without any input.
    auto next=steady_clock::now()+milliseconds(5);
    while(steady_clock::now()<next) {
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        wait.until(next);
    }
    check(steady_clock::now()<deadline);
}
static void expect(const RAWINPUT& packet,DeskSound wanted,Verdict result=Verdict::Allow) {
    TestProbe::result=result;
    TestProbe::preparations=0;
    npr::Workbench desk;
    desk.setLive(true);
    for(int i=0;i<80;i++) desk.advance(1./240);
    TapGuard<TestProbe> guard;
    DesktopInput::apply(packet,desk,guard,FocusTiming::Clock::now()+desktopFrame);
    bool released=packet.header.dwType==RIM_TYPEMOUSE &&
                  (packet.data.mouse.usButtonFlags&RI_MOUSE_LEFT_BUTTON_UP);
    check(TestProbe::preparations==(released?1:0));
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
static void keyPrivacy() {
    DesktopInput input;
    npr::Workbench desk;
    input.showKeys(true,desk);
    check(!input.showingKeys());
    desk.setLive(true);
    for(int i=0;i<80;i++) desk.advance(1./240);
    TapGuard<TestProbe> guard;
    auto send=[&](unsigned scan,bool detailed) {
        RAWINPUT packet{};
        packet.header.dwType=RIM_TYPEKEYBOARD;
        packet.data.keyboard.MakeCode=USHORT(scan);
        DesktopInput::apply(packet,desk,guard,FocusTiming::Clock::now()+desktopFrame,detailed);
    };
    TestProbe::result=Verdict::Pending;
    send(30,true);
    send(48,true); // B cannot reuse A's permission
    guard.poll(desk);
    check(!desk.advance(1./60).bench.press[1].legend);
    TestProbe::result=Verdict::Allow;
    guard.poll(desk);
    auto press=desk.advance(1./60).bench.press[1];
    check(press.legend && !std::wcscmp(press.legend,L"A") && press.key.row==2 && press.key.col==1);
    // Names of the active layout replace the printed ones, on the next key.
    KeyNames french;
    french.at[0x10]=L"A";
    RAWINPUT q{};
    q.header.dwType=RIM_TYPEKEYBOARD;
    q.data.keyboard.MakeCode=0x10;
    npr::Workbench other;
    other.setBoard(Board::of(paw::Standard::ISO,BoardSize::Full));
    other.setLive(true);
    for(int i=0;i<80;i++) other.advance(1./240);
    auto strike=[&] {
        DesktopInput::apply(q,other,guard,FocusTiming::Clock::now()+desktopFrame,true,&french);
        guard.poll(other);
        KeyCue cue;
        for(int i=0;i<60;i++) for(auto p:other.advance(1./240).bench.press) if(p.legend) cue={p.key,p.legend};
        for(int i=0;i<60;i++) other.advance(1./240);
        return cue;
    };
    auto cue=strike();
    check(cue.legend==french.at[0x10].c_str() && cue.key.row==1 && cue.key.col==1);
    q.data.keyboard.MakeCode=0x1d;
    q.data.keyboard.Flags=RI_KEY_E1;
    cue=strike();
    check(cue.legend && !std::wcscmp(cue.legend,L"Pause") && cue.key.row==5);
    TestProbe::result=Verdict::Password;
    send(48,true);
    guard.poll(desk);
    for(auto p:desk.advance(1./60).bench.press) check(!p.legend && p.key.row<0);
    TestProbe::result=Verdict::Allow;
    send(30,true);
    guard.reset();
    send(48,false);
    guard.poll(desk);
    bool generic=false;
    for(int i=0;i<120;i++) {
        for(auto p:desk.advance(1./240).bench.press) {
            check(!p.legend);
            generic|=p.drop>0;
        }
    }
    check(generic);
}
static void foregroundPreparation(HWND host,HWND first,HWND second) {
    struct Guard {
        HWND target=nullptr;
        int calls=0;
        bool prepare(HWND window) {target=window;return ++calls!=2;}
    } guard;
    ForegroundPreparation foreground;
    int samples=0;
    auto poll=[&](ULONGLONG now,HWND active) {
        return foreground.poll(guard,host,now,[&]{++samples;return active;});
    };
    check(!poll(0,nullptr) && !poll(100,nullptr));
    check(!poll(200,host) && !poll(300,host));
    check(!poll(400,first) && !poll(499,first) && samples==5);
    check(!poll(500,second) && guard.calls==0);
    check(poll(600,second) && guard.target==second);
    check(!poll(700,second) && !poll(800,first));
    // A busy or unavailable provider does not cause a retry loop.
    check(!poll(900,first) && !poll(1000,first) && guard.calls==2 && guard.target==first);
    foreground={};
    check(!poll(1010,first) && poll(1110,first) && guard.calls==3);
}
static void focusChanges(HWND field) {
    using namespace std::chrono;
    FocusWatch watch,other;
    check(!watch.start(nullptr));
    check(watch.finish(Verdict::Allow)==Verdict::Block);
    check(watch.start(field));
    check(!other.start(field));
    check(watch.finish(Verdict::Allow)==Verdict::Allow);
    check(watch.start(field));
    check(watch.finish(Verdict::ElementChanged)==Verdict::ElementChanged);
    // Two virtual children share the same hidden HWND. Announce a focus
    // change without changing the user's actual keyboard focus.
    check(watch.start(field));
    NotifyWinEvent(EVENT_OBJECT_FOCUS,field,OBJID_CLIENT,1);
    NotifyWinEvent(EVENT_OBJECT_FOCUS,field,OBJID_CLIENT,2);
    MSG msg{};
    FrameWait wait;
    auto until=steady_clock::now()+milliseconds(40);
    do {
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        wait.until(until);
    } while(steady_clock::now()<until);
    check(watch.finish(Verdict::Allow)==Verdict::FocusChanged);
    check(watch.start(field));
    watch.stop();
    check(watch.finish(Verdict::Allow)==Verdict::Block);
    check(other.start(field));
    check(other.finish(Verdict::Allow)==Verdict::Allow);
}
static void pacing() {
    using namespace std::chrono_literals;
    const auto start=FramePace{}.next+std::chrono::hours(1);
    FramePace pace;
    pace.reset(start);
    check(pace.advance(start,false) && pace.next==start+desktopFrame);
    check(!pace.advance(pace.next,true) && pace.next==start+3*desktopFrame);
    // A key just after a calm frame gets the ordinary next frame, and
    // the password recheck still lands 4 ms before that presentation.
    auto pressed=start+desktopFrame+5ms;
    pace.wake(pressed);
    check(pace.next==start+2*desktopFrame);
    check(FocusWindow{pressed}.target(pace.next)==pace.next-4ms);
    // Later packets of a burst must not pull the deadline in again.
    pace.wake(pressed+1ms);
    check(pace.next==start+2*desktopFrame);
    // Keep the full rate until even the slowest check has expired.
    for(auto now=pace.next;now<pressed+approvalLimit+120ms;now=pace.next)
        check(pace.advance(now,true) && pace.next==now+desktopFrame);
    auto late=pressed+501ms;
    pace.reset(late);
    check(!pace.advance(late,true) && pace.next==late+2*desktopFrame);
    // A key in the second half of a calm interval presents at once.
    pace.wake(late+25ms);
    check(pace.next==late+25ms);
}
static void privacyAndWindow() {
    using namespace std::chrono_literals;
    const auto start=FocusWindow::Clock::now();
    FocusWindow window{start,start+2ms,start+13ms};
    check(window.target(start+17ms)==start+13ms);
    check(window.target(start+2ms)==start+desktopFrame-2ms);
    check(window.verdict(Verdict::Allow,start+17ms)==Verdict::Allow);
    check(window.verdict(Verdict::Allow,start+20999us)==Verdict::Allow);
    check(window.verdict(Verdict::Allow,start+21ms)==Verdict::Expired);
    // Neither slow focus acquisition nor a stale comparison needs a WinEvent.
    window.recheck=start+33ms;
    window.first=start+16ms;
    check(window.verdict(Verdict::Allow,start+34ms)==Verdict::Expired);
    window.first=start+15999us;
    check(window.verdict(Verdict::Allow,start+39999us)==Verdict::Allow);
    check(window.verdict(Verdict::Allow,start+40ms)==Verdict::Expired);
    for(auto denial:{Verdict::Block,Verdict::Password,Verdict::FocusChanged,Verdict::ElementChanged})
        check(window.verdict(denial,start+100ms)==denial);
    check(focusVerdict(S_OK,TRUE)==Verdict::Allow);
    check(focusVerdict(S_OK,FALSE)==Verdict::ElementChanged);
    check(focusVerdict(S_FALSE,TRUE)==Verdict::Block);
    check(focusVerdict(E_ACCESSDENIED,TRUE)==Verdict::Block);
    VARIANT value{};
    check(fieldVerdict(S_OK,value)==Verdict::Block);
    value.vt=VT_BOOL;
    value.boolVal=VARIANT_TRUE;
    check(fieldVerdict(S_OK,value)==Verdict::Password);
    check(fieldVerdict(E_ACCESSDENIED,value)==Verdict::Block);
    value.boolVal=1;
    check(fieldVerdict(S_OK,value)==Verdict::Block);
    value.boolVal=VARIANT_FALSE;
    check(fieldVerdict(E_ACCESSDENIED,value)==Verdict::Block);
    check(fieldVerdict(S_FALSE,value)==Verdict::Block);
    check(fieldVerdict(S_OK,value)==Verdict::Allow);
    // Exercise actual window styles without bringing a window to the front.
    HINSTANCE instance=GetModuleHandleW(nullptr);
    DWORD styles=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP;
    HWND host=CreateWindowExW(styles,L"STATIC",nullptr,WS_POPUP,
                              0,0,400,340,nullptr,nullptr,instance,nullptr);
    check(host!=nullptr);
    frameWait(host);
    check(RawRegistration::watch(host) && RawRegistration::watch(host));
    RawRegistration::unwatch(host);
    check(RawRegistration::watched==host && RawRegistration::subscribers==1);
    RawRegistration::unwatch(host);
    check(!RawRegistration::watched && !RawRegistration::subscribers);
    auto field=[&](DWORD flags) {
        return CreateWindowExW(0,L"EDIT",nullptr,WS_CHILD|flags,0,0,100,20,
                               host,nullptr,instance,nullptr);
    };
    HWND plain=field(0),secret=field(ES_PASSWORD);
    check(plain && secret && !nativePassword(plain) && nativePassword(secret));
    foregroundPreparation(host,plain,secret);
    focusChanges(plain);
    check(nativePassword(nullptr));
    FocusSnapshot original{host,plain};
    check(original.accepts({host,plain},119ms));
    check(!original.accepts({host,plain},120ms));
    check(!original.accepts({host,secret},1ms));
    check(!original.accepts({nullptr,plain},1ms));
    check(!original.accepts({},1ms));
    for(int percent:{40,100,140,40}) {
        check(placeDesktop(host,{-20,600},percent));
        RECT r{};
        check(GetWindowRect(host,&r) && r.right==-20 && r.bottom==600);
        check(r.right-r.left==4*percent && r.bottom-r.top==34*percent/10);
        RECT box{};
        check(keepColumns(host,percent,3*percent));
        check(GetWindowRgnBox(host,&box)==SIMPLEREGION && box.left==percent && box.right==3*percent && box.bottom==r.bottom-r.top);
        check(keepColumns(host,0,4*percent) && GetWindowRgnBox(host,&box)==ERROR);
        for(bool pass:{true,false}) {
            check(setTransparent(host,pass));
            auto style=GetWindowLongPtrW(host,GWL_EXSTYLE);
            check(((style&WS_EX_TRANSPARENT)!=0)==pass);
            check(((style&WS_EX_LAYERED)!=0)==pass);
            check((style&styles)==styles);
        }
    }
    check(!IsWindowVisible(host));
    check(DestroyWindow(host)!=FALSE);
}
// Where the paws take hold, and the window that carries the cat there.
static void visit() {
    constexpr Area screen{0,0,1920,1080},work{0,0,1920,1032},bar{0,1032,1920,1080};
    check(Taskbar::edge(bar,screen,work,true,false)==1032);
    // Slid out of the way by an automatic hide, or covered by a full-screen window.
    check(Taskbar::edge({0,1078,1920,1126},screen,screen,true,false)==1078);
    check(Taskbar::edge({0,1090,1920,1138},screen,screen,true,false)==1080);
    check(Taskbar::edge(bar,screen,work,true,true)==1080);
    // A bar at the top or the side leaves the lower edge of the screen.
    check(Taskbar::edge({0,0,1920,48},screen,{0,48,1920,1080},true,false)==1080);
    check(Taskbar::edge({0,0,62,1080},screen,{62,0,1920,1080},true,false)==1080);
    // Another shell may reserve room without a window we know.
    check(Taskbar::edge({},screen,work,false,false)==1032);
    check(Taskbar::edge({-2560,1392,0,1440},{-2560,0,0,1440},{-2560,0,0,1392},true,false)==1392);
    HINSTANCE instance=GetModuleHandleW(nullptr);
    // Far outside every monitor.
    constexpr int away=-30000;
    HWND host=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP,L"STATIC",nullptr,WS_POPUP,
                              away,away,400,340,nullptr,nullptr,instance,nullptr);
    check(host!=nullptr);
    HWND front=GetForegroundWindow();
    VisitWindow carrier;
    check(carrier.create(host) && carrier.create(host) && GetWindow(carrier.handle(),GW_OWNER)==host);
    auto style=[&]{return GetWindowLongPtrW(carrier.handle(),GWL_EXSTYLE);};
    constexpr LONG_PTR through=WS_EX_TRANSPARENT|WS_EX_LAYERED,quiet=WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW;
    check((style()&through)==through && (style()&quiet)==quiet);
    Area whole{away-700,away,away+400,away+500};
    carrier.cover({away-100,away+20,away+300,away+360},whole);
    RECT r{};
    check(GetWindowRect(carrier.handle(),&r) && r.left==whole.left && r.top==whole.top && r.right==whole.right && r.bottom==whole.bottom);
    // Pictures inside the window never move it. One outside does.
    carrier.cover({away-600,away+100,away-200,away+440},{away,away,away+1,away+1});
    check(carrier.region().left==whole.left && carrier.region().bottom==whole.bottom);
    carrier.cover({away-900,away,away-500,away+340},whole);
    check(carrier.region().left==away-900 && carrier.region().right==whole.right);
    carrier.show();
    check(carrier.visible() && IsWindowVisible(carrier.handle()) && GetForegroundWindow()==front);
    // Only the face takes clicks, and they reach the owner.
    carrier.reach(true);
    check(!(style()&through) && (style()&quiet)==quiet);
    MSG msg{};
    while(PeekMessageW(&msg,host,0,0,PM_REMOVE)) {}
    SendMessageW(carrier.handle(),WM_LBUTTONUP,0,0);
    check(PeekMessageW(&msg,host,VisitWindow::poke,VisitWindow::poke,PM_REMOVE)!=FALSE);
    SendMessageW(carrier.handle(),WM_RBUTTONUP,0,0);
    check(PeekMessageW(&msg,host,WM_RBUTTONUP,WM_RBUTTONUP,PM_REMOVE)!=FALSE);
    check(SendMessageW(carrier.handle(),WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
    carrier.hide();
    check(!carrier.visible() && !IsWindowVisible(carrier.handle()) && (style()&through)==through);
    carrier.destroy();
    check(!carrier.handle() && DestroyWindow(host));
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
    browserTiming();
    trialChecks();
    keyPrivacy();
    pacing();
    privacyAndWindow();
    visit();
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
    expect(key,DeskSound::Silent,Verdict::Block);
    expect(key,DeskSound::Silent,Verdict::Password);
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
