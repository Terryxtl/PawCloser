#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/benchmark_win.hpp"
#include <fstream>
#include <iterator>
#include <stdexcept>

static void verify(bool ok) {if(!ok) throw std::runtime_error("benchmark report check failed");}

static void report(bool probe,bool fallback) {
    using namespace paw;
    using Next=Benchmark::Next;
    Preference pref=Preference::Auto;
    int percent=0;
    auto name="report-"+std::to_string(GetCurrentProcessId())+".tsv";
    std::wstring path(name.begin(),name.end());
    const wchar_t* args[]={L"PawCloser.exe",probe?L"--probe":L"--baseline",L"integrated",L"40",path.c_str()};
    {
        Benchmark test;
        verify(!test.open(4,args,pref,percent) && !test.active());
        verify(test.open(5,args,pref,percent) && test.active());
        verify(pref==Preference::Integrated && percent==40);
        Adapter selected{0,fallback?GPU::Discrete:GPU::Integrated,false,1};
        test.connected(fallback?L"独显":L"核显",selected);
        if(probe) {
            verify(test.present(0)==Next::Continue && test.present(19999)==Next::Continue);
            verify(test.present(20000)==Next::Retry);
            test.reconnected(L"独显",{0,GPU::Discrete,false,fallback?1u:2u},20500,500);
            for(int i=1;i<1000;i++) verify(test.present(20500+i*20)==Next::Continue);
            verify(test.present(40500)==Next::Done);
        } else {
            Next next=Next::Continue;
            // Miss the first round only. Later passes cannot mask that miss.
            int now=0;
            for(int i=0;i<130000 && next==Next::Continue;i++) {
                next=test.present(now);
                now+=!fallback && now<660000?20:16;
            }
            verify(next==Next::Done);
        }
        test.line(L"status\tcomplete");
    }
    Benchmark another;
    verify(!another.open(5,args,pref,percent));
    std::ifstream file(name,std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(file)),{});
    file.close();
    verify(DeleteFileW(path.c_str())!=0);
    auto has=[&](const char* part){return text.find(part)!=std::string::npos;};
    verify(has(fallback?u8"selected\t独显\t0000000000000001\tnon-UMA":u8"selected\t核显\t0000000000000001\tUMA"));
    verify(has(fallback?"initial_preference\tfallback":"initial_preference\tmatch"));
    if(probe) {
        verify(has("leg\tbefore\tintervals\t2\t"));
        verify(has(fallback?"recovery\tsame_device\t":"recovery\tswitched\t"));
        verify(has("rebuild_ms\t500.000\r\n"));
        verify(has("leg\tafter\tintervals\t1000\tp50_ms\t20.000\tp95_ms\t20.000\tp99_ms\t20.000\tover_33.3_pct\t0.0000"));
        verify(!has("frame_timing"));
    } else {
        verify(has("3\t37500\t16.000\t16.000\t16.000\t0.0000"));
        verify(has(fallback?"frame_timing\tpass":"frame_timing\tmiss"));
        verify(!has("leg\t"));
    }
}
// Standby frames keep their own count and never look like missed frames.
static void steady(const wchar_t* mode,bool quiet) {
    using namespace paw;
    Preference pref=Preference::Auto;
    int percent=0;
    auto name="steady-"+std::to_string(GetCurrentProcessId())+".tsv";
    std::wstring path(name.begin(),name.end());
    const wchar_t* args[]={L"PawCloser.exe",mode,L"integrated",L"100",path.c_str()};
    {
        Benchmark test;
        verify(test.open(5,args,pref,percent) && !test.calm());
        test.connected(L"核显",{0,GPU::Integrated,false,1});
        for(int i=0;i<60;i++) test.advance(1./60);
        if(quiet) verify(test.calm());
        double now=0;
        auto next=Benchmark::Next::Continue;
        for(int i=0;next==Benchmark::Next::Continue;i++) {
            bool active=i%4!=0;
            next=test.present(now,active);
            now+=active?16:32;
            verify(i<10000);
        }
        verify(next==Benchmark::Next::Done && now>=70000 && now<70100);
    }
    std::ifstream file(name,std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(file)),{});
    file.close();
    verify(DeleteFileW(path.c_str())!=0);
    verify(text.find("\t16.000\t16.000\t16.000\t0.0000\t751\t")!=std::string::npos);
    verify(text.find("frame_timing")==std::string::npos);
}
int main() {
    steady(L"--idle",true);
    steady(L"--autonomy",false);
    steady(L"--handoff",false);
    steady(L"--music",false);
    for(bool probe:{true,false}) for(bool fallback:{true,false}) report(probe,fallback);
}
