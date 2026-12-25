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
#include "camera_win.hpp"
#include "frame_wait_win.hpp"
#include "settings_win.hpp"
#include "autonomy_menu_win.hpp"
#include "cats_menu_win.hpp"
#include "command_win.hpp"
#include "music_win.hpp"
#include "panel_win.hpp"
#include "screens_win.hpp"
#include "startup_win.hpp"
#include "visit_win.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <chrono>
#include <cwchar>

namespace {
using namespace paw;
constexpr UINT trayMessage=WM_APP+1,panelMessage=WM_APP+2;
// The flat cat and the turntable are shelved. Set this to offer them in the
// menu again. The flat cat still stands in when 3D cannot start.
constexpr bool archivedViews=false;
constexpr unsigned gestureCount=unsigned(Gesture::Count);
static_assert(int(Text::GesturePounce)-int(Text::GestureBeckon)+2==int(gestureCount));
const wchar_t* gestureName(unsigned i) {return tr(Text::GestureBeckon+int(i-1));}
template<size_t n> void copyText(wchar_t (&to)[n],const std::wstring& text) {wcsncpy_s(to,text.c_str(),_TRUNCATE);}
// One formatted line, whatever its length in the current language.
template<class... Values> std::wstring format(Text id,Values... values) {
    wchar_t text[512]{};
    _snwprintf_s(text,_TRUNCATE,tr(id),values...);
    return text;
}
int say(HWND owner,Text id,UINT style) {return MessageBoxW(owner,tr(id),L"PawCloser",style);}
class App {
    HWND hwnd=nullptr;
    Motion motion;
    Metrics metrics;
    Benchmark benchmark;
    std::unique_ptr<Graphics> graphics;
    DesktopSettings settings;
    SettingsFile store;
    bool settingsReadOnly=false;
    bool pass=false,dragging=false,pressed=false;
    bool rebuild=true,suspended=false,locked=false,watching=false;
    bool preview=false,spin=true,dirty=true;
    float angle=0;
    npr::Animator animator;
    npr::Workbench workbench;
    DesktopInput input;
    CameraWorker camera;
    PanelProcess panel;
    std::vector<Screen> panelScreens; // refreshed now and then while the panel is open
    bool panelStartup=false;
    unsigned panelTicks=0;
    bool panelReady=false,panelFailed=false;
    MusicCapture music;
    ShiftClock shift;
    // A visit to the taskbar. The desk stays here and the cat gets a window
    // of its own, handed over while both show the same cat.
    VisitWindow visit;
    Taskbar bar;
    npr::Sill sill;
    HMONITOR ground=nullptr;
    int handed=0;
    bool perched=false,vacant=false,visitFailed=false;
    static constexpr int handover=5; // frames
    VisionOptions vision;
    HandGestures gestures;
    unsigned revocations=0;
    struct VisionStats {
        unsigned recognized[gestureCount]{},accepted[gestureCount]{};
        ULONGLONG maxSampleAge=0,maxCandidateAge[gestureCount]{};
        double confirmation=0,maxPresent=0;
        bool hasRecognition=false,hasPresent=false;
    } visionStats;
    FramePace pace;
    npr::Footprint footprint;
    Area kept{}; // columns of the window in use, and its size
    unsigned calmFrames=0;
    bool hidden=false,inMenu=false;
    static constexpr UINT_PTR desktopTimer=1,cameraTimer=2,panelTimer=3;
    bool working=false;
    bool paused=false;
    POINT origin{},down{};
    int dpi=96;
    std::vector<Screen> screens; // as last listed for the menu
    HKL typing=GetKeyboardLayout(0);
    ULONGLONG nextLayoutCheck=0;
    UINT taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    NOTIFYICONDATAW icon{};
    void tray() {
        icon.cbSize=sizeof(icon); icon.hWnd=hwnd; icon.uID=1;
        icon.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
        icon.uCallbackMessage=trayMessage;
        icon.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        wcscpy_s(icon.szTip,L"PawCloser");
        Shell_NotifyIconW(NIM_ADD,&icon);
    }
    bool updateTip() {
        icon.hIcon=LoadIconW(nullptr,camera.active()?IDI_WARNING:IDI_APPLICATION);
        std::wstring tip=L"PawCloser · ";
        // The camera comes first, in case a long line is cut off.
        if(camera.active()) tip+=std::wstring(tr(Text::TipCamera))+L" · ";
        tip+=workbench.musical()?tr(Text::TipMusic):input.showingKeys()?tr(Text::TipKeys):
             input.enabled()?tr(Text::TipSync):settings.cats.name(working?workbench.expected():settings.cats.current);
        copyText(icon.szTip,tip);
        return Shell_NotifyIconW(NIM_MODIFY,&icon)!=FALSE;
    }
    void stopCamera(bool error=false) {
        if(camera.active()) {
            camera.stop();
            KillTimer(hwnd,cameraTimer);
            RawRegistration::unwatch(hwnd);
            gestures={};
            workbench.clearVision();
            DeskAudio::stop();
            updateTip();
        }
        if(error) {
            icon.uFlags|=NIF_INFO;
            icon.dwInfoFlags=NIIF_WARNING;
            copyText(icon.szInfoTitle,std::wstring(L"PawCloser · ")+tr(Text::CameraOffTitle));
            copyText(icon.szInfo,tr(Text::CameraOffBody));
            Shell_NotifyIconW(NIM_MODIFY,&icon);
            icon.uFlags&=~NIF_INFO;
        }
    }
    void startCamera() {
        if(camera.active() || hidden || suspended || locked || !working) return;
        // The consent dialog pumps session messages even without Raw Input.
        if(!RawRegistration::watch(hwnd)) {stopCamera(true);return;}
        unsigned before=revocations;
        inMenu=true;
        int answer=say(hwnd,Text::CameraConsent,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION);
        inMenu=false;
        if(IsWindow(hwnd)) visibility();
        if(answer!=IDYES || before!=revocations || !IsWindow(hwnd) || hidden || suspended || !working) {
            RawRegistration::unwatch(hwnd);
            return;
        }
        if(!camera.start(vision.device,false,vision.enabled[int(Gesture::Heart)])) {
            RawRegistration::unwatch(hwnd);
            stopCamera(true);
        } else if(!updateTip() || !SetTimer(hwnd,cameraTimer,250,nullptr)) stopCamera(true);
    }
    void cameraMenu(HMENU root,bool options) {
        if(camera.active()) AppendMenuW(root,MF_STRING,StopCamera,tr(Text::CameraStop));
        else AppendMenuW(root,hidden || suspended?MF_GRAYED:MF_STRING,StartCamera,tr(Text::CameraStart));
        auto opts=options?DeskAudio::submenu(root,tr(Text::GestureOptions)):nullptr;
        if(!opts) return;
        auto toggle=[&](UINT id,const wchar_t* label,bool on) {
            AppendMenuW(opts,on?MF_CHECKED:MF_STRING,id,label);
        };
        auto devices=DeskAudio::submenu(opts,(std::wstring(tr(Text::DeviceNumber))+(camera.active()?tr(Text::StopFirst):L"")).c_str());
        if(devices) {
            for(UINT i=0;i<4;i++) AppendMenuW(devices,camera.active()?MF_GRAYED:MF_STRING,
                                               Device+i,std::to_wstring(i).c_str());
            CheckMenuRadioItem(devices,Device,Device+3,Device+vision.device,MF_BYCOMMAND);
        }
        auto levels=DeskAudio::submenu(opts,tr(Text::Sensitivity));
        if(levels) {
            for(UINT i=0;i<3;i++) AppendMenuW(levels,MF_STRING,Sensitivity+i,tr(Text::Low+int(i)));
            CheckMenuRadioItem(levels,Sensitivity,Sensitivity+2,Sensitivity+vision.sensitivity,MF_BYCOMMAND);
        }
        toggle(Mirror,tr(Text::Mirror),vision.mirror);
        if(settings.cats.volume) toggle(Purr,tr(Text::PurrOnPet),vision.purr);
        AppendMenuW(opts,MF_SEPARATOR,0,nullptr);
        for(UINT i=1;i<gestureCount;i++) {
            if(i==UINT(Gesture::Heart) && camera.active()) {
                AppendMenuW(opts,MF_GRAYED|(vision.enabled[i]?MF_CHECKED:0),
                            EnableGesture+i,(std::wstring(gestureName(i))+tr(Text::StopFirst)).c_str());
            } else toggle(EnableGesture+i,gestureName(i),vision.enabled[i]);
        }
    }
    void pollCamera() {
        HandFrame frame;
        if(!camera.poll(frame)) {stopCamera(true);return;}
        if(!frame.ms || pressed || inMenu) return;
        GestureTrace trace;
        auto cue=gestures.sample(frame,vision,workbench.atRim(),metrics.recording?&trace:nullptr);
        if(cue.action==Gesture::None) return;
        const int action=int(cue.action);
        double confirmation=0;
        if(metrics.recording) {
            confirmation=std::chrono::duration<double,std::milli>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            visionStats.hasRecognition=true;
            ++visionStats.recognized[action];
            const auto age=GetTickCount64()-frame.ms;
            visionStats.maxSampleAge=std::max(visionStats.maxSampleAge,age);
            auto& longest=visionStats.maxCandidateAge[action];
            longest=std::max(longest,age+trace.candidateMs);
        }
        if(!workbench.gesture(cue)) return;
        if(metrics.recording) {
            ++visionStats.accepted[action];
            visionStats.confirmation=confirmation;
        }
        if(cue.action==Gesture::Pet && vision.purr) DeskAudio::purr(settings.cats.volume);
    }
    // Listening to the speakers replaces listening to the keyboard and mouse.
    // The grant to do so lasts for this run, like the camera.
    void setMusic(bool on) {
        if(on==workbench.musical()) return;
        if(on && (!working || (!hidden && !music.start()))) {
            say(hwnd,Text::MusicFailed,MB_ICONWARNING);
            return;
        }
        DeskAudio::stop();
        if(on) {
            input.clear(workbench);
            input.pause();
        } else music.stop();
        workbench.setMusic(on);
        if(!on && input.enabled()) sync(true);
        updateTip();
    }
    void changeCat(int next) {
        if(workbench.relieve(next,settings.cats.animated)) shift.restart();
        updateTip();
    }
    void followShift(double dt) {
        // A deferred change keeps its place. Never queue a second one.
        if(shift.tick(workbench.changing()?0:dt,settings.cats.minutes)) {
            int next=settings.cats.next(workbench.resident());
            if(next>=0) changeCat(next);
        }
        if(workbench.resident()!=settings.cats.current) {
            settings.cats.current=workbench.resident();
            saveSettings();
            updateTip();
        }
        auto voice=workbench.takeVoice();
        if(voice==npr::CatCall::None || !settings.cats.volume) return;
        // The newcomer announces itself and the one leaving answers.
        int who=voice==npr::CatCall::Arrive?workbench.expected():workbench.resident();
        DeskAudio::call(npr::breeds[who].voice,voice==npr::CatCall::Answer,settings.cats.volume);
    }
    void sync(bool on) {
        if(!on) {
            input.stop(hwnd);
            DeskAudio::stop();
        } else if(!input.start(hwnd,hidden)) {
            say(nullptr,Text::SyncFailed,MB_ICONWARNING);
        }
        workbench.setLive(input.enabled());
        updateTip();
    }
    // Take up following again where a launch, a lock or sleep left it.
    void resumeSync() {
        if(settings.follow && working && !benchmark.active() && !input.enabled() && !locked && !suspended && !workbench.musical()) sync(true);
    }
    // Switch between the flat cat, the turntable and the desk.
    void show(bool on,bool desk) {
        stopCamera();
        setMusic(false);
        if(input.enabled()) sync(false);
        else if(working) DeskAudio::stop();
        preview=on;
        working=on && desk;
        spin=false; angle=working?0.f:npr::pi/3; rebuild=true;
        paused=false; animator=npr::Animator{};
        workbench=npr::Workbench{unsigned(GetTickCount64())};
        workbench.show(settings.typing?npr::Demo::Keys:npr::Demo::Rest);
        workbench.seatNow(settings.cats.current);
        shift.restart();
        if(working) {
            furnish();
            if(!watching) watching=RawRegistration::watch(hwnd);
            if(watching) workbench.configure(settings.autonomy);
            else say(hwnd,Text::LockWatchFailed,MB_ICONWARNING);
        }
        motion.resume();updateTip();
        resumeSync();
    }
    void saveSettings() {
        if(!settingsReadOnly && !store.save(settings)) {
            settingsReadOnly=true;
            say(hwnd,Text::SaveFailed,MB_ICONWARNING);
        }
    }
    void fullscreenTimer() {
        auto& rules=settings.fullscreen;
        if(rules.mode==FullscreenRules::Off) KillTimer(hwnd,desktopTimer);
        else if(!SetTimer(hwnd,desktopTimer,350,nullptr)) {
            rules.mode=FullscreenRules::Off;
            say(hwnd,Text::FullscreenFailed,MB_ICONWARNING);
        }
        visibility();
    }
    void visibility() {
        if((inMenu && !camera.active()) || suspended) return;
        const auto& rules=settings.fullscreen;
        HWND other=GetForegroundWindow();
        bool hide=rules.mode!=FullscreenRules::Off && fillsMonitor(hwnd,other) && rules.matches(other);
        if(hide==hidden) return;
        hidden=hide;
        if(hidden) {
            stopCamera();
            music.stop();
            metrics.pause();
            input.pause();
            updateTip();
            input.clear(workbench);
            DeskAudio::stop();
            if(pressed) ReleaseCapture();
            visit.hide();
            ShowWindow(hwnd,SW_HIDE);
        } else {
            if(workbench.musical()) {
                if(!music.start()) setMusic(false);
            } else if(input.enabled()) sync(true);
            ShowWindow(hwnd,SW_SHOWNOACTIVATE);
            dirty=true;
        }
    }
    void resize(POINT anchor,int scale) {
        if(!placeDesktop(hwnd,anchor,scale,dpi)) return;
        settings.percent=scale;
        rebuild=true;
    }
    // Take the remembered spot on the chosen display. Also the way back from
    // an unplugged display, a new resolution or a change of scaling.
    void settle() {
        auto list=listScreens();
        auto screen=settings.perch.choose(list);
        if(!screen) return;
        auto spot=settings.perch.settle(*screen,settings.percent);
        RECT now{};
        GetWindowRect(hwnd,&now);
        dpi=screen->dpi;
        if(area(now)==spot) return;
        SetWindowPos(hwnd,HWND_TOPMOST,spot.left,spot.top,spot.width(),spot.height(),SWP_NOACTIVATE);
        rebuild|=area(now).width()!=spot.width();
    }
    // Remember where the cat was left.
    void keepSpot() {
        RECT now{};
        auto list=listScreens();
        if(!GetWindowRect(hwnd,&now)) return;
        if(auto screen=Perch::under(list,(now.left+now.right)/2,(now.top+now.bottom)/2)) {
            settings.perch.keep(*screen,area(now));
            saveSettings();
            settle();
        }
    }
    void home(int scale) {
        if(benchmark.active()) {
            // Comparable runs need the same number of pixels on every machine.
            RECT work{};
            if(SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)) resize({work.right-20,work.bottom-12},scale);
            return;
        }
        settings.perch.home.clear();
        auto list=listScreens();
        if(auto screen=settings.perch.choose(list)) settings.perch.forget(screen->id);
        settings.percent=scale;
        settle();
        saveSettings();
    }
    // A stream or a benchmark sees a single window, so the whole trip has to
    // fit in one picture there.
    bool layered() const {
        return working && !visitFailed && !benchmark.active() && settings.stream==Stream::Off;
    }
    // Measure the way to the taskbar. A cat that holds on keeps its place.
    void survey() {
        RECT desk{};
        MONITORINFO info{};
        info.cbSize=sizeof(info);
        if(!perched || !ground) ground=MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
        if(!GetWindowRect(hwnd,&desk) || !GetMonitorInfoW(ground,&info)) return;
        bar.on(ground);
        npr::Sill next(area(desk),area(info.rcMonitor),bar.edge(info,Taskbar::hiddenBy(GetForegroundWindow(),info.rcMonitor)));
        if(perched) next.stay(sill);
        sill=next;
        workbench.taskbar(sill.drop(),sill.byRight());
    }
    void endVisit() {
        visit.hide();
        handed=0;perched=vacant=false;
    }
    // The desk window first shows the cat, then both do, then the other one.
    // Returns what is left for the desk window to draw.
    npr::Shot paintVisit(const npr::Scene& scene) {
        npr::Shot still;
        if(!layered() || !graphics || !graphics->threeD()) {
            endVisit();
            return still;
        }
        const bool away=workbench.away();
        handed=std::clamp(handed+(away?1:-1),0,handover);
        if(!handed) {
            endVisit();
            return still;
        }
        if(!visit.create(hwnd)) {
            visitFailed=true;
            endVisit();
            return still;
        }
        still.layer=npr::Shot::Desk;
        still.shade=1-float(handed)/handover;
        still.empty=away && handed==handover;
        auto place=sill.at(scene,workbench);
        place.shot.shade=float(handed)/handover;
        perched=scene.perched && !place.shot.empty;
        visit.cover(sill.picture(place),sill.bounds(workbench.ontoRight()));
        auto& window=visit.region();
        graphics->presentOuting(visit.handle(),front(scene),scene,place.shot,place.x-window.left,place.y-window.top,
                                (place.cut?sill.edge():window.bottom)-window.top);
        visit.show();
        POINT p{};
        GetCursorPos(&p);
        visit.reach(perched && !pass && !pressed && sill.touches(place,p.x,p.y));
        if(perched) visit.keepAbove(bar.on(ground));
        return still;
    }
    // The desk turns to the front while the cat is away from it.
    float front(const npr::Scene& scene) const {
        if(!layered() || !(workbench.away() || handed)) return angle;
        return float(std::remainder(angle,2*npr::pi))*(1-scene.depart);
    }
    void present(const Pose& pose,const npr::Posture& posture,const npr::Scene* scene) {
        auto shot=scene?paintVisit(*scene):npr::Shot{};
        // An empty desk stays the same until something on it moves.
        bool idle=vacant && shot.empty && scene && scene->depart==1 && !workbench.musical() && !dirty;
        if(!idle) graphics->present(pose,scene?front(*scene):angle,posture,scene,settings.cats.current,shot);
        vacant=shot.empty && scene && scene->depart==1;
    }
    // Leave the empty sides of the picture to the windows below. A stream
    // needs a picture of constant size and a benchmark the whole of it.
    void trimSides() {
        RECT r{};
        if(!graphics || !GetClientRect(hwnd,&r)) return;
        auto columns=npr::Extent::whole();
        if(working && graphics->threeD() && !benchmark.active() && settings.stream==Stream::Off)
            columns=footprint.follow(graphics->extent());
        else footprint={};
        const float zoom=r.right/npr::Extent::full;
        Area next{int(std::floor(columns.left*zoom)),0,int(std::ceil(columns.right*zoom)),r.bottom};
        if(columns.left==0 && columns.right==npr::Extent::full) next={0,0,int(r.right),int(r.bottom)};
        if(!(next==kept) && keepColumns(hwnd,next.left,next.right)) kept=next;
    }
    Point pointer() const {
        POINT p{}; GetCursorPos(&p);
        if(perched) return sill.gaze(p.x,p.y);
        ScreenToClient(hwnd,&p);
        RECT r{}; GetClientRect(hwnd,&r);
        return {2.*p.x/std::max(1L,r.right)-1.,2.*p.y/std::max(1L,r.bottom)-1.};
    }
    void drag(POINT p) {
        Area spot{origin.x+p.x-down.x,origin.y+p.y-down.y};
        RECT now{};
        GetWindowRect(hwnd,&now);
        spot.right=spot.left+area(now).width();spot.bottom=spot.top+area(now).height();
        // The pointer decides which display's scaling applies.
        UINT x=96,y=96;
        if(SUCCEEDED(GetDpiForMonitor(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&x,&y)) && int(x)!=dpi) {
            dpi=int(x);
            spot=regrip(spot,p.x,p.y,Perch::width(settings.percent,dpi),Perch::height(settings.percent,dpi));
            origin={spot.left,spot.top};down=p;
            rebuild=true;
        }
        SetWindowPos(hwnd,nullptr,spot.left,spot.top,spot.width(),spot.height(),SWP_NOZORDER|SWP_NOACTIVATE);
    }
    // The keyboard on the desk, and what its caps are called.
    void furnish() {
        typing=foregroundLayout(typing);
        auto standard=settings.keyboard.standard?Standard(settings.keyboard.standard-1):
                      usualStandard(typing,GetKeyboardType(0));
        auto& next=Board::of(standard,settings.keyboard.size);
        if(&next!=&workbench.board()) {
            input.clear(workbench);
            workbench.setBoard(next);
            rebuild=true;
        }
        input.label(keyNames(typing),workbench);
        nextLayoutCheck=GetTickCount64()+500;
    }
    bool integrate(UINT cmd) {
        using C=IntegrationCommand;
        if(cmd<C::language || cmd>=C::end) return false;
        if(cmd>=C::display) {
            if(cmd-C::display<screens.size()) {
                settings.perch.home=screens[cmd-C::display].id;
                settle();
            }
        } else if(cmd==C::startup) {
            Startup startup;
            if(!startup.set(!startup.enabled())) say(hwnd,Text::StartupFailed,MB_ICONWARNING);
        } else if(cmd>=C::theme) {
            settings.theme=Theme(cmd-C::theme);
        } else if(cmd>=C::stream) {
            settings.stream=Stream(cmd-C::stream);
            setCapturable(hwnd,settings.stream!=Stream::Off);
        } else if(cmd>=C::size) {
            settings.keyboard.size=BoardSize(cmd-C::size);
            furnish();
        } else if(cmd>=C::standard) {
            settings.keyboard.standard=int(cmd-C::standard);
            furnish();
        } else {
            settings.language=Language(cmd-C::language);
            speak(settings.language);
            updateTip();
        }
        saveSettings();
        return true;
    }
    void setPass(bool on) {
        if(setTransparent(hwnd,on)) pass=on;
    }
    PanelView view() {
        PanelView v{settings,vision};
        v.resident=workbench.resident();
        v.changing=workbench.changing();
        v.working=working;v.quiet=hidden || suspended;
        v.sync=input.enabled();v.keys=input.showingKeys();
        v.music=workbench.musical();v.musicMissing=music.unavailable();
        v.measuring=metrics.recording;
        v.measured=v.measuring || !metrics.intervals.empty() || camera.active() || visionStats.hasRecognition;
        v.camera=camera.active();v.pass=pass;v.startup=panelStartup;
        v.screens=panelScreens;
        if(auto screen=settings.perch.choose(panelScreens)) v.screen=screen->id;
        if(graphics) v.gpu=graphics->description;
        return v;
    }
    void lookAround() {
        panelTicks=0;
        panelScreens=listScreens();
        panelStartup=Startup{}.enabled();
    }
    void openPanel() {
        if(panel.active()) {panel.raise();return;}
        if(!panel.start(hwnd,panelMessage) || !SetTimer(hwnd,panelTimer,250,nullptr)) {
            brokenPanel();
            return;
        }
        panelReady=false;
        lookAround();
        panel.translate(PanelView::words());
        panel.publish(view().state());
    }
    void brokenPanel() {
        closePanel();
        panelFailed=true;
        say(hwnd,Text::SettingsFailed,MB_ICONWARNING);
    }
    void closePanel() {
        KillTimer(hwnd,panelTimer);
        panel.close();
    }
    void readPanel() {
        std::vector<std::string> lines;
        const bool open=panel.take(lines);
        for(auto& line:lines) {
            if(line=="ready") {panelReady=true;panelFailed=false;continue;}
            // A dialog or the menu is up, or the cat is being carried. Only
            // turning the camera off never has to wait.
            if((inMenu || pressed) && line!="camera 0") continue;
            if(auto request=PanelRequest::parse(line)) obey(*request);
            if(!IsWindow(hwnd)) return;
        }
        if(!open) {
            if(panelReady) closePanel();
            else brokenPanel();
            return;
        }
        lookAround();
        panel.publish(view().state());
    }
    void obey(const PanelRequest& request) {
        DiscardOnReturn discard{camera};
        if(request.key=="display") {
            screens=listScreens();
            for(size_t i=0;i<screens.size();i++) if(screens[i].number==request.a) {
                integrate(IntegrationCommand::display+UINT(i));
                break;
            }
            return;
        }
        if(request.key=="cat.rename") {
            if(request.a<0 || request.a>=Roster::count) return;
            settings.cats.rename(request.a,request.text);
            saveSettings();
            updateTip();
            return;
        }
        // Task Manager may have changed it since the last look.
        if(request.key=="startup") lookAround();
        const UINT cmd=panelCommand(request,view());
        if(!cmd) return;
        if(cmd==StartCamera || cmd==ShowKeys || cmd==FullscreenRules::Add || cmd==Report) {
            // These open a dialog. It belongs to the cat, not the panel.
            metrics.pause();
            holdStill();
            SetForegroundWindow(hwnd);
        }
        const auto before=settings.language;
        choose(cmd);
        if(IsWindow(hwnd) && settings.language!=before) panel.translate(PanelView::words());
    }
    void report() {
        auto stats=metrics.finish();
        std::wstring message=graphics?graphics->description:L"";
        auto add=[&](const std::wstring& text,const wchar_t* lead=L"\n") {message+=lead+text;};
        add(format(Text::StatsSummary,unsigned(metrics.intervals.size()),settings.percent));
        wchar_t spread[128]{};
        swprintf_s(spread,L"P50 %.2f ms   P95 %.2f ms   P99 %.2f ms",stats.p50,stats.p95,stats.p99);
        add(spread);
        add(format(Text::StatsSlow,stats.slowPercent));
        if(calmFrames) add(format(Text::StatsIdle,calmFrames));
        if(camera.active() || visionStats.hasRecognition) {
            auto& v=visionStats;
            for(unsigned i=1;i<gestureCount;i++) {
                add(gestureName(i));
                add(format(Text::StatsGesture,v.recognized[i],v.accepted[i]),L"  ");
                if(v.recognized[i] && i!=unsigned(Gesture::Track))
                    add(format(Text::StatsCandidate,unsigned(v.maxCandidateAge[i])),L" · ");
            }
            if(v.hasRecognition) add(format(Text::StatsSample,unsigned(v.maxSampleAge)));
            if(v.hasPresent) add(format(Text::StatsPresent,v.maxPresent),L" · ");
        }
        inMenu=true;
        MessageBoxW(hwnd,message.c_str(),(std::wstring(L"PawCloser · ")+tr(Text::StatsTitle)).c_str(),MB_OK);
        inMenu=false;camera.discard();
    }
    void menu() {
        if(inMenu) return;
        metrics.pause();
        HMENU root=CreatePopupMenu();
        if(!root) return;
        auto item=[&](UINT id,const wchar_t* label,bool checked=false){
            AppendMenuW(root,MF_STRING|(checked?MF_CHECKED:0),id,label);
        };
        auto sep=[&]{AppendMenuW(root,MF_SEPARATOR,0,nullptr);};
        // The settings window holds everything else. Without one that works,
        // the menu has to.
        const bool installed=PanelProcess::installed(),brief=installed && !panelFailed;
        if(installed) {item(OpenPanel,tr(Text::SettingsItem)); sep();}
        if(archivedViews) item(Preview,tr(Text::Turntable),preview && !working);
        // Otherwise only needed to retry after 3D failed.
        if(archivedViews || !working) item(Workbench3D,tr(Text::Workbench),working);
        if(preview && !working) {
            auto chosen=[&](npr::Action a){return !animator.cycling() && animator.target()==a;};
            item(Cycle,tr(Text::DemoCycle),animator.cycling());
            item(Sit,tr(Text::Sit),chosen(npr::Action::Sit));
            item(Lie,tr(Text::Lie),chosen(npr::Action::Lie));
            item(Crawl,tr(Text::Crawl),chosen(npr::Action::Crawl));
            item(Stand,tr(Text::Stand),chosen(npr::Action::Stand));
        } else {
            item(Call,tr(Text::Call)); item(Return,tr(Text::Return));
            if(working) {
                if(!brief) catsMenu(root,settings.cats,workbench.resident(),workbench.changing(),hidden || suspended);
                item(MusicDesk,tr(music.unavailable()?Text::MusicMissing:Text::MusicDesk),workbench.musical());
                if(!brief) autonomyMenu(root,settings.autonomy);
                cameraMenu(root,!brief);
            }
            // Only the desk has a keyboard. Choosing this also opens it.
            if(input.enabled() || !workbench.musical())
                item(SyncInput,tr(input.enabled()?Text::SyncStop:Text::SyncStart),input.enabled());
            if(working) {
                // Turning names off stays one click away.
                if(input.enabled() && !hidden && !workbench.musical() && (!brief || input.showingKeys()))
                    item(ShowKeys,tr(Text::ShowKeys),input.showingKeys());
                if(!brief) settings.audio.menu(root,hidden || suspended);
            }
            if(!brief && !input.enabled() && !workbench.musical()) item(Tap,tr(Text::DemoTyping),settings.typing);
        }
        if(!brief) {
            if(preview) {
                if(!working) item(PauseMotion,tr(paused?Text::DemoResume:Text::DemoPause));
                sep();
                item(Spin,tr(Text::Spin),spin);
                item(Front,tr(Text::ViewFront));item(Quarter,tr(Text::ViewQuarter));
                item(Profile,tr(Text::ViewSide));item(Back,tr(Text::ViewBack));
            }
            settings.fullscreen.menu(root);
            streamMenu(root,settings.stream);
            if(working) keyboardMenu(root,settings.keyboard);
            screens=listScreens();
            displayMenu(root,screens,settings.perch.choose(screens));
            languageMenu(root,settings.language);
            item(IntegrationCommand::startup,tr(Text::StartWithWindows),Startup{}.enabled());
        }
        sep();
        item(Pass,tr(Text::ClickThrough),pass); item(Reset,tr(Text::ResetPlace));
        if(!brief) {
            sep();
            item(Small,L"40%",settings.percent==40); item(Normal,L"100%",settings.percent==100);
            item(Large,L"140%",settings.percent==140);
            sep();
            if(graphics) AppendMenuW(root,MF_DISABLED|MF_GRAYED,0,graphics->description.c_str());
            item(AutoGPU,tr(Text::GpuAuto),settings.pref==Preference::Auto);
            item(FastGPU,tr(Text::GpuFast),settings.pref==Preference::Discrete);
            item(LowGPU,tr(Text::GpuLow),settings.pref==Preference::Integrated);
            item(SystemGPU,tr(Text::GpuSystem),settings.pref==Preference::System);
            item(SavePower,tr(Text::GpuSaver),settings.saver);
            sep();
            item(Measure,tr(metrics.recording?Text::StatsRestart:Text::StatsStart),metrics.recording);
            item(Report,tr(Text::StatsShow));
        }
        sep(); item(Quit,tr(Text::Quit));
        POINT pos{}; GetCursorPos(&pos);
        inMenu=true;
        // Include nested pickers and confirmation dialogs in the discard window.
        DiscardOnReturn discard{camera};
        holdStill();
        SetForegroundWindow(hwnd);
        UINT cmd=TrackPopupMenu(root,TPM_RETURNCMD|TPM_RIGHTBUTTON,pos.x,pos.y,0,hwnd,nullptr);
        DestroyMenu(root);
        if(!IsWindow(hwnd)) return;
        PostMessageW(hwnd,WM_NULL,0,0);
        inMenu=false;
        const auto before=settings.language;
        choose(cmd);
        if(IsWindow(hwnd) && settings.language!=before) panel.translate(PanelView::words());
    }
    struct DiscardOnReturn {
        CameraWorker& worker;
        ~DiscardOnReturn() {worker.discard();}
    };
    // Before anything that blocks rendering.
    void holdStill() {
        if(camera.active()) {gestures={};workbench.clearVision(false);}
        if(input.enabled()) {
            input.clear(workbench);
            // Don't leave a key frozen on screen for the lifetime of the menu
            // or the file picker.
            if(input.showingKeys() && graphics && !rebuild) {
                auto scene=workbench.advance(0);
                try {present({},{},&scene);}
                catch(HRESULT) {rebuild=true;}
            }
        }
    }
    // Carry out one command from the menu or the settings panel.
    void choose(UINT cmd) {
        dirty=true;
        if(cmd==OpenPanel) {openPanel();return;}
        if(cmd>=FullscreenRules::Off && cmd<FullscreenRules::End) {
            inMenu=true;
            settings.fullscreen.select(hwnd,cmd);
            inMenu=false;
            fullscreenTimer();
            saveSettings();
            return;
        }
        if(integrate(cmd)) return;
        if(working && selectAutonomy(cmd,settings.autonomy)) {
            if(watching) workbench.configure(settings.autonomy);
            saveSettings();
            return;
        }
        if(working) if(auto choice=selectCat(cmd,settings.cats);choice.handled) {
            if(choice.now>=0) changeCat(choice.now);
            if(choice.hear>=0 && !hidden && !suspended)
                DeskAudio::call(npr::breeds[choice.hear].voice,false,settings.cats.volume);
            if(choice.rename>=0) {
                auto name=settings.cats.name(choice.rename);
                inMenu=true;
                bool changed=RenamePrompt::ask(hwnd,std::wstring(tr(Text::RenameTitle))+L" · "+Roster::breedName(choice.rename),name);
                inMenu=false;
                if(!IsWindow(hwnd)) return;
                if(changed) settings.cats.rename(choice.rename,name);
                visibility();
            }
            if(cmd>=CatCommand::interval && cmd<CatCommand::animated) shift.restart();
            saveSettings();
            updateTip();
            return;
        }
        if(working && cmd>=DeskAudio::Toggle && cmd<DeskAudio::End) {
            DeskAudio::stop();
            settings.audio.play(settings.audio.select(cmd),true,hidden || suspended);
            saveSettings();
            return;
        }
        if(cmd>=Device && cmd<Device+4 && !camera.active()) vision.device=int(cmd-Device);
        if(cmd>=Sensitivity && cmd<Sensitivity+3) vision.sensitivity=int(cmd-Sensitivity);
        if(cmd>EnableGesture && cmd<EnableGesture+gestureCount) {
            auto& on=vision.enabled[cmd-EnableGesture];
            on=!on;
        }
        switch(cmd){
        case StartCamera: startCamera();return;
        case StopCamera: stopCamera();return;
        case Mirror: vision.mirror=!vision.mirror;return;
        case Purr: vision.purr=!vision.purr;if(!vision.purr) DeskAudio::stop();return;
        case MusicDesk: setMusic(!workbench.musical()); return;
        case SyncInput:
            settings.follow=!input.enabled();
            if(!settings.follow) sync(false);
            else if(working) sync(true);
            else show(true,true);
            settings.follow=input.enabled();
            break;
        case ShowKeys:
            if(input.showingKeys()) input.showKeys(false,workbench);
            else {
                inMenu=true;
                int answer=say(hwnd,Text::ShowKeysConsent,MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING);
                inMenu=false;
                if(answer==IDYES) input.showKeys(true,workbench);
            }
            updateTip();
            break;
        case Preview: case Workbench3D:
            show(!preview || working!=(cmd==Workbench3D),cmd==Workbench3D);
            break;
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
        case Tap:
            settings.typing=!settings.typing;
            motion.setTyping(settings.typing);
            workbench.show(settings.typing?npr::Demo::Keys:npr::Demo::Rest);
            break;
        case Pass: setPass(!pass); break;
        case Reset: setPass(false); home(100); break;
        case Measure: metrics.start();calmFrames=0;visionStats={};break;
        case Report: report(); break;
        case Quit: DestroyWindow(hwnd); return;
        case SavePower: settings.saver=!settings.saver; rebuild=true; break;
        case Small: case Normal: case Large:{
            RECT r{};
            if(GetWindowRect(hwnd,&r)) resize({r.right,r.bottom},cmd==Small?40:cmd==Normal?100:140);
            keepSpot();
            break;
        }
        case AutoGPU: case FastGPU: case LowGPU: case SystemGPU:
            settings.pref=Preference(cmd-AutoGPU); rebuild=true; break;
        }
        if(cmd && cmd<StartCamera) saveSettings();
    }
    LRESULT event(UINT msg,WPARAM w,LPARAM l) {
        if(msg==taskbar){tray();if(!updateTip()) stopCamera();return 0;}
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
            if(!hidden && !suspended && !inMenu && !pressed) {
                pace.wake(std::chrono::steady_clock::now());
                input.receive(l,workbench,pace.next);
            }
            // Foreground raw input requires the system's cleanup path.
            return DefWindowProcW(hwnd,msg,w,l);
        case WM_INPUT_DEVICE_CHANGE:
            if(w==GIDC_REMOVAL) input.clear(workbench);
            return 0;
        case WM_WTSSESSION_CHANGE:
            if(w==WTS_SESSION_LOCK || w==WTS_CONSOLE_DISCONNECT || w==WTS_REMOTE_DISCONNECT || w==WTS_SESSION_LOGOFF) {
                ++revocations;stopCamera();setMusic(false);sync(false);
                locked=watching;
                metrics.pause();
                if(working) workbench.recover();
            } else if(w==WTS_SESSION_UNLOCK || w==WTS_CONSOLE_CONNECT || w==WTS_REMOTE_CONNECT) {
                locked=false;dirty=true;
                // A reconnected session may still show the lock screen.
                if(w==WTS_SESSION_UNLOCK) resumeSync();
            }
            return 0;
        case WM_TIMER:
            if(w==desktopTimer) visibility();
            if(w==cameraTimer && camera.active() && inMenu) pollCamera();
            if(w==panelTimer && panel.active()) {
                if(++panelTicks>=8) lookAround();
                panel.publish(view().state());
            }
            return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST: return pass?HTTRANSPARENT:HTCLIENT;
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN:{
            pace.wake(std::chrono::steady_clock::now());
            if(camera.active()) {gestures={};workbench.clearVision(false);}
            if(input.enabled()) input.interrupt(workbench);
            RECT r{};GetWindowRect(hwnd,&r);GetCursorPos(&down);
            origin={r.left,r.top};pressed=true;dragging=false;SetCapture(hwnd);return 0;
        }
        case WM_MOUSEMOVE:
            if(pressed){
                POINT p{};GetCursorPos(&p);
                int dx=p.x-down.x,dy=p.y-down.y;
                if(std::abs(dx)+std::abs(dy)>5 && !dragging){dragging=true;motion.retreat();workbench.retreat();}
                if(dragging) drag(p);
            }
            return 0;
        case WM_CAPTURECHANGED:
            camera.discard();
            if(input.enabled()) input.interrupt(workbench);
            // Something else took the pointer in the middle of a drag.
            if(pressed && dragging) {pressed=false;keepSpot();}
            pressed=false;return 0;
        case WM_LBUTTONUP:
            if(pressed) camera.discard();
            if(pressed && !dragging) {
                if(working) {
                    if(workbench.approaching()) workbench.retreat();
                    else workbench.beckon(pointer());
                } else if(preview){paused=!paused;dirty=true;}
                else if(motion.approaching()) motion.retreat();
                else motion.beckon(pointer());
            }
            if(pressed && dragging) {pressed=false;keepSpot();}
            pressed=false;ReleaseCapture();return 0;
        case WM_RBUTTONUP: menu();return 0;
        case VisitWindow::poke:
            pace.wake(std::chrono::steady_clock::now());
            if(!working || inMenu) return 0;
            if(workbench.approaching()) workbench.retreat();
            else workbench.beckon(pointer());
            return 0;
        case panelMessage:
            if(panel.active()) readPanel();
            return 0;
        case trayMessage:
            if(l==WM_RBUTTONUP) menu();
            if(l==WM_LBUTTONUP) {
                if(camera.active()) stopCamera();
                else {setPass(false);home(settings.percent);}
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            BeginPaint(hwnd,&paint); EndPaint(hwnd,&paint);
            dirty=true; return 0;
        }
        case WM_DISPLAYCHANGE:
            rebuild=true;
            if(!pressed) settle();
            return 0;
        case WM_DPICHANGED:
            // Dragging follows the pointer instead.
            if(!pressed && !benchmark.active()) settle();
            return 0;
        case WM_SETTINGCHANGE:
            if(w==SPI_SETWORKAREA && !pressed && !benchmark.active()) settle();
            return 0;
        case WM_POWERBROADCAST:
            if(w==PBT_APMSUSPEND) {
                ++revocations;stopCamera();setMusic(false);
                if(input.enabled()) sync(false);
                else if(working) DeskAudio::stop();
                metrics.pause();suspended=true;motion.resume();workbench.recover();
            }
            if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND){
                suspended=false;motion.resume();rebuild=true;
                visibility();
                resumeSync();
            }
            if(w==PBT_APMPOWERSTATUSCHANGE && settings.saver && settings.pref==Preference::Auto) rebuild=true;
            return TRUE;
        case WM_ENDSESSION:
            if(w) {++revocations;stopCamera();music.stop();}
            return 0;
        case WM_DESTROY:
            closePanel();
            ++revocations;stopCamera();music.stop();
            input.stop(hwnd);
            if(watching) RawRegistration::unwatch(hwnd);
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
        try { ok=benchmark.open(argc,argv,settings.pref,settings.percent); }
        catch(HRESULT) { ok=false; }
        LocalFree(argv);
        if(!ok) return 1;
        if(benchmark.active()) {preview=working=true; spin=false;}
        WNDCLASSW wc{};wc.lpfnWndProc=dispatch;wc.hInstance=instance;
        wc.hCursor=LoadCursorW(nullptr,IDC_HAND);wc.lpszClassName=L"PawCloser";
        if(!RegisterClassW(&wc)) return 1;
        if(!CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP,
               wc.lpszClassName,L"PawCloser",WS_POPUP,0,0,400,340,nullptr,nullptr,instance,this)) return 1;
        if(!benchmark.active()) {
            // Keep lock/unlock notifications even without input or camera consent.
            watching=RawRegistration::watch(hwnd);
            bool readable=store.load(SettingsFile::localDirectory(),settings);
            speak(settings.language);
            if(!readable) {
                settingsReadOnly=true;
                // The file may say not to follow the keyboard and mouse.
                settings.follow=false;
                say(hwnd,Text::LoadFailed,MB_ICONWARNING);
            }
            if(settings.stream!=Stream::Off) setCapturable(hwnd,true);
            motion.setTyping(settings.typing);
            updateTip();
        }
        if(benchmark.active()) home(settings.percent);
        else settle();
        if(settings.fullscreen.mode!=FullscreenRules::Off) fullscreenTimer();
        if(!benchmark.active()) show(true,true);
        if(!hidden) ShowWindow(hwnd,SW_SHOWNOACTIVATE);
        using Clock=std::chrono::steady_clock;
        FrameWait frameWait;
        auto last=Clock::now();
        pace.reset(last);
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
                if(suspended || locked || hidden || (preview && !working && (paused || (!spin && !animator.active())) && !dirty && !rebuild)){
                    metrics.pause();
                    visit.hide();
                    MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    last=Clock::now();pace.reset(last); continue;
                }
                auto now=Clock::now();
                if(now<pace.next) {
                    frameWait.until(pace.next);
                    continue;
                }
                double dt=std::chrono::duration<double>(now-last).count();
                Pose pose{};
                npr::Posture posture{};
                npr::Scene scene;
                if(preview) {
                    if(benchmark.active()) scene=benchmark.advance(dt);
                    else if(working) {
                        if(GetTickCount64()>=nextLayoutCheck) furnish();
                        if(!pressed && !inMenu && !workbench.musical()) input.poll(hwnd,workbench);
                        if(workbench.musical()) workbench.hear(music.poll());
                        if(camera.active()) pollCamera();
                        if(workbench.approaching() || workbench.away()) survey();
                        if(workbench.followsPointer()) workbench.aim(pointer());
                        workbench.dragging(pressed);
                        scene=workbench.advance(dt);
                        followShift(dt);
                        auto sound=workbench.takeSound();
                        if(input.enabled()) settings.audio.play(sound,false,hidden || suspended);
                    } else posture=animator.advance(paused?0.:dt);
                    if(spin && !paused) angle=std::fmod(angle+float(std::min(.1,dt))*npr::pi/4,2*npr::pi);
                } else {
                    motion.aim(pointer());
                    pose=motion.advance(dt);
                }
                last=now;
                const bool green=settings.stream==Stream::Green;
                if(graphics) graphics->green=green;
                std::optional<AdapterId> lost;
                if(!rebuild) {
                    try { present(pose,posture,working?&scene:nullptr); }
                    catch(HRESULT) {
                        if(benchmark.active()) throw;
                        lost=graphics->selected.id; rebuild=true;
                    }
                }
                if(rebuild){
                    graphics.reset();
                    try {
                        // The empty desk first. The cat's picture follows in a frame.
                        npr::Shot shot;
                        if(handed==handover && layered()) {shot.layer=npr::Shot::Desk;shot.empty=true;}
                        vacant=false;
                        graphics=connect(hwnd,settings.pref,settings.saver,lost,pose,preview,working?front(scene):angle,posture,
                                         working?&scene:nullptr,benchmark.active()?&benchmark.attempts:nullptr,settings.cats.current,green,shot);
                        if(benchmark.active()) benchmark.connected(graphics->description,graphics->selected);
                    }
                    catch(HRESULT) {
                        if(!preview || benchmark.active()) throw;
                        setMusic(false);
                        if(input.enabled()) sync(false);
                        stopCamera();
                        preview=working=false;
                        endVisit();
                        graphics=connect(hwnd,settings.pref,settings.saver,std::nullopt,motion.advance(0),false,0,{},nullptr,nullptr,0,green);
                        say(nullptr,Text::ModelFailed,MB_OK);
                    }
                    rebuild=false;
                    if(!graphics->threeD()) endVisit();
                    if(lost) {
                        // Keep interactive recovery consistent with the probe.
                        last=now=Clock::now();
                        pace.reset(now);
                    }
                }
                trimSides();
                dirty=false;
                double stamp=std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();
                // An open camera needs the full rate to poll fresh samples.
                bool calm=benchmark.active()?benchmark.calm():
                          working && !camera.active() && workbench.calm();
                bool active=pace.advance(now,calm);
                if(benchmark.active()) {
                    auto action=benchmark.present(stamp,active);
                    if(action==Benchmark::Next::Retry) {
                        // Exercise the lost-LUID path without resetting a physical device.
                        benchmark.line(L"simulated_loss\t"+graphics->description);
                        auto id=graphics->selected.id;
                        auto begin=Clock::now();
                        graphics.reset();
                        graphics=connect(hwnd,settings.pref,settings.saver,id,pose,true,angle,posture,&scene,&benchmark.attempts);
                        auto ready=Clock::now();
                        benchmark.reconnected(graphics->description,graphics->selected,
                            std::chrono::duration<double,std::milli>(ready.time_since_epoch()).count(),
                            std::chrono::duration<double,std::milli>(ready-begin).count());
                        // Freeze the scene across the rebuild. Do not catch up missed frames.
                        last=ready;
                        pace.reset(ready+desktopFrame);
                        continue;
                    }
                    if(action==Benchmark::Next::Done) {
                        benchmark.line(L"status\tcomplete");
                        DestroyWindow(hwnd);
                        return 0;
                    }
                } else {
                    if(visionStats.confirmation) {
                        visionStats.hasPresent=true;
                        visionStats.maxPresent=std::max(visionStats.maxPresent,stamp-visionStats.confirmation);
                        visionStats.confirmation=0;
                    }
                    metrics.record(stamp);
                    if(!active) {
                        if(metrics.recording) ++calmFrames;
                        metrics.pause();
                    }
                }
            }
        } catch(HRESULT code) {
            if(benchmark.active()) {
                wchar_t reason[64]{};
                swprintf_s(reason,L"status\tfailed\t0x%08X",unsigned(code));
                try { benchmark.line(benchmark.attempts+reason); } catch(HRESULT) {}
                DestroyWindow(hwnd);
                return 1;
            }
            stopCamera();
            MessageBoxW(nullptr,format(Text::DeviceFailed,unsigned(code)).c_str(),L"PawCloser",MB_ICONERROR);
            DestroyWindow(hwnd);return 1;
        }
    }
};
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    // Each display keeps its own scaling. Windows before 1703 share one.
    if(!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) SetProcessDPIAware();
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(hr)) return 1;
    int result=App{}.run(instance);
    CoUninitialize(); return result;
}
