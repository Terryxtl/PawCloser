#pragma once
#include "adapters.hpp"
#include "audio_menu_win.hpp"
#include "behavior.hpp"
#include "fullscreen_win.hpp"
#include "integration_menu_win.hpp"
#include "roster.hpp"
#include <shlobj.h>
#include <sstream>

namespace paw {
// Deliberate allowlist. Following the keyboard and mouse is on until the user
// stops it, and that choice is remembered. Key names, the camera,
// click-through and live state never cross a launch boundary.
struct DesktopSettings {
    Preference pref=Preference::Auto;
    bool saver=false,typing=false,follow=true,autoMusic=false;
    int percent=100;
    DeskAudio audio;
    FullscreenRules fullscreen;
    AutonomyOptions autonomy;
    Roster cats;
    Language language=Language::Auto;
    Theme theme=Theme::System;
    KeyboardChoice keyboard;
    Stream stream=Stream::Off;
    Perch perch;

    std::wstring encode() const {
        std::wostringstream out;
        const auto& mix=audio.mix;
        out<<std::boolalpha<<L"version = 8\n"
           <<L"scale = "<<percent<<L"\n"
           <<L"gpu = "<<unsigned(pref)<<L"\n"
           <<L"battery_saver = "<<saver<<L"\n"
           <<L"simulate_typing = "<<typing<<L"\n"
           <<L"follow_input = "<<follow<<L"\n"
           <<L"auto_music = "<<autoMusic<<L"\n"
           <<L"sound = "<<mix.enabled<<L"\n"
           <<L"tone = "<<unsigned(mix.tone)<<L"\n"
           <<L"keyboard_level = "<<mix.keyboard<<L"\n"
           <<L"mouse_level = "<<mix.mouse<<L"\n"
           <<L"autonomy = "<<autonomy.enabled<<L"\n"
           <<L"autonomy_approach = "<<autonomy.approach<<L"\n"
           <<L"autonomy_quiet = "<<autonomy.quiet<<L"\n"
           <<L"autonomy_frequency = "<<autonomy.frequency<<L"\n"
           <<L"cat = "<<cats.current<<L"\n"
           <<L"shift_minutes = "<<cats.minutes<<L"\n"
           <<L"shift_animation = "<<cats.animated<<L"\n"
           <<L"cat_volume = "<<cats.volume<<L"\n"
           <<L"cat_count = "<<Roster::count<<L"\n";
        for(int k=0;k<Roster::count;k++) {
            auto n=std::to_wstring(k+1);
            out<<L"order_"<<n<<L" = "<<cats.order[k]<<L"\n"
               <<L"away_"<<n<<L" = "<<cats.away[k]<<L"\n"
               <<L"name_"<<n<<L" = \""<<cats.names[k]<<L"\"\n";
        }
        out<<L"language = "<<int(language)<<L"\n"
           <<L"theme = "<<int(theme)<<L"\n"
           <<L"keyboard = "<<keyboard.standard<<L"\n"
           <<L"keyboard_size = "<<int(keyboard.size)<<L"\n"
           <<L"stream = "<<int(stream)<<L"\n"
           <<L"display = \""<<perch.home<<L"\"\n"
           <<L"spot_count = "<<perch.spots.size()<<L"\n";
        int k=0;
        for(auto& spot:perch.spots) {
            auto n=std::to_wstring(++k);
            out<<L"spot_"<<n<<L" = \""<<spot.screen<<L"\"\n"
               <<L"spot_x_"<<n<<L" = "<<spot.x<<L"\n"
               <<L"spot_y_"<<n<<L" = "<<spot.y<<L"\n";
        }
        out<<L"fullscreen = "<<fullscreen.mode-FullscreenRules::Off<<L"\n"
           <<L"app_count = "<<fullscreen.apps.size()<<L"\n";
        unsigned i=0;
        for(auto path:fullscreen.apps) {
            // Windows file names exclude quotes and forward slashes.
            std::replace(path.begin(),path.end(),L'\\',L'/');
            out<<L"app_"<<++i<<L" = \""<<path<<L"\"\n";
        }
        return out.str();
    }
    // Read only the flat TOML schema emitted above. Reject a partial or
    // unfamiliar file as a unit and leave it untouched.
    static std::optional<DesktopSettings> decode(const std::wstring& text) {
        DesktopSettings s;
        auto& mix=s.audio.mix;
        std::wistringstream in(text);
        std::wstring line;
        auto read=[&](const wchar_t* name,auto& value) {
            if(!std::getline(in,line) || line.find(L'-')!=line.npos) return false;
            std::wistringstream row(line);
            std::wstring key;
            wchar_t equals=0;
            return (row>>std::boolalpha>>key>>equals>>value) && key==name &&
                   equals==L'=' && (row>>std::ws).eof();
        };
        // A quoted value on a line of its own. The writer never emits escapes.
        auto quoted=[&](const std::wstring& key,std::wstring& value) {
            if(!std::getline(in,line)) return false;
            if(!line.empty() && line.back()==L'\r') line.pop_back();
            auto prefix=key+L" = \"";
            if(line.size()<=prefix.size() || line.compare(0,prefix.size(),prefix) || line.back()!=L'"') return false;
            value=line.substr(prefix.size(),line.size()-prefix.size()-1);
            return value.find_first_of(L"\"\\")==value.npos;
        };
        // A file from before a cat was added keeps its order and gains the rest.
        auto roster=[&](Roster& cats) {
            int known=0;
            if(!read(L"cat",cats.current) || !read(L"shift_minutes",cats.minutes) ||
               !read(L"shift_animation",cats.animated) || !read(L"cat_volume",cats.volume) ||
               !read(L"cat_count",known) || known<1 || known>Roster::count) return false;
            for(int k=0;k<known;k++) {
                auto n=std::to_wstring(k+1);
                if(!read((L"order_"+n).c_str(),cats.order[k]) || !read((L"away_"+n).c_str(),cats.away[k]) ||
                   !quoted(L"name_"+n,cats.names[k])) return false;
            }
            return cats.valid();
        };
        auto integration=[&](unsigned version) {
            unsigned language=0,theme=0,size=0,stream=0,count=0;
            if(!read(L"language",language) || language>unsigned(languageCount) ||
               (version>=7 && (!read(L"theme",theme) || theme>2)) ||
               !read(L"keyboard",s.keyboard.standard) || !read(L"keyboard_size",size) || size>2 ||
               !read(L"stream",stream) || stream>2 || !quoted(L"display",s.perch.home) ||
               !read(L"spot_count",count) || count>Perch::maxSpots) return false;
            s.language=Language(language);
            s.theme=Theme(theme);
            s.keyboard.size=BoardSize(size);
            s.stream=Stream(stream);
            for(unsigned k=1;k<=count;k++) {
                auto n=std::to_wstring(k);
                Perch::Spot spot;
                if(!quoted(L"spot_"+n,spot.screen) || !read((L"spot_x_"+n).c_str(),spot.x) ||
                   !read((L"spot_y_"+n).c_str(),spot.y)) return false;
                s.perch.spots.push_back(std::move(spot));
            }
            return s.keyboard.valid() && s.perch.valid();
        };
        unsigned version=0,gpu=0,tone=0,mode=0,count=0;
        if(!read(L"version",version) || version<1 || version>8 ||
           !read(L"scale",s.percent) || !CatScale::valid(s.percent) ||
           !read(L"gpu",gpu) || gpu>unsigned(Preference::System) ||
           !read(L"battery_saver",s.saver) || !read(L"simulate_typing",s.typing) ||
           (version>=6 && !read(L"follow_input",s.follow)) ||
           (version>=8 && !read(L"auto_music",s.autoMusic)) ||
           !read(L"sound",mix.enabled) || !read(L"tone",tone) || tone>unsigned(KeyTone::Crisp) ||
           !read(L"keyboard_level",mix.keyboard) || mix.keyboard>4 ||
           !read(L"mouse_level",mix.mouse) || mix.mouse>4 ||
           (version>=2 && (!read(L"autonomy",s.autonomy.enabled) ||
                           !read(L"autonomy_approach",s.autonomy.approach) ||
                           !read(L"autonomy_quiet",s.autonomy.quiet) ||
                           !read(L"autonomy_frequency",s.autonomy.frequency) ||
                           s.autonomy.frequency>2)) ||
           (version>=3 && !roster(s.cats)) ||
           (version>=4 && !integration(version)) ||
           !read(L"fullscreen",mode) || mode>2 ||
           !read(L"app_count",count) || count>FullscreenRules::maxApps) return {};
        // Older versions wrote their default of true with any other change.
        if(version<5) s.typing=false;
        s.pref=Preference(gpu);
        mix.tone=KeyTone(tone);
        s.fullscreen.mode=FullscreenRules::Off+mode;
        while(std::getline(in,line)) {
            if(!line.empty() && line.back()==L'\r') line.pop_back();
            auto prefix=L"app_"+std::to_wstring(s.fullscreen.apps.size()+1)+L" = \"";
            if(line.size()<=prefix.size() || line.compare(0,prefix.size(),prefix) ||
               line.back()!=L'"' || line.find(L'\\')!=line.npos) return {};
            auto path=line.substr(prefix.size(),line.size()-prefix.size()-1);
            std::replace(path.begin(),path.end(),L'/',L'\\');
            if(!s.fullscreen.add(path)) return {};
        }
        if(s.fullscreen.apps.size()!=count || (s.fullscreen.mode==FullscreenRules::Selected && !count)) return {};
        return s;
    }
};

class SettingsFile {
    std::wstring directory,file,last;
    bool writable=false;
public:
    static std::wstring localDirectory() {
        PWSTR root=nullptr;
        HRESULT status=SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&root);
        std::wstring path;
        if(SUCCEEDED(status)) path=std::wstring(root)+L"\\PawCloser";
        CoTaskMemFree(root);
        return path;
    }
    bool load(const std::wstring& folder,DesktopSettings& settings) {
        writable=false;
        if(folder.empty()) return false;
        directory=folder;
        file=folder+L"\\settings.toml";
        HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                             nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE) {
            DWORD error=GetLastError();
            if(error!=ERROR_FILE_NOT_FOUND && error!=ERROR_PATH_NOT_FOUND) return false;
            settings=DesktopSettings{};
        } else {
            LARGE_INTEGER size{};
            DWORD count=0;
            std::string bytes;
            if(GetFileSizeEx(h,&size) && size.QuadPart>0 && size.QuadPart<=2*1024*1024)
                bytes.resize(size_t(size.QuadPart));
            bool ok=!bytes.empty() && ReadFile(h,bytes.data(),DWORD(bytes.size()),&count,nullptr);
            CloseHandle(h);
            if(!ok || count!=bytes.size()) return false;
            std::wstring text(count,L'\0');
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(count),text.data(),int(count));
            if(!n) return false;
            text.resize(n);
            auto parsed=DesktopSettings::decode(text);
            if(!parsed) return false;
            settings=std::move(*parsed);
        }
        last=settings.encode();
        writable=true;
        return true;
    }
    bool save(const DesktopSettings& settings) {
        if(!writable) return false;
        auto text=settings.encode();
        if(text==last) return true;
        std::string bytes(text.size()*3,'\0');
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),int(text.size()),
                                  bytes.data(),int(bytes.size()),nullptr,nullptr);
        if(!n || (!CreateDirectoryW(directory.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS))
            return false;
        auto temp=file+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE) return false;
        DWORD written=0;
        bool ok=WriteFile(h,bytes.data(),DWORD(n),&written,nullptr) && written==DWORD(n) && FlushFileBuffers(h);
        CloseHandle(h);
        if(!ok || !MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(temp.c_str());
            return false;
        }
        last=std::move(text);
        return true;
    }
};
} // namespace paw
