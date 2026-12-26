#pragma once
// These two come before windows.h, which defines near.
#include "gestures.hpp"
#include "settings_win.hpp"
#include "autonomy_menu_win.hpp"
#include "cats_menu_win.hpp"
#include "child_win.hpp"
#include "camera_devices_win.hpp"
#include "command_win.hpp"
#include "screens.hpp"
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace paw {
inline std::string narrow(const std::wstring& text) {
    int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    std::string out(size_t(n),'\0');
    WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),out.data(),n,nullptr,nullptr);
    return out;
}
// One line of JSON. Only what the panel needs: no floats beyond a colour.
class JsonLine {
    std::string out;
    bool first=true;
    void name(const char* key) {
        if(!first) out+=',';
        first=false;
        if(key) quote(key);
        if(key) out+=':';
    }
    void quote(const std::string& text) {
        out+='"';
        for(char c:text) {
            if(c=='"' || c=='\\') {out+='\\';out+=c;}
            else if(static_cast<unsigned char>(c)<32) {
                char escape[8];
                std::snprintf(escape,sizeof(escape),"\\u%04x",unsigned(c));
                out+=escape;
            } else out+=c;
        }
        out+='"';
    }
public:
    // The key is null inside an array.
    void open(const char* key,char bracket) {name(key);out+=bracket;first=true;}
    void close(char bracket) {out+=bracket;first=false;}
    void add(const char* key,const std::wstring& text) {name(key);quote(narrow(text));}
    void add(const char* key,bool value) {name(key);out+=value?"true":"false";}
    void add(const char* key,int value) {name(key);out+=std::to_string(value);}
    void add(const char* key,unsigned value) {add(key,int(value));}
    void colour(const char* key,const npr::Vec& c) {
        auto part=[](float v) {return unsigned(std::clamp(v,0.f,1.f)*255+.5f);};
        add(key,int(part(c.x)<<16|part(c.y)<<8|part(c.z)));
    }
    std::string finish() {return std::move(out)+"\n";}
};

// Everything the panel can show. The host owns all of it.
struct PanelView {
    const DesktopSettings& settings;
    const VisionOptions& vision;
    int resident=0;
    bool changing=false,working=false,quiet=false;
    bool sync=false,keys=false,music=false,dj=false,musicMissing=false,camera=false,pass=false,startup=false;
    bool measuring=false,measured=false; // frame times: running, and something to show
    CameraList cameras{};
    std::vector<Screen> screens{};
    std::wstring screen{}; // id of the one in use
    std::wstring gpu{};

    // Lines and coats change only with the language.
    static std::string words() {
        JsonLine out;
        out.open(nullptr,'{');
        out.add("language",int(spoken));
        out.open("text",'{');
        for(int id=0;id<int(Text::Count);id++) out.add(detail::names[id],std::wstring(tr(Text(id))));
        out.close('}');
        out.open("coats",'[');
        for(auto& breed:npr::breeds) {
            auto& f=breed.fur;
            out.open(nullptr,'{');
            out.colour("base",f.base);out.colour("mark",f.mark);out.colour("patch",f.patches);
            out.colour("left",f.leftLight);out.colour("right",f.rightLight);
            out.add("pattern",int(f.pattern));
            out.add("muzzle",f.face>=1.5f?2:f.face>=.9f?1:f.face>0?3:0);
            out.add("dark_nose",f.nose>.5f);out.add("sock",f.sock>0);
            out.add("cheek",int(breed.shape.cheek*100));out.add("ear",int(breed.shape.ear*100));
            out.close('}');
        }
        out.close(']');
        out.close('}');
        return out.finish();
    }
    std::string state() const {
        const auto& s=settings;
        JsonLine out;
        out.open(nullptr,'{');
        out.open("state",'{');
        out.open("cats",'[');
        for(int cat:s.cats.order) {
            out.open(nullptr,'{');
            out.add("id",cat);out.add("name",s.cats.name(cat));out.add("breed",Roster::breedName(cat));
            out.add("away",s.cats.away[cat]);
            out.close('}');
        }
        out.close(']');
        out.add("resident",resident);out.add("changing",changing);
        out.add("minutes",s.cats.minutes);out.add("animated",s.cats.animated);out.add("cat_volume",s.cats.volume);
        out.add("working",working);out.add("quiet",quiet);
        out.add("sync",sync);out.add("keys",keys);out.add("music",music);out.add("dj",dj);out.add("music_missing",musicMissing);
        out.add("typing",s.typing);
        out.add("autonomy",s.autonomy.enabled);out.add("approach",s.autonomy.approach);
        out.add("calm",s.autonomy.quiet);out.add("frequency",s.autonomy.frequency);
        out.open("cameras",'[');
        for(const auto& d:cameras.items) {
            out.open(nullptr,'[');out.add(nullptr,d.name);out.add(nullptr,d.id);out.close(']');
        }
        out.close(']');
        out.add("camera",camera);out.add("device",vision.device);out.add("sensitivity",vision.sensitivity);
        out.add("mirror",vision.mirror);out.add("purr",vision.purr);
        out.open("gestures",'[');
        for(int i=1;i<int(Gesture::Count);i++) out.add(nullptr,vision.enabled[i]);
        out.close(']');
        const auto& mix=s.audio.mix;
        out.add("sound",mix.enabled);out.add("tone",unsigned(mix.tone));
        out.add("key_volume",mix.keyboard);out.add("mouse_volume",mix.mouse);
        out.add("scale",s.percent);out.add("pass",pass);
        out.add("fullscreen",s.fullscreen.mode-FullscreenRules::Off);
        out.open("apps",'[');
        for(auto& app:s.fullscreen.apps) out.add(nullptr,app);
        out.close(']');
        out.add("stream",int(s.stream));
        out.add("standard",s.keyboard.standard);out.add("board",int(s.keyboard.size));
        out.open("screens",'[');
        for(auto& each:screens) {
            out.open(nullptr,'{');
            out.add("number",each.number);out.add("width",each.full.width());out.add("height",each.full.height());
            out.add("primary",each.primary);out.add("current",each.id==screen);
            out.close('}');
        }
        out.close(']');
        out.add("language",int(s.language));out.add("theme",int(s.theme));out.add("startup",startup);
        out.add("gpu",unsigned(s.pref));out.add("saver",s.saver);out.add("gpu_name",gpu);
        out.add("measuring",measuring);out.add("measured",measured);
        out.close('}');
        out.close('}');
        return out.finish();
    }
};

