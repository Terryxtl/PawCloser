#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include "metrics.hpp"
#include "graphics.hpp"
#include "benchmark_win.hpp"
#include "desktop_win.hpp"
#include "camera_win.hpp"
#include "frame_wait_win.hpp"
#include "settings_win.hpp"
#include "autonomy_menu_win.hpp"
#include "camera_menu_win.hpp"
#include "cats_menu_win.hpp"
#include "command_win.hpp"
#include "music_win.hpp"
#include "panel_win.hpp"
#include "screens_win.hpp"
#include "startup_win.hpp"
#include "tray_win.hpp"
#include "vision_stats_win.hpp"
#include "visit_win.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <chrono>
#include <cwchar>

namespace {
using namespace paw;
constexpr UINT trayMessage=WM_APP+1,panelMessage=WM_APP+2;
// The turntable is shelved. Set this to offer it in the menu again.
constexpr bool archivedViews=false;
int say(HWND owner,Text id,UINT style) {return MessageBoxW(owner,tr(id),L"PawCloser",style);}
class App {
    using Clock=std::chrono::steady_clock;
    HWND hwnd=nullptr;
    Metrics metrics;
    Benchmark benchmark;
    std::unique_ptr<Graphics> graphics;
    DesktopSettings settings;
    SettingsFile store;
    bool settingsReadOnly=false;
    bool pass=false,dragging=false,pressed=false;
    bool rebuild=true,resized=false,suspended=false,locked=false,watching=false;
    bool spin=false,dirty=true;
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
    POINT lastPointer{};
    static constexpr int handover=5; // frames
    VisionOptions vision;
    CameraList cameras;
    bool camerasChanged=false;
    void refreshCameras() {
        if(camera.active()) return;
        camerasChanged=false;
        cameras.refresh(listCameras(),vision.device,tr(Text::CameraLabel));
    }
    HandGestures gestures;
    unsigned revocations=0;
    VisionStats visionStats;
    FramePace pace;
    npr::Footprint footprint;
    float reach=0; // the last column in use
    Area kept{}; // columns of the window in use, and its size
    unsigned calmFrames=0;
    bool hidden=false,inMenu=false;
    static constexpr UINT_PTR desktopTimer=1,cameraTimer=2,panelTimer=3,trayTimer=4;
    bool working=false;
    bool paused=false;
    POINT origin{},down{};
    int dpi=96;
    Area seat{};  // the window's place, before it leans in from the edge
    int edge=0;   // right end of that display
    Lean lean;
    bool leaning=false;
    std::vector<Screen> screens; // as last listed for the menu
    HKL typing=GetKeyboardLayout(0);
    ULONGLONG nextLayoutCheck=0;
    UINT taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    TrayIcon trayIcon;
    TrayClicks trayClicks;
    bool updateTip() {
        std::wstring tip=L"PawCloser · ";
        // The camera comes first, in case a long line is cut off.
        if(camera.active()) tip+=std::wstring(tr(Text::TipCamera))+L" · ";
        if(music.active()) tip+=std::wstring(tr(Text::TipMusic))+L" · ";
        tip+=workbench.musical()?settings.cats.name(workbench.expected()):input.showingKeys()?tr(Text::TipKeys):
             input.enabled()?tr(Text::TipSync):settings.cats.name(working?workbench.expected():settings.cats.current);
        return trayIcon.update(camera.active(),tip);
    }
    void stopCamera(bool error=false) {
        if(camera.active()) {
            camera.stop();
            camerasChanged=true;
            KillTimer(hwnd,cameraTimer);
            RawRegistration::unwatch(hwnd);
            gestures={};
            workbench.clearVision();
            DeskAudio::stop();
            updateTip();
        }
        if(error) trayIcon.warn(std::wstring(L"PawCloser · ")+tr(Text::CameraOffTitle),tr(Text::CameraOffBody));
    }
    void startCamera() {
        if(camera.active() || hidden || suspended || locked || !working) return;
        const int selected=vision.device;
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
        refreshCameras();
        if(selected!=vision.device || !camera.start(cameras.index(selected),false,vision.enabled[int(Gesture::Heart)])) {
            RawRegistration::unwatch(hwnd);
            stopCamera(true);
        } else if(!updateTip() || !SetTimer(hwnd,cameraTimer,250,nullptr)) stopCamera(true);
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
            visionStats.recognize(action,frame.ms,trace.candidateMs);
        }
        if(!workbench.gesture(cue)) return;
        if(metrics.recording) visionStats.accept(action,confirmation);
        if(cue.action==Gesture::Pet && vision.purr) DeskAudio::purr(settings.cats.volume);
    }
    // Only the actual console takes the place of live keyboard and mouse input.
    void switchDeck(bool on) {
        if(on==workbench.musical()) return;
        DeskAudio::stop();
        if(on) {
            input.clear(workbench);
            input.pause();
        }
        workbench.setMusic(on);
        if(!on && input.enabled()) sync(true);
        updateTip();
    }
    // Pausing capture never changes the user's saved choice.
    void pauseMusic() {
        music.stop();
        workbench.setMusic(false);
    }
    void resumeMusic() {
        if(!settings.autoMusic || !working || !watching || locked || suspended ||
           hidden || benchmark.active() || music.active()) return;
        if(!music.start()) say(hwnd,Text::MusicFailed,MB_ICONWARNING);
        updateTip();
    }
    void toggleMusic() {
        settings.autoMusic=!settings.autoMusic;
        if(settings.autoMusic) resumeMusic();
        else {
            music.stop();
            switchDeck(false);
            updateTip();
        }
        saveSettings();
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
    void resumeDesk() {
        resumeMusic();
        if(settings.follow && working && !benchmark.active() && !input.enabled() && !locked && !suspended && !workbench.musical()) sync(true);
    }
    // Switch between the desk and the turntable.
    void show(bool desk) {
        stopCamera();
        pauseMusic();
        if(input.enabled()) sync(false);
        else if(working) DeskAudio::stop();
        working=desk;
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
        updateTip();
        resumeDesk();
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
            pauseMusic();
            metrics.pause();
            input.pause();
            updateTip();
            input.clear(workbench);
            DeskAudio::stop();
            if(pressed) ReleaseCapture();
            visit.hide();
            ShowWindow(hwnd,SW_HIDE);
        } else {
            resumeMusic();
            if(input.enabled()) sync(true);
            updateTip();
            ShowWindow(hwnd,SW_SHOWNOACTIVATE);
            dirty=true;
        }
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
        seat=spot;edge=screen->full.right;
        spot.left-=lean.pixels();spot.right-=lean.pixels();
        if(area(now)==spot) return;
        SetWindowPos(hwnd,HWND_TOPMOST,spot.left,spot.top,spot.width(),spot.height(),SWP_NOACTIVATE);
        resized|=area(now).width()!=spot.width();
    }
    // Remember where the cat was left.
    void keepSpot() {
        RECT now{};
        auto list=listScreens();
        if(!GetWindowRect(hwnd,&now)) return;
        if(auto screen=Perch::under(list,(now.left+now.right)/2,(now.top+now.bottom)/2)) {
            auto spot=area(now);
            // A lying cat that is still held at the edge has moved the desk in.
            if(Lean::need(spot,reach,screen->full.right)>=-2) {
                spot.left+=lean.pixels();spot.right+=lean.pixels();
            }
            settings.perch.keep(*screen,spot);
            lean.rest(settings.perch.settle(*screen,settings.percent).left-now.left);
            saveSettings();
            settle();
        }
    }
    void home(int scale) {
        if(benchmark.active()) {
            // Comparable runs need the same number of pixels on every machine.
            RECT work{};
            if(SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0) &&
               placeDesktop(hwnd,{work.right-20,work.bottom-12},scale)) rebuild=true;
            return;
        }
        settings.perch.home.clear();
        auto list=listScreens();
        if(auto screen=settings.perch.choose(list)) settings.perch.forget(screen->id);
        settings.percent=scale;
        settle();
        saveSettings();
    }
    // A benchmark measures a single window, so the whole trip has to fit in one
    // picture there.
    bool layered() const {
        return working && !visitFailed && !benchmark.active();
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
        if(!layered() || !graphics) {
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
        if(perched && (p.x!=lastPointer.x || p.y!=lastPointer.y) && sill.beside(place,p.x,p.y)) workbench.play();
        lastPointer=p;
        if(perched) visit.keepAbove(bar.on(ground));
        return still;
    }
    // The desk turns to the front while the cat is away from it.
    float front(const npr::Scene& scene) const {
        if(!layered() || !(workbench.away() || handed)) return angle;
        return float(std::remainder(angle,2*npr::pi))*(1-scene.depart);
    }
    void present(const npr::Posture& posture,const npr::Scene* scene) {
        auto shot=scene?paintVisit(*scene):npr::Shot{};
        // An empty desk stays the same until something on it moves.
        bool idle=vacant && shot.empty && scene && scene->depart==1 && !workbench.musical() && !dirty;
        if(!idle) graphics->present(scene?front(*scene):angle,posture,scene,settings.cats.current,shot);
        vacant=shot.empty && scene && scene->depart==1;
    }
    // Keep a cat at the edge of the display in sight when it stretches out.
    void leanIn(double dt) {
        leaning=false;
        if(!working || benchmark.active() || pressed || !seat.width()) return;
        const int before=lean.pixels();
        leaning=lean.follow(Lean::need(seat,reach,edge),dt);
        if(lean.pixels()!=before)
            SetWindowPos(hwnd,nullptr,seat.left-lean.pixels(),seat.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    // Leave the empty sides of the picture to the windows below. A stream
    // needs a picture of constant size and a benchmark the whole of it.
    void trimSides() {
        RECT r{};
        if(!graphics || !GetClientRect(hwnd,&r)) return;
        auto columns=npr::Extent::whole();
        if(working && !benchmark.active()) {
            auto used=footprint.follow(graphics->extent());
            reach=used.right;
            if(settings.stream==Stream::Off) columns=used;
        } else footprint={};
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
        if(cmd>=C::scale) {
            settings.percent=CatScale::at(int(cmd-C::scale));
            settle();
        } else if(cmd>=C::display) {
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
        v.music=settings.autoMusic;v.dj=workbench.musical();v.musicMissing=music.unavailable();
        v.measuring=metrics.recording;
        v.measured=v.measuring || !metrics.intervals.empty() || camera.active() || visionStats.hasRecognition;
        v.camera=camera.active();v.pass=pass;v.startup=panelStartup;
        v.cameras=cameras;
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
        refreshCameras();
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
            for(size_t i=0;i<screens.size() && i<IntegrationCommand::scale-IntegrationCommand::display;i++) if(screens[i].number==request.a) {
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
    std::wstring statsReport() {
        auto stats=metrics.finish();
        std::wstring message=graphics?graphics->description:L"";
        addLine(message,format(Text::StatsSummary,unsigned(metrics.intervals.size()),settings.percent));
        wchar_t spread[128]{};
        swprintf_s(spread,L"P50 %.2f ms   P95 %.2f ms   P99 %.2f ms",stats.p50,stats.p95,stats.p99);
        addLine(message,spread);
        addLine(message,format(Text::StatsSlow,stats.slowPercent));
        if(calmFrames) addLine(message,format(Text::StatsIdle,calmFrames));
        if(camera.active() || visionStats.hasRecognition) visionStats.report(message);
        return message;
    }
    void report() {
        const auto message=statsReport();
        inMenu=true;
        MessageBoxW(hwnd,message.c_str(),(std::wstring(L"PawCloser · ")+tr(Text::StatsTitle)).c_str(),MB_OK);
        inMenu=false;camera.discard();
    }
    static void item(HMENU root,UINT id,const wchar_t* label,bool checked=false) {
        AppendMenuW(root,MF_STRING|(checked?MF_CHECKED:0),id,label);
    }
    static void separator(HMENU root) {AppendMenuW(root,MF_SEPARATOR,0,nullptr);}
    // The turntable's poses.
    void poseItems(HMENU root) {
        auto chosen=[&](npr::Action a){return !animator.cycling() && animator.target()==a;};
        item(root,Cycle,tr(Text::DemoCycle),animator.cycling());
        item(root,Sit,tr(Text::Sit),chosen(npr::Action::Sit));
        item(root,Lie,tr(Text::Lie),chosen(npr::Action::Lie));
        item(root,Crawl,tr(Text::Crawl),chosen(npr::Action::Crawl));
        item(root,Stand,tr(Text::Stand),chosen(npr::Action::Stand));
    }
    // brief leaves to the settings window what it holds.
    void deskItems(HMENU root,bool brief) {
        item(root,Call,tr(Text::Call)); item(root,Return,tr(Text::Return));
        if(!brief) catsMenu(root,settings.cats,workbench.resident(),workbench.changing(),hidden || suspended);
        item(root,MusicDesk,tr(music.unavailable()?Text::MusicMissing:Text::MusicDesk),settings.autoMusic);
        if(!brief) autonomyMenu(root,settings.autonomy);
        refreshCameras();
        cameraMenu(root,!brief,vision,cameras,camera.active(),hidden || suspended,settings.cats.volume!=0);
        if(input.enabled() || !workbench.musical())
            item(root,SyncInput,tr(input.enabled()?Text::SyncStop:Text::SyncStart),input.enabled());
        // Turning names off stays one click away.
        if(input.enabled() && !hidden && !workbench.musical() && (!brief || input.showingKeys()))
            item(root,ShowKeys,tr(Text::ShowKeys),input.showingKeys());
        if(!brief) settings.audio.menu(root,hidden || suspended);
        if(!brief && !input.enabled() && !workbench.musical()) item(root,Tap,tr(Text::DemoTyping),settings.typing);
    }
    void viewItems(HMENU root) {
        if(!working) item(root,PauseMotion,tr(paused?Text::DemoResume:Text::DemoPause));
        separator(root);
        item(root,Spin,tr(Text::Spin),spin);
        item(root,Front,tr(Text::ViewFront));item(root,Quarter,tr(Text::ViewQuarter));
        item(root,Profile,tr(Text::ViewSide));item(root,Back,tr(Text::ViewBack));
        settings.fullscreen.menu(root);
        streamMenu(root,settings.stream);
        if(working) keyboardMenu(root,settings.keyboard);
        screens=listScreens();
        displayMenu(root,screens,settings.perch.choose(screens));
        languageMenu(root,settings.language);
        item(root,IntegrationCommand::startup,tr(Text::StartWithWindows),Startup{}.enabled());
    }
    void deviceItems(HMENU root) {
        separator(root);
        scaleMenu(root,settings.percent);
        separator(root);
        if(graphics) AppendMenuW(root,MF_DISABLED|MF_GRAYED,0,graphics->description.c_str());
        item(root,AutoGPU,tr(Text::GpuAuto),settings.pref==Preference::Auto);
        item(root,FastGPU,tr(Text::GpuFast),settings.pref==Preference::Discrete);
        item(root,LowGPU,tr(Text::GpuLow),settings.pref==Preference::Integrated);
        item(root,SystemGPU,tr(Text::GpuSystem),settings.pref==Preference::System);
        item(root,SavePower,tr(Text::GpuSaver),settings.saver);
        separator(root);
        item(root,Measure,tr(metrics.recording?Text::StatsRestart:Text::StatsStart),metrics.recording);
        item(root,Report,tr(Text::StatsShow));
    }
    void fillMenu(HMENU root) {
        // The settings window holds everything else. Without one that works,
        // the menu has to.
        const bool installed=PanelProcess::installed(),brief=installed && !panelFailed;
        if(installed) {item(root,OpenPanel,tr(Text::SettingsItem)); separator(root);}
        if(archivedViews) item(root,Preview,tr(Text::Turntable),!working);
        if(archivedViews) item(root,Workbench3D,tr(Text::Workbench),working);
        if(!working) poseItems(root);
        else deskItems(root,brief);
        if(!brief) viewItems(root);
        separator(root);
        item(root,Pass,tr(Text::ClickThrough),pass); item(root,Reset,tr(Text::ResetPlace));
        if(!brief) deviceItems(root);
        separator(root); item(root,Quit,tr(Text::Quit));
    }
    void menu() {
        if(inMenu) return;
        metrics.pause();
        HMENU root=CreatePopupMenu();
        if(!root) return;
        fillMenu(root);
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
                try {present({},&scene);}
                catch(HRESULT) {rebuild=true;}
            }
        }
    }
    // Returns false when the command is not about a cat.
    bool chooseCat(UINT cmd) {
        const auto choice=selectCat(cmd,settings.cats);
        if(!choice.handled) return false;
        if(choice.now>=0) changeCat(choice.now);
        if(choice.hear>=0 && !hidden && !suspended)
            DeskAudio::call(npr::breeds[choice.hear].voice,false,settings.cats.volume);
        if(choice.rename>=0) {
            auto name=settings.cats.name(choice.rename);
            inMenu=true;
            bool changed=RenamePrompt::ask(hwnd,std::wstring(tr(Text::RenameTitle))+L" · "+Roster::breedName(choice.rename),name);
            inMenu=false;
            if(!IsWindow(hwnd)) return true;
            if(changed) settings.cats.rename(choice.rename,name);
            visibility();
        }
        if(cmd>=CatCommand::interval && cmd<CatCommand::animated) shift.restart();
        saveSettings();
        updateTip();
        return true;
    }
    // Camera options.
    void chooseVision(UINT cmd) {
        if(cmd>=Device && cmd-Device<cameras.items.size() && !camera.active()) vision.device=cameras.items[cmd-Device].id;
        if(cmd>=Sensitivity && cmd<Sensitivity+3) vision.sensitivity=int(cmd-Sensitivity);
        if(cmd>EnableGesture && cmd<EnableGesture+gestureCount) {
            auto& on=vision.enabled[cmd-EnableGesture];
            on=!on;
        }
    }
    void toggleSync() {
        settings.follow=!input.enabled();
        if(!settings.follow) sync(false);
        else if(working) sync(true);
        else show(true);
        settings.follow=input.enabled();
    }
    void toggleKeys() {
        if(input.showingKeys()) input.showKeys(false,workbench);
        else {
            inMenu=true;
            int answer=say(hwnd,Text::ShowKeysConsent,MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING);
            inMenu=false;
            if(answer==IDYES) input.showKeys(true,workbench);
        }
        updateTip();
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
        if(working && chooseCat(cmd)) return;
        if(working && cmd>=DeskAudio::Toggle && cmd<DeskAudio::End) {
            DeskAudio::stop();
            settings.audio.play(settings.audio.select(cmd),true,hidden || suspended);
            saveSettings();
            return;
        }
        chooseVision(cmd);
        switch(cmd){
        case StartCamera: startCamera();return;
        case StopCamera: stopCamera();return;
        case Mirror: vision.mirror=!vision.mirror;return;
        case Purr: vision.purr=!vision.purr;if(!vision.purr) DeskAudio::stop();return;
        case MusicDesk: toggleMusic(); return;
        case SyncInput: toggleSync(); break;
        case ShowKeys: toggleKeys(); break;
        case Preview: case Workbench3D:
            if(working!=(cmd==Workbench3D)) show(cmd==Workbench3D);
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
        case Call: workbench.beckon(pointer()); break;
        case Return: workbench.retreat(); break;
        case Tap:
            settings.typing=!settings.typing;
            workbench.show(settings.typing?npr::Demo::Keys:npr::Demo::Rest);
            break;
        case Pass: setPass(!pass); break;
        case Reset: setPass(false); home(100); break;
        case Measure: metrics.start();calmFrames=0;visionStats={};break;
        case Report: report(); break;
        case Quit: DestroyWindow(hwnd); return;
        case SavePower: settings.saver=!settings.saver; rebuild=true; break;
        case AutoGPU: case FastGPU: case LowGPU: case SystemGPU:
            settings.pref=Preference(cmd-AutoGPU); rebuild=true; break;
        }
        if(cmd && cmd<StartCamera) saveSettings();
    }
    // A user cancellation or environment change invalidates the run.
    // Never mix a different size, device or power state into a round.
    std::optional<LRESULT> guardBenchmark(UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_RBUTTONUP || msg==WM_CLOSE || msg==WM_DISPLAYCHANGE ||
           (msg==trayMessage && l==WM_RBUTTONUP) ||
           (msg==WM_POWERBROADCAST && (w==PBT_APMSUSPEND || (w==PBT_APMPOWERSTATUSCHANGE && benchmark.powerChanged())))) {
            PostQuitMessage(2);
            return TRUE;
        }
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==trayMessage) return 0;
        return std::nullopt;
    }
    LRESULT onSession(WPARAM w) {
        if(w==WTS_SESSION_LOCK || w==WTS_CONSOLE_DISCONNECT || w==WTS_REMOTE_DISCONNECT || w==WTS_SESSION_LOGOFF) {
            ++revocations;stopCamera();pauseMusic();sync(false);
            locked=watching;
            metrics.pause();
            if(working) workbench.recover();
        } else if(w==WTS_SESSION_UNLOCK || w==WTS_CONSOLE_CONNECT || w==WTS_REMOTE_CONNECT) {
            locked=false;dirty=true;
            // A reconnected session may still show the lock screen.
            if(w==WTS_SESSION_UNLOCK) resumeDesk();
        }
        return 0;
    }
    LRESULT onPower(WPARAM w) {
        if(w==PBT_APMSUSPEND) {
            ++revocations;stopCamera();pauseMusic();
            if(input.enabled()) sync(false);
            else if(working) DeskAudio::stop();
            metrics.pause();suspended=true;workbench.recover();
        }
        if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND){
            suspended=false;rebuild=true;
            visibility();
            resumeDesk();
        }
        if(w==PBT_APMPOWERSTATUSCHANGE && settings.saver && settings.pref==Preference::Auto) rebuild=true;
        return TRUE;
    }
    LRESULT onTimer(WPARAM w) {
        if(w==trayTimer) {
            KillTimer(hwnd,trayTimer);
            if(trayClicks.expire()==TrayClicks::ResetPosition) {setPass(false);home(settings.percent);}
        }
        if(w==desktopTimer) visibility();
        if(w==cameraTimer && camera.active() && inMenu) pollCamera();
        if(w==panelTimer && panel.active()) {
            if(camerasChanged && !inMenu) refreshCameras();
            if(++panelTicks>=8) lookAround();
            panel.publish(view().state());
        }
        return 0;
    }
    LRESULT onPointer(UINT msg) {
        switch(msg) {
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
                if(std::abs(dx)+std::abs(dy)>5 && !dragging){dragging=true;workbench.retreat();}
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
                } else {paused=!paused;dirty=true;}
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
        }
        return 0;
    }
    LRESULT onTray(LPARAM l) {
        const auto action=trayClicks.receive(l,camera.active());
        if(action==TrayClicks::None) return 0;
        KillTimer(hwnd,trayTimer);
        if(action==TrayClicks::Wait) {
            if(!SetTimer(hwnd,trayTimer,GetDoubleClickTime(),nullptr)) onTimer(trayTimer);
        } else if(action==TrayClicks::StopCapture) stopCamera();
        else if(action==TrayClicks::ShowMenu) menu();
        else if(action==TrayClicks::ShowPanel && !inMenu) {
            if(panel.active() || PanelProcess::installed()) choose(OpenPanel);
            else menu();
        }
        return 0;
    }
    LRESULT onDestroy() {
        closePanel();
        ++revocations;stopCamera();music.stop();
        input.stop(hwnd);
        if(watching) RawRegistration::unwatch(hwnd);
        DeskAudio::stop();
        trayIcon.remove(); PostQuitMessage(0);return 0;
    }
    void addTray() {trayIcon.add(hwnd,trayMessage);}
    LRESULT event(UINT msg,WPARAM w,LPARAM l) {
        if(msg==taskbar){addTray();if(!updateTip()) stopCamera();return 0;}
        if(benchmark.active()) if(auto result=guardBenchmark(msg,w,l)) return *result;
        switch(msg) {
        case WM_CREATE: addTray();return 0;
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
        case WM_WTSSESSION_CHANGE: return onSession(w);
        case WM_TIMER: return onTimer(w);
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST: return pass?HTTRANSPARENT:HTCLIENT;
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN: case WM_MOUSEMOVE: case WM_CAPTURECHANGED:
        case WM_LBUTTONUP: case WM_RBUTTONUP: case VisitWindow::poke:
            return onPointer(msg);
        case panelMessage:
            if(panel.active()) readPanel();
            return 0;
        case trayMessage: return onTray(l);
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            BeginPaint(hwnd,&paint); EndPaint(hwnd,&paint);
            dirty=true; return 0;
        }
        case WM_DEVICECHANGE:
            camerasChanged=true;
            return TRUE;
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
        case WM_POWERBROADCAST: return onPower(w);
        case WM_ENDSESSION:
            if(w) {++revocations;stopCamera();music.stop();}
            return 0;
        case WM_DESTROY: return onDestroy();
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
    // Read the command line, open the window and put the cat on the desk.
    bool startup(HINSTANCE instance) {
        int argc=0;
        auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        if(!argv) return false;
        bool ok=false;
        try { ok=benchmark.open(argc,argv,settings.pref,settings.percent); }
        catch(HRESULT) { ok=false; }
        LocalFree(argv);
        if(!ok) return false;
        if(benchmark.active()) working=true;
        WNDCLASSW wc{};wc.lpfnWndProc=dispatch;wc.hInstance=instance;
        wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(IDI_PAW_APP));
        wc.hCursor=LoadCursorW(nullptr,IDC_HAND);wc.lpszClassName=L"PawCloser";
        if(!RegisterClassW(&wc)) return false;
        if(!CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP,
               wc.lpszClassName,L"PawCloser",WS_POPUP,0,0,400,340,nullptr,nullptr,instance,this)) return false;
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
            updateTip();
        }
        if(benchmark.active()) home(settings.percent);
        else settle();
        if(settings.fullscreen.mode!=FullscreenRules::Off) fullscreenTimer();
        if(!benchmark.active()) show(true);
        if(!hidden) ShowWindow(hwnd,SW_SHOWNOACTIVATE);
        return true;
    }
    // Returns the exit code once the loop has been told to quit.
    std::optional<int> pumpMessages() {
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
        return std::nullopt;
    }
    // Nothing on screen can change until a message arrives.
    bool resting() {
        return suspended || locked || hidden || (!working && (paused || (!spin && !animator.active())) && !dirty && !rebuild && !resized);
    }
    // Move the cat on by dt, as a desk scene or a turntable posture.
    void simulate(double dt,npr::Posture& posture,npr::Scene& scene) {
        if(benchmark.active()) scene=benchmark.advance(dt);
        else if(working) {
            if(GetTickCount64()>=nextLayoutCheck) furnish();
            if(!pressed && !inMenu && !workbench.musical()) input.poll(hwnd,workbench);
            if(music.active()) {
                auto sample=music.poll();
                switchDeck(sample.dance);
                if(sample.dance) workbench.hear(sample);
            }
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
    }
    // Show the frame, building the graphics anew when asked or when lost.
    void draw(const npr::Posture& posture,npr::Scene& scene,Clock::time_point& last,Clock::time_point& now) {
        const bool green=settings.stream==Stream::Green;
        if(graphics) graphics->green=green;
        std::optional<AdapterId> lost;
        if(resized && !rebuild) {
            RECT r{};
            GetClientRect(hwnd,&r);
            try {graphics->resize(UINT(r.right),UINT(r.bottom));vacant=false;}
            catch(HRESULT) {rebuild=true;}
        }
        resized=false;
        if(!rebuild) {
            try { present(posture,working?&scene:nullptr); }
            catch(HRESULT) {
                if(benchmark.active()) throw;
                lost=graphics->selected.id; rebuild=true;
            }
        }
        if(rebuild){
            graphics.reset();
            // The empty desk first. The cat's picture follows in a frame.
            npr::Shot shot;
            if(handed==handover && layered()) {shot.layer=npr::Shot::Desk;shot.empty=true;}
            vacant=false;
            graphics=connect(hwnd,settings.pref,settings.saver,lost,working?front(scene):angle,posture,
                             working?&scene:nullptr,benchmark.active()?&benchmark.attempts:nullptr,settings.cats.current,green,shot);
            if(benchmark.active()) benchmark.connected(graphics->description,graphics->selected);
            rebuild=false;
            if(lost) {
                // Keep interactive recovery consistent with the probe.
                last=now=Clock::now();
                pace.reset(now);
            }
        }
    }
    // Returns the exit code once the measurement is complete.
    std::optional<int> benchmarkStep(double stamp,bool active,const npr::Posture& posture,npr::Scene& scene,Clock::time_point& last) {
        auto action=benchmark.present(stamp,active);
        if(action==Benchmark::Next::Retry) {
            // Exercise the lost-LUID path without resetting a physical device.
            benchmark.line(L"simulated_loss\t"+graphics->description);
            auto id=graphics->selected.id;
            auto begin=Clock::now();
            graphics.reset();
            graphics=connect(hwnd,settings.pref,settings.saver,id,angle,posture,&scene,&benchmark.attempts);
            auto ready=Clock::now();
            benchmark.reconnected(graphics->description,graphics->selected,
                std::chrono::duration<double,std::milli>(ready.time_since_epoch()).count(),
                std::chrono::duration<double,std::milli>(ready-begin).count());
            // Freeze the scene across the rebuild. Do not catch up missed frames.
            last=ready;
            pace.reset(ready+desktopFrame);
            return std::nullopt;
        }
        if(action==Benchmark::Next::Done) {
            benchmark.line(L"status\tcomplete");
            DestroyWindow(hwnd);
            return 0;
        }
        return std::nullopt;
    }
    // A frame of normal use, as far as the measurements care.
    void recordFrame(double stamp,bool active) {
        visionStats.presented(stamp);
        metrics.record(stamp);
        if(!active) {
            if(metrics.recording) ++calmFrames;
            metrics.pause();
        }
    }
    int fail(HRESULT code) {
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
public:
    int run(HINSTANCE instance) {
        if(!startup(instance)) return 1;
        FrameWait frameWait;
        auto last=Clock::now();
        pace.reset(last);
        try {
            for(;;) {
                if(auto code=pumpMessages()) return *code;
                if(resting()){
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
                npr::Posture posture{};
                npr::Scene scene;
                simulate(dt,posture,scene);
                last=now;
                draw(posture,scene,last,now);
                trimSides();
                leanIn(dt);
                dirty=false;
                double stamp=std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();
                // An open camera needs the full rate to poll fresh samples.
                bool calm=benchmark.active()?benchmark.calm():
                          working && !camera.active() && workbench.calm() && !leaning;
                bool active=pace.advance(now,calm);
                if(benchmark.active()) {
                    if(auto code=benchmarkStep(stamp,active,posture,scene,last)) return *code;
                } else recordFrame(stamp,active);
            }
        } catch(HRESULT code) {return fail(code);}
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
