#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include "../src/panel_win.hpp"
#include "../src/tray_win.hpp"
#include <cstdio>
#include <cstring>
#include <stdexcept>

using namespace paw;
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static PanelRequest ask(const std::string& line) {
    auto r=PanelRequest::parse(line);
    check(r.has_value(),"request refused");
    return *r;
}

static void requests() {
    auto r=ask("scale 140");
    check(r.key=="scale" && r.a==140 && r.b==-1,"one number");
    r=ask("gesture 11 0");
    check(r.a==11 && r.b==0,"two numbers");
    r=ask("cat.rename 3 \xE5\x87\x91 2");
    check(r.a==3 && r.text==L"\u51D1 2","name");
    r=ask("cat.rename 3 12 34");
    check(r.a==3 && r.text==L"12 34","a name may start with a number");
    check(ask("cat.rename 3 ").text.empty(),"default name");
    r=ask("app.remove C:\\a b\\7.exe");
    check(r.a==-1 && r.text==L"C:\\a b\\7.exe","path");
    for(auto bad:{"scale -1","scale 1.5","scale 99999999999","scale x","scale"}) check(ask(bad).a==-1,"not a number");
    check(!PanelRequest::parse("") && !PanelRequest::parse(" 1") && !PanelRequest::parse("cat.rename 1 \xff\xfe"),"malformed");
}

static void trayClicks() {
    TrayClicks clicks;
    auto send=[&](LPARAM message) {return clicks.receive(message,false);};
    check(send(WM_LBUTTONUP)==TrayClicks::Wait && clicks.expire()==TrayClicks::ResetPosition,"single click");
    for(bool camera:{false,true}) {
        send(WM_LBUTTONDOWN);
        check(clicks.receive(WM_LBUTTONUP,camera)==(camera?TrayClicks::StopCapture:TrayClicks::Wait),"first release");
        check(send(WM_LBUTTONDBLCLK)==TrayClicks::ShowPanel,"double click");
        check(send(WM_LBUTTONUP)==TrayClicks::None && clicks.expire()==TrayClicks::None,"no reset after double click");
    }
    check(send(WM_RBUTTONUP)==TrayClicks::ShowMenu,"tray menu");
}