// One line from the panel: a key, up to two numbers, then free text.
struct PanelRequest {
    std::string key;
    int a=-1,b=-1;
    std::wstring text; // all after the key, or after the number of a rename

    static std::optional<PanelRequest> parse(const std::string& line) {
        PanelRequest r;
        auto cut=std::min(line.find(' '),line.size());
        r.key=line.substr(0,cut);
        auto rest=cut<line.size()?line.substr(cut+1):std::string{};
        if(r.key.empty() || rest.size()>32768*3) return {};
        // Digits only. A sign, a fraction or an overflow is not a number.
        auto number=[&](size_t& at,int& value) {
            size_t end=at;
            while(end<rest.size() && rest[end]>='0' && rest[end]<='9') ++end;
            if(end==at || end-at>6 || (end<rest.size() && rest[end]!=' ')) return;
            value=std::stoi(rest.substr(at,end-at));
            at=std::min(end+1,rest.size());
        };
        size_t at=0;
        number(at,r.a);
        auto after=at;
        if(r.a>=0) number(at,r.b);
        if(r.key=="cat.rename") rest.erase(0,after);
        if(!rest.empty()) {
            r.text.resize(rest.size());
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,rest.data(),int(rest.size()),r.text.data(),int(r.text.size()));
            if(!n) return {};
            r.text.resize(size_t(n));
        }
        return r;
    }
};

