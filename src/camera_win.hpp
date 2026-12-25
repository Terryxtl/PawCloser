#pragma once
#include "gestures.hpp" // before windows.h, which defines near
#include "child_win.hpp"
#include <windows.h>
#include <cstddef>
#include <cmath>
#include <string>

namespace paw {
// The worker (including the venv launcher and its child) belongs to a private
// job. Never let it open a device before kill-on-close is armed.
class CameraWorker {
    bool paired=false;
    HANDLE job=nullptr,reader=nullptr;
    uint64_t deadline=0,acceptAfter=0;
public:
    CameraWorker()=default;
    CameraWorker(const CameraWorker&)=delete;
    CameraWorker& operator=(const CameraWorker&)=delete;
    ~CameraWorker() {stop();}
    bool active() const {return job!=nullptr;}
    void stop() {
        if(job) CloseHandle(job);
        if(reader) CloseHandle(reader);
        reader=job=nullptr;
        paired=false;
        deadline=acceptAfter=0;
    }
    // The native worker, wherever it is installed. PAWCLOSER_VISION=native insists
    // on it. Any other value picks Python, which reads the same variable.
    static bool native(const std::wstring& folder) {
        wchar_t choice[7]{};
        const DWORD n=GetEnvironmentVariableW(L"PAWCLOSER_VISION",choice,7);
        if(n) return n==6 && std::wstring(choice)==L"native";
        return GetFileAttributesW((folder+L"vision_worker.exe").c_str())!=INVALID_FILE_ATTRIBUTES;
    }
    bool start(int device,bool check=false,bool pair=false) {
        if(active() || device<0 || device>3) return false;
        wchar_t path[MAX_PATH];
        DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!n || n==MAX_PATH) return false;
        std::wstring base(path);
        base.resize(base.find_last_of(L'\\')+1);
        base+=L"vision\\";
        auto arg=check?L"--check":std::to_wstring(device);
        if(pair) arg+=L" --pair";
        if(native(base)) {
            const auto exe=base+L"vision_worker.exe";
            return spawn(exe,L"\""+exe+L"\" "+arg,pair);
        }
        auto exe=base+L"Scripts\\python.exe";
        auto command=L"\""+exe+L"\" -I -B \""+base+L"worker.py\" "+arg;
        return spawn(exe,command,pair);
    }
    bool spawn(const std::wstring& exe,const std::wstring& command,bool pair=false) {
        if(active()) return false;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        HANDLE output=nullptr;
        if(!CreatePipe(&reader,&output,&sa,4096)) return false;
        auto sink=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                              &sa,OPEN_EXISTING,0,nullptr);
        job=CreateJobObjectW(nullptr,nullptr);
        bool ok=job && sink!=INVALID_HANDLE_VALUE && launchChild(job,exe,command,sink,output,sink);
        CloseHandle(output);
        if(sink!=INVALID_HANDLE_VALUE) CloseHandle(sink);
        if(!ok) stop();
        else {paired=pair;acceptAfter=GetTickCount64();deadline=acceptAfter+15000;}
        return ok;
    }
    void discard() {if(active()) acceptAfter=GetTickCount64();}
    // Never block the compositor. Drain complete packets, keeping only the newest.
    bool poll(HandFrame& frame) {
        static_assert(offsetof(HandFrame,secondConfidence)==268);
        static_assert(offsetof(HandFrame,secondJoint)+sizeof(frame.secondJoint)==524);
        const DWORD size=paired?524:268;
        DWORD bytes=0;
        frame={};
        if(!active() || !PeekNamedPipe(reader,nullptr,0,nullptr,&bytes,nullptr)) return false;
        for(;bytes>=size;bytes-=size) {
            DWORD count=0;
            if(!ReadFile(reader,&frame,size,&count,nullptr) || count!=size) return false;
        }
        auto now=GetTickCount64();
        if(now>deadline) {frame={};return false;}
        if(frame.ms<=acceptAfter || frame.ms>now || now-frame.ms>200) {
            frame={};return true;
        }
        // Only a new, well-formed sample (including no hand) proves liveness.
        bool valid=std::abs(frame.confidence)<=1 && frame.aspect>=.5f && frame.aspect<=3;
        for(auto p:frame.joint)
            valid=valid && std::abs(p.x)<2 && std::abs(p.y)<2 && std::abs(p.z)<2;
        valid=valid && std::abs(frame.secondConfidence)<=1;
        for(auto p:frame.secondJoint)
            valid=valid && std::abs(p.x)<2 && std::abs(p.y)<2 && std::abs(p.z)<2;
        if(!valid) {frame={};return true;}
        acceptAfter=frame.ms;
        deadline=now+2500;
        return true;
    }
};
} // namespace paw