// Each request asks for a value, so sending it twice must change nothing more.
static void commands() {
    DesktopSettings s;
    VisionOptions vision;
    PanelView v{s,vision};
    v.working=true;v.sync=true;
    auto cmd=[&](const char* line) {return panelCommand(ask(line),v);};
    auto apply=[&](UINT c) {
        if(c>=FullscreenRules::Off && c<FullscreenRules::End) s.fullscreen.select(nullptr,c);
        else if(!selectAutonomy(c,s.autonomy) && !selectCat(c,s.cats).handled) s.audio.select(c);
    };
    // Settle every value the menus' own code can reach, one after another.
    struct Range {const char* key;int count;};
    for(auto range:{Range{"autonomy",2},{"approach",2},{"calm",2},{"frequency",3},{"sound",2},{"tone",3},{"key.volume",5},
                    {"mouse.volume",5},{"shift",5},{"animated",2},{"cat.volume",5},{"fullscreen",2}})
        for(int turn=0;turn<2;turn++) for(int value=0;value<range.count;value++) {
            auto line=std::string(range.key)+" "+std::to_string(value);
            auto before=v.state();
            if(auto c=cmd(line.c_str())) {
                apply(c);
                check(v.state()!=before,"command without effect");
            }
            check(!cmd(line.c_str()),range.key);
        }
    check(!s.fullscreen.apps.size() && !cmd("fullscreen 2"),"no app chosen yet");
    check(s.fullscreen.add(L"C:\\one.exe") && s.fullscreen.add(L"C:\\two.exe"),"apps");
    check(cmd("fullscreen 2")==FullscreenRules::Selected && cmd("app.add")==FullscreenRules::Add,"chosen apps");
    check(cmd("app.remove C:\\two.exe")==FullscreenRules::Remove+1 && !cmd("app.remove C:\\three.exe"),"removal by path");

    for(auto line:{"frequency 3","tone -1","shift 5","gpu 4","language 10","theme 0","theme 3","scale 30","scale 45","scale 210","stream 3","pass 2","sync","cat.now 11",
                   "cat.now","cat.join 1","gesture 0 1","gesture 13 1","gesture 1 2","device 4","nonsense 1","try 3"})
        check(!cmd(line),line);
    for(int i=0;i<CatScale::count;i++) {
        const auto line="scale "+std::to_string(CatScale::at(i));
        check(cmd(line.c_str())==(CatScale::at(i)==s.percent?0:IntegrationCommand::scale+UINT(i)),"scale");
    }
    check(cmd("gpu 2")==LowGPU && cmd("saver 1")==SavePower && cmd("pass 1")==Pass,"window");
    check(cmd("language 3")==IntegrationCommand::language+3 && cmd("stream 2")==IntegrationCommand::stream+2 &&
          cmd("standard 3")==IntegrationCommand::standard+3 && cmd("startup 1")==IntegrationCommand::startup,"integration");
    check(cmd("theme 1")==IntegrationCommand::theme+1 && cmd("theme 2")==IntegrationCommand::theme+2,"theme");
    s.theme=Theme::Dark;
    check(!cmd("theme 2") && cmd("theme 0")==IntegrationCommand::theme,"back to the system theme");
    check(cmd("measure")==Measure && !cmd("report"),"nothing measured yet");
    v.measured=true;
    check(cmd("report")==Report,"results");
    check(!cmd("ready"),"not a setting");
    v.startup=true;
    check(!cmd("startup 1") && cmd("startup 0")==IntegrationCommand::startup,"startup");

    // Exactly what the menu offers, and nothing that skips a question.
    check(cmd("sync 0")==SyncInput && !cmd("sync 1") && !cmd("typing 1"),"while following");
    check(cmd("keys 1")==ShowKeys && !cmd("keys 0"),"key names");
    v.quiet=true;
    check(!cmd("keys 1") && !cmd("camera 1") && !cmd("try 0") && !cmd("cat.hear 0"),"hidden");
    v.quiet=false;v.sync=false;
    check(!cmd("keys 1") && cmd("typing 1")==Tap,"not following");
    v.music=true;
    check(cmd("sync 1")==SyncInput && cmd("music 0")==MusicDesk,"listening before a beat");
    v.dj=true;
    check(!cmd("sync 1") && !cmd("typing 1") && cmd("music 0")==MusicDesk,"music");
    v.music=v.dj=false;
    check(!cmd("camera 1") && !cmd("device 0"),"no camera");
    v.cameras.refresh({{L"USB",L"a"},{L"USB",L"b"},{L"Webcam",L"c"},{L"IR",L"d"},{L"",L"e"}},vision.device,L"Camera");
    check(v.cameras.items[1].name==L"USB (2)" && v.cameras.items[4].name==L"Camera","camera names");
    check(cmd("device 4")==Device+4 && !cmd("device 5"),"camera count");
    check(cmd("camera 1")==StartCamera && !cmd("camera 0") && cmd("device 2")==Device+2,"camera off");
    v.cameras.refresh({{L"Webcam",L"c"},{L"USB",L"a"}},vision.device,L"Camera");
    check(vision.device==0 && cmd("device 2")==Device && !cmd("device 1"),"camera reorder");
    v.cameras.refresh({{L"Webcam",L"c"}},vision.device,L"Camera");
    check(vision.device==2 && !cmd("device 0") && cmd("camera 1")==StartCamera,"one camera left");
    v.cameras.refresh({{L"Webcam",L"c"},{L"USB",L"a"}},vision.device,L"Camera");
    v.camera=true;
    check(!cmd("camera 1") && cmd("camera 0")==StopCamera && !cmd("device 5"),"camera on");
    v.quiet=true;
    check(cmd("camera 0")==StopCamera,"always stops");
    v.quiet=false;
    check(cmd("gesture 1 0")==EnableGesture+1 && !cmd("gesture 1 1") && !cmd("gesture 11 0"),"gestures");

    v.resident=2;
    const auto base=CatCommand::first+4*CatCommand::Items;
    check(cmd("cat.now 4")==base+CatCommand::Now && !cmd("cat.now 2"),"shift");
    v.changing=true;
    check(!cmd("cat.now 4"),"one shift at a time");
    check(cmd("cat.join 4 0")==base+CatCommand::Join && !cmd("cat.join 4 1"),"timed shifts");
    check(!cmd("cat.up 0") && cmd("cat.down 0") && !cmd("cat.down 10"),"order");
    v.working=false;
    for(auto line:{"music 1","camera 1","autonomy 0","cat.now 4","tone 1","keys 1"}) check(!cmd(line),"needs the desk");
    check(cmd("call")==Call && cmd("sync 1")==SyncInput && cmd("quit")==Quit,"without the desk");
}