// The menu command that brings a setting to the requested value, or 0 when it
// is there already or the menu would not offer it now. Requests carry the
// wanted value, never "toggle", so a late or repeated click cannot undo one.
inline UINT panelCommand(const PanelRequest& r,const PanelView& v) {
    const auto& s=v.settings;
    using Cat=CatCommand;using Auto=AutonomyCommand;using Desk=IntegrationCommand;
    auto toggle=[&](bool now,UINT cmd) {return (r.a==0 || r.a==1) && now!=(r.a==1)?cmd:0u;};
    auto pick=[&](int now,int count,UINT first) {return r.a>=0 && r.a<count && r.a!=now?first+UINT(r.a):0u;};
    const auto& k=r.key;
    if(k=="call") return Call;
    if(k=="return") return Return;
    if(k=="reset") return Reset;
    if(k=="quit") return Quit;
    if(k=="measure") return Measure;
    if(k=="report") return v.measured?UINT(Report):0u;
    if(k=="pass") return toggle(v.pass,Pass);
    if(k=="scale") return CatScale::valid(r.a) && r.a!=s.percent?Desk::scale+UINT((r.a-CatScale::least)/CatScale::step):0u;
    if(k=="gpu") return pick(int(s.pref),4,AutoGPU);
    if(k=="saver") return toggle(s.saver,SavePower);
    if(k=="fullscreen") return r.a==2 && s.fullscreen.apps.empty()?0:pick(int(s.fullscreen.mode-FullscreenRules::Off),3,FullscreenRules::Off);
    if(k=="app.add") return s.fullscreen.apps.size()<FullscreenRules::maxApps?UINT(FullscreenRules::Add):0u;
    if(k=="app.remove") {
        // By path: the list may have moved since the panel drew it.
        for(UINT i=0;i<s.fullscreen.apps.size();i++) if(s.fullscreen.apps[i]==r.text) return FullscreenRules::Remove+i;
        return 0;
    }
    if(k=="stream") return pick(int(s.stream),3,Desk::stream);
    if(k=="language") return pick(int(s.language),languageCount+1,Desk::language);
    if(k=="theme") return pick(int(s.theme),3,Desk::theme);
    if(k=="startup") return toggle(v.startup,Desk::startup);
    if(k=="sync") return v.sync || !v.dj?toggle(v.sync,SyncInput):0;
    if(k=="typing") return v.sync || v.dj?0:toggle(s.typing,Tap);
    // The rest needs the 3D desk.
    if(!v.working) return 0;
    if(k=="keys") return v.sync && !v.quiet && !v.dj?toggle(v.keys,ShowKeys):0;
    if(k=="music") return toggle(v.music,MusicDesk);
    if(k=="standard") return pick(s.keyboard.standard,4,Desk::standard);
    if(k=="board") return pick(int(s.keyboard.size),3,Desk::size);
    if(k=="autonomy") return toggle(s.autonomy.enabled,UINT(Auto::Toggle));
    if(k=="approach") return toggle(s.autonomy.approach,UINT(Auto::Approach));
    if(k=="calm") return toggle(s.autonomy.quiet,UINT(Auto::Quiet));
    if(k=="frequency") return pick(s.autonomy.frequency,3,UINT(Auto::Low));
    if(k=="camera") return r.a==1 && (v.quiet || v.cameras.items.empty())?0:r.a==1 && !v.camera?UINT(StartCamera):r.a==0 && v.camera?UINT(StopCamera):0u;
    if(k=="device") {
        int index=v.cameras.index(r.a);
        return v.camera || r.a==v.vision.device || index<0?0:Device+UINT(index);
    }
    if(k=="sensitivity") return pick(v.vision.sensitivity,3,Sensitivity);
    if(k=="mirror") return toggle(v.vision.mirror,Mirror);
    if(k=="purr") return s.cats.volume?toggle(v.vision.purr,Purr):0;
    if(k=="gesture") {
        // The heart needs a second hand, which the worker is started with.
        if(r.a<1 || r.a>=int(Gesture::Count) || (r.b!=0 && r.b!=1) || (r.a==int(Gesture::Heart) && v.camera)) return 0;
        return v.vision.enabled[r.a]!=(r.b==1)?EnableGesture+UINT(r.a):0u;
    }
    if(k=="sound") return toggle(s.audio.mix.enabled,DeskAudio::Toggle);
    if(k=="tone") return pick(int(s.audio.mix.tone),3,DeskAudio::Classic);
    if(k=="key.volume") return pick(int(s.audio.mix.keyboard),5,DeskAudio::KeyLevel);
    if(k=="mouse.volume") return pick(int(s.audio.mix.mouse),5,DeskAudio::MouseLevel);
    if(k=="try") return v.quiet?0:pick(-1,3,DeskAudio::TryKey);
    if(k=="shift") return pick(int(std::find(std::begin(Roster::intervals),std::end(Roster::intervals),s.cats.minutes)-
                                   std::begin(Roster::intervals)),int(std::size(Roster::intervals)),Cat::interval);
    if(k=="animated") return toggle(s.cats.animated,Cat::animated);
    if(k=="cat.volume") return pick(int(s.cats.volume),5,Cat::volume);
    if(r.a<0 || r.a>=Roster::count) return 0;
    const UINT base=Cat::first+UINT(r.a)*Cat::Items;
    if(k=="cat.now") return r.a!=v.resident && !v.changing?base+Cat::Now:0;
    if(k=="cat.join") return (r.b==0 || r.b==1) && s.cats.away[r.a]==(r.b==1)?base+Cat::Join:0;
    if(k=="cat.up") return s.cats.movable(r.a,-1)?base+Cat::Earlier:0;
    if(k=="cat.down") return s.cats.movable(r.a,1)?base+Cat::Later:0;
    if(k=="cat.hear") return s.cats.volume && !v.quiet?base+Cat::Hear:0;
    return 0;
}

// The settings window is a separate program that starts with the menu item and
// ends with the cat. The two talk over inherited pipes, so nothing else on the
// desktop can send it requests. Neither pipe is touched on the UI thread: a
// stuck panel must not freeze the cat.
class PanelProcess {
    HANDLE job=nullptr,toPanel=nullptr,fromPanel=nullptr;
    DWORD id=0;
    std::thread reader,writer;
    std::mutex guard;
    std::condition_variable ready;
    std::vector<std::string> inbox;
    std::string words,state,extra,last; // newest unsent lines, and the last state sent
    bool stopping=false,gone=false;
    static constexpr size_t longest=128*1024;

