#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/benchmark_win.hpp"
#include <fstream>
#include <iterator>
#include <stdexcept>

static void verify(bool ok) {if(!ok) throw std::runtime_error("benchmark report check failed");}

int main() {
    using namespace paw;
    using Next=Benchmark::Next;
    Preference pref=Preference::Auto;
    int percent=0;
    for(bool probe:{true,false}) {
        auto name="report-"+std::to_string(GetCurrentProcessId())+".tsv";
        std::wstring path(name.begin(),name.end());
        const wchar_t* args[]={L"PawCloser.exe",probe?L"--probe":L"--baseline",L"integrated",L"40",path.c_str()};
        {
            Benchmark test;
            verify(!test.open(4,args,pref,percent) && !test.active());
            verify(test.open(5,args,pref,percent) && test.active());
            verify(pref==Preference::Integrated && percent==40);
            test.connected(L"核显");
            if(probe) {
                verify(test.present(0)==Next::Continue && test.present(19999)==Next::Continue);
                verify(test.present(20000)==Next::Retry);
            } else {
                Next next=Next::Continue;
                for(int i=0;i<100000 && next==Next::Continue;i++) next=test.present(i*20.);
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
        verify(text.find(u8"selected\t核显\r\n")!=std::string::npos);
        verify((text.find("3\t30000\t20.000\t20.000\t20.000\t0.0000")!=std::string::npos)==!probe);
    }
}