static std::string wait(PanelProcess& panel) {
    std::vector<std::string> lines;
    for(int i=0;i<1000;i++) {
        bool open=panel.take(lines);
        if(!lines.empty()) return lines[0];
        if(!open) return {};
        Sleep(5);
    }
    throw std::runtime_error("no answer from the panel");
}
static void pipes(const std::wstring& self) {
    auto host=CreateWindowExW(0,L"STATIC",nullptr,0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    check(host!=nullptr,"message window");
    PanelProcess panel;
    std::vector<std::string> lines;
    check(!panel.start(host,WM_APP,self+L".missing") && !panel.active(),"missing program");
    for(int round=0;round<2;round++) {
        check(panel.start(host,WM_APP,self,L" --echo") && !panel.start(host,WM_APP,self),"start");
        panel.publish("a \"quoted\" line\n");
        check(wait(panel)=="a \"quoted\" line","round trip");
        // The same state again is not worth a line.
        panel.publish("a \"quoted\" line\n");
        panel.publish("next\n");
        check(wait(panel)=="next","repeated state");
        panel.close();panel.close();
        check(!panel.active(),"closed");
    }
    // A panel that never reads must not hold up the host or its exit.
    check(panel.start(host,WM_APP,self,L" --stall"),"stalled start");
    auto begin=GetTickCount64();
    for(int i=0;i<50;i++) {
        panel.publish(std::string(200000,char('a'+i%26))+"\n");
        Sleep(1);
    }
    panel.close();
    check(GetTickCount64()-begin<2000,"blocked by the panel");
    check(panel.start(host,WM_APP,self,L" --leave"),"early exit");
    check(wait(panel).empty() && !panel.take(lines),"exit not noticed");
    panel.close();
    DestroyWindow(host);
}
// Everything the host sends, read by the real program in each language.
static void conversation(const std::wstring& program) {
    if(GetFileAttributesW(program.c_str())==INVALID_FILE_ATTRIBUTES) {
        std::puts("PawCloserPanel.exe is not built, skipped");
        return;
    }
    // GPUI uses icon 1 from the settings process for its window class.
    auto module=LoadLibraryExW(program.c_str(),nullptr,LOAD_LIBRARY_AS_DATAFILE);
    check(module!=nullptr,"panel resources");
    auto icon=LoadImageW(module,MAKEINTRESOURCEW(1),IMAGE_ICON,0,0,LR_DEFAULTSIZE|LR_SHARED);
    FreeLibrary(module);
    check(icon!=nullptr,"settings window icon");
    DesktopSettings s;
    VisionOptions vision;
    PanelView v{s,vision};
    s.cats.rename(3,L"\u5C0F\u6A58 <3\U0001F431");
    check(s.fullscreen.add(L"C:\\\u6D4B\u8BD5 & O'Brien\\studio.exe"),"app");
    v.screens={{L"a",1,{0,0,1920,1080},{},96,true},{L"b",2,{-1920,0,0,1080},{},96,false}};
    v.cameras.refresh({{L"USB",L"a"},{L"Webcam",L"b"}},vision.device,L"Camera");
    v.screen=L"b";
    v.gpu=L"GPU \"0\"\tx";
    for(int l=1;l<=languageCount;l++) {
        spoken=Language(l);
        PanelProcess panel;
        check(panel.start(nullptr,WM_APP,program,L" --check"),"panel start");
        panel.translate(PanelView::words());
        panel.publish(v.state());
        auto answer=wait(panel);
        if(answer!="ok") throw std::runtime_error("panel: "+answer);
    }
    spoken=Language::Simplified;
}

int wmain(int argc,wchar_t** argv) {
    // Children get the host's process ID first.
    if(argc==3 && !wcsncmp(argv[2],L"--",2)) {
        std::wstring mode=argv[2];
        if(mode==L"--stall") Sleep(20000);
        char block[512];
        DWORD n=0,m=0;
        while(mode==L"--echo" && ReadFile(GetStdHandle(STD_INPUT_HANDLE),block,sizeof(block),&n,nullptr) && n)
            if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),block,n,&m,nullptr)) break;
        return 0;
    }
    try {
        trayClicks();
        requests();
        commands();
        wchar_t self[MAX_PATH];
        check(GetModuleFileNameW(nullptr,self,MAX_PATH)>0,"test path");
        pipes(self);
        if(argc>1) conversation(argv[1]);
    } catch(const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
        return 1;
    }
}