    void read(HWND host,UINT message) {
        std::string pending;
        char block[4096];
        DWORD n=0;
        while(ReadFile(fromPanel,block,sizeof(block),&n,nullptr) && n) {
            pending.append(block,n);
            bool found=false;
            for(size_t end;(end=pending.find('\n'))!=pending.npos;pending.erase(0,end+1)) {
                std::lock_guard<std::mutex> lock(guard);
                if(inbox.size()<256) inbox.push_back(pending.substr(0,end));
                found=true;
            }
            if(pending.size()>longest) break;
            if(found) PostMessageW(host,message,0,0);
        }
        {
            std::lock_guard<std::mutex> lock(guard);
            gone=true;
        }
        PostMessageW(host,message,0,0);
    }
    void write() {
        for(;;) {
            std::string bytes;
            {
                std::unique_lock<std::mutex> lock(guard);
                ready.wait(lock,[&]{return stopping || !words.empty() || !state.empty() || !extra.empty();});
                if(stopping) return;
                bytes=words+state+extra;
                words.clear();state.clear();extra.clear();
            }
            for(size_t at=0;at<bytes.size();) {
                DWORD n=0;
                if(!WriteFile(toPanel,bytes.data()+at,DWORD(bytes.size()-at),&n,nullptr) || !n) return;
                at+=n;
            }
        }
    }
public:
    PanelProcess()=default;
    PanelProcess(const PanelProcess&)=delete;
    PanelProcess& operator=(const PanelProcess&)=delete;
    ~PanelProcess() {close();}
    static std::wstring path() {
        std::wstring file(32768,L'\0');
        DWORD n=GetModuleFileNameW(nullptr,file.data(),DWORD(file.size()));
        if(!n || n>=file.size()) return {};
        file.resize(n);
        file.resize(file.find_last_of(L'\\')+1);
        return file+L"PawCloserPanel.exe";
    }
    static bool installed() {return GetFileAttributesW(path().c_str())!=INVALID_FILE_ATTRIBUTES;}
    bool active() const {return job!=nullptr;}
    bool start(HWND host,UINT message,const std::wstring& exe=path(),const std::wstring& arguments={}) {
        if(active()) return false;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        HANDLE input=nullptr,output=nullptr;
        job=CreateJobObjectW(nullptr,nullptr);
        auto sink=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        bool ok=job && sink!=INVALID_HANDLE_VALUE &&
            CreatePipe(&input,&toPanel,&sa,65536) && CreatePipe(&fromPanel,&output,&sa,4096) &&
            SetHandleInformation(toPanel,HANDLE_FLAG_INHERIT,0) && SetHandleInformation(fromPanel,HANDLE_FLAG_INHERIT,0) &&
            launchChild(job,exe,L"\""+exe+L"\" "+std::to_wstring(GetCurrentProcessId())+arguments,input,output,sink,&id);
        if(input) CloseHandle(input);
        if(output) CloseHandle(output);
        if(sink!=INVALID_HANDLE_VALUE) CloseHandle(sink);
        if(ok) {
            stopping=gone=false;
            AllowSetForegroundWindow(id);
            reader=std::thread([this,host,message]{read(host,message);});
            writer=std::thread([this]{write();});
        } else close();
        return ok;
    }
    void close() {
        {
            std::lock_guard<std::mutex> lock(guard);
            stopping=true;
        }
        ready.notify_all();
        // Ending the panel breaks both pipes, which frees a blocked thread.
        if(job) CloseHandle(job);
        if(reader.joinable()) reader.join();
        if(writer.joinable()) writer.join();
        if(toPanel) CloseHandle(toPanel);
        if(fromPanel) CloseHandle(fromPanel);
        job=toPanel=fromPanel=nullptr;
        id=0;
        inbox.clear();words.clear();state.clear();extra.clear();last.clear();
    }
    void translate(const std::string& line) {send(words,line);}
    void publish(const std::string& line) {
        if(line==last) return;
        last=line;
        send(state,line);
    }
    void raise() {
        AllowSetForegroundWindow(id);
        send(extra,"{\"raise\":true}\n");
    }
    // Requests since the last call. False once the panel is closed.
    bool take(std::vector<std::string>& lines) {
        std::lock_guard<std::mutex> lock(guard);
        lines=std::move(inbox);
        inbox.clear();
        return !gone;
    }
private:
    void send(std::string& slot,const std::string& line) {
        if(!active()) return;
        {
            std::lock_guard<std::mutex> lock(guard);
            slot=line;
        }
        ready.notify_one();
    }
};
} // namespace paw
