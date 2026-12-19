#pragma once
#include "baseline.hpp"
#include "npr/study.hpp"
#include "adapters.hpp"
#include <windows.h>
#include <cwchar>
#include <cstdio>
#include <string>

namespace paw {
// Opt-in only. Keep benchmark input and output separate from the interactive pet.
class Benchmark {
    HANDLE file=INVALID_HANDLE_VALUE;
    Baseline run;
    double first=-1;
    bool probe=false;
    static double cpuMs() {
        FILETIME created{},exited{},kernel{},user{};
        if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user)) return -1;
        auto ms=[](FILETIME t){return (double(t.dwHighDateTime)*4294967296.+t.dwLowDateTime)/10000.;};
        return ms(kernel)+ms(user);
    }
    double cpu=-1,runFirst=0;
    static int supply() {
        SYSTEM_POWER_STATUS power{};
        return GetSystemPowerStatus(&power)?power.ACLineStatus:255;
    }
    int initialPower=255;
public:
    npr::Study study;
    std::wstring attempts;
    Benchmark()=default;
    Benchmark(const Benchmark&)=delete;
    Benchmark& operator=(const Benchmark&)=delete;
    bool powerChanged() const {return supply()!=initialPower;}
    ~Benchmark() { if(active()) CloseHandle(file); }
    bool active() const { return file!=INVALID_HANDLE_VALUE; }
    void line(const std::wstring& text) {
        if(!active()) return;
        auto message=text+L"\r\n";
        int n=WideCharToMultiByte(CP_UTF8,0,message.c_str(),int(message.size()),nullptr,0,nullptr,nullptr);
        std::string bytes(n,'\0');
        DWORD written=0;
        if(!n || !WideCharToMultiByte(CP_UTF8,0,message.c_str(),int(message.size()),bytes.data(),n,nullptr,nullptr)
           || !WriteFile(file,bytes.data(),DWORD(n),&written,nullptr) || written!=DWORD(n))
            throw E_FAIL;
    }
    bool open(int argc,const wchar_t* const* argv,Preference& pref,int& percent) {
        if(argc<2) return true;
        probe=std::wstring(argv[1])==L"--probe";
        if(!probe && std::wstring(argv[1])!=L"--baseline") return true;
        if(argc!=5) return false;
        const std::wstring mode=argv[2],size=argv[3];
        if(mode==L"auto") pref=Preference::Auto;
        else if(mode==L"integrated") pref=Preference::Integrated;
        else if(mode==L"discrete") pref=Preference::Discrete;
        else if(mode==L"system") pref=Preference::System;
        else return false;
        if(size!=L"40" && size!=L"100" && size!=L"140") return false;
        percent=_wtoi(argv[3]);
        file=CreateFileW(argv[4],GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(!active()) return false;
        initialPower=supply();
        line(L"mode\t"+std::wstring(argv[1])+L"\tpreference\t"+mode+L"\tscale_percent\t"+size);
        line(L"primary_px\t"+std::to_wstring(GetSystemMetrics(SM_CXSCREEN))+L"x"+
             std::to_wstring(GetSystemMetrics(SM_CYSCREEN))+L"\tpower\t"+
             (initialPower==1?L"ac":initialPower==0?L"battery":L"unknown"));
        return true;
    }
    void connected(const std::wstring& name) {
        line(attempts+L"selected\t"+name);
        attempts.clear();
    }
    enum class Next { Continue, Retry, Done };
    Next present(double now) {
        if(first<0) {
            first=now;
            if(!probe) line(L"round\tintervals\tp50_ms\tp95_ms\tp99_ms\tover_33.3_pct\tprocess_cpu_pct");
        }
        if(probe) return now-first>=20000?Next::Retry:Next::Continue;
        bool starting=run.start<0;
        bool finished=run.present(now);
        if(starting && run.start>=0) {cpu=cpuMs();runFirst=run.start;}
        if(finished) {
            auto s=run.summary;
            double used=cpuMs();
            SYSTEM_INFO info{};
            GetSystemInfo(&info);
            double load=cpu<0 || used<0?-1:100.*(used-cpu)/((now-runFirst)*info.dwNumberOfProcessors);
            wchar_t row[256]{};
            swprintf_s(row,L"%d\t%u\t%.3f\t%.3f\t%.3f\t%.4f\t%.3f",run.completed,
                       unsigned(run.metrics.intervals.size()),s.p50,s.p95,s.p99,s.slowPercent,load);
            line(row);
            if(run.completed==Baseline::rounds) return Next::Done;
        }
        return Next::Continue;
    }
};
}
