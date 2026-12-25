#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "../src/camera_win.hpp"
#include <cstdio>
#include <cstring>
#include <stdexcept>

using namespace paw;
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}

// No camera access. Even --model only runs inference on a blank image.
int main(int argc,char** argv) {
    if(argc==2 && !std::strcmp(argv[1],"--quit")) return 1;
    bool pair=argc==2 && !std::strcmp(argv[1],"--pair");
    if(pair || (argc==2 && !std::strcmp(argv[1],"--writer"))) {
        Sleep(50);
        HandFrame frames[2]{};
        frames[0].ms=GetTickCount64()-500;
        frames[1].ms=GetTickCount64();
        frames[1].aspect=1.25f;
        frames[1].joint[20].z=.25f;
        frames[1].secondConfidence=-.75f;
        frames[1].secondJoint[20].z=.5f;
        DWORD size=pair?524:268;
        DWORD written;
        for(auto& f:frames)
            if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),&f,size,&written,nullptr) || written!=size) return 1;
        Sleep(10000);
        return 0;
    }
    CameraWorker camera;
    HandFrame f;
    check(!camera.active() && !camera.poll(f) && !camera.start(-1),"unexpected grant");
    wchar_t path[MAX_PATH];
    check(GetModuleFileNameW(nullptr,path,MAX_PATH)>0,"test path");
    std::wstring cmd=L"\""+std::wstring(path)+L"\"";
    check(!camera.spawn(std::wstring(path)+L".missing",cmd) && !camera.active(),"failed launch");
    auto receive=[&] {
        auto start=GetTickCount64();
        while(camera.poll(f)) {
            if(f.ms) return;
            Sleep(5);
        }
        std::fprintf(stderr,"No fresh packet after %llu ms\n",(unsigned long long)(GetTickCount64()-start));
        throw std::runtime_error("worker failed");
    };
    for(int i=0;i<3;i++) {
        check(camera.spawn(path,cmd+(i==1?L" --pair":L" --writer"),i==1),"synthetic start");
        check(!camera.spawn(path,cmd),"double start");
        receive();
        check(f.aspect==1.25f && f.joint[20].z==.25f,"stale or partial packet");
        check(f.secondConfidence==(i==1?-.75f:0.f) && f.secondJoint[20].z==(i==1?.5f:0.f),"pair framing");
        if(i==0) {
            bool timedOut=false;
            for(int n=0;n<350 && !timedOut;n++) {Sleep(10);timedOut=!camera.poll(f);}
            check(timedOut,"stalled worker");
        }
        camera.stop();camera.stop();
        check(!camera.active() && !camera.poll(f) && !f.ms,"stop retained data");
    }
    check(camera.spawn(path,cmd+L" --quit"),"crash start");
    for(int n=0;n<200 && camera.poll(f);n++) Sleep(5);
    check(!camera.poll(f),"worker exit not detected");
    camera.stop();
    {
        wchar_t temp[MAX_PATH],saved[16]{};
        check(GetTempPathW(MAX_PATH,temp)>0,"temporary folder");
        const auto folder=std::wstring(temp)+L"PawCloser backend "+std::to_wstring(GetCurrentProcessId())+L"\\";
        const auto worker=folder+L"vision_worker.exe";
        const DWORD had=GetEnvironmentVariableW(L"PAWCLOSER_VISION",saved,16);
        SetEnvironmentVariableW(L"PAWCLOSER_VISION",nullptr);
        check(CreateDirectoryW(folder.c_str(),nullptr)!=FALSE,"backend folder");
        const bool without=CameraWorker::native(folder);
        CloseHandle(CreateFileW(worker.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr));
        const bool with=CameraWorker::native(folder);
        SetEnvironmentVariableW(L"PAWCLOSER_VISION",L"python");
        const bool python=CameraWorker::native(folder);
        DeleteFileW(worker.c_str());RemoveDirectoryW(folder.c_str());
        SetEnvironmentVariableW(L"PAWCLOSER_VISION",L"native");
        const bool forced=CameraWorker::native(folder);
        SetEnvironmentVariableW(L"PAWCLOSER_VISION",had?saved:nullptr);
        check(!without && with && !python && forced,"backend choice");
    }
    if(argc==2 && !std::strcmp(argv[1],"--model")) {
        for(bool two:{false,true}) {
            check(camera.start(0,true,two),"install the optional vision package next to this executable");
            receive();
            check(!f.confidence && !f.secondConfidence && f.aspect>1.33f && f.aspect<1.34f,"blank frame");
            camera.stop();
        }
        std::puts("Local model: no hand on blank frame in both modes");
    }
}
