#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "../src/vision_capture_win.hpp"
#include "../src/vision_tracker.hpp"
#include <bcrypt.h>
#include <psapi.h>
#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>

using namespace paw::vision;
namespace {
namespace fs = std::filesystem;

fs::path directory() {
    wchar_t path[MAX_PATH];
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!n || n==MAX_PATH) throw std::runtime_error("worker path");
    return fs::path(path).parent_path();
}

// Hash the same bytes that go to ORT. Never reopen a path after verification.
Ort::Session load(const Ort::Env& env,const Ort::SessionOptions& options,
                  const char* name,const char* expected) {
    std::ifstream file(directory()/name,std::ios::binary|std::ios::ate);
    std::streamoff length=file.tellg();
    if(length<=0 || length>8*1024*1024) throw std::runtime_error("model size");
    std::vector<BYTE> bytes(static_cast<size_t>(length));
    if(!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()),length))
        throw std::runtime_error("model read");
    BYTE hash[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,bytes.data(),ULONG(length),hash,sizeof(hash))<0)
        throw std::runtime_error("SHA-256");
    constexpr char digits[]="0123456789abcdef";
    for(auto b:hash)
        if(*expected++!=digits[b>>4] || *expected++!=digits[b&15])
            throw std::runtime_error("model mismatch");
    return Ort::Session(env,bytes.data(),bytes.size(),options);
}

// Kept independent of the scene and gesture implementation. No trailing padding on the wire.
struct Packet {
    std::uint64_t stamp;
    float score,aspect,points[63],secondScore{},secondPoints[63]{};
    bool paired=false;

    void send() const {
        static_assert(offsetof(Packet,secondScore)==268 && offsetof(Packet,paired)==524);
        const DWORD size=paired?524:268;
        DWORD count=0;
        if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),this,size,&count,nullptr) || count!=size)
            throw std::runtime_error("output pipe");
    }
};

class Detector {
    Ort::Session palm,hand;
    Ort::MemoryInfo memory=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault);
    std::vector<float> rgb=std::vector<float>(224*224*3);
    Tracker tracker,second;
    PairSearch search;
    int width=0,height=0;

    std::vector<Ort::Value> run(Ort::Session& session,int side,size_t count) {
        const int64_t shape[]={1,side,side,3};
        auto input=Ort::Value::CreateTensor<float>(memory,rgb.data(),side*side*3,shape,4);
        const char* inputs[]={"input_1"};
        const char* outputs[]={"Identity","Identity_1","Identity_2"};
        return session.Run(Ort::RunOptions{nullptr},inputs,&input,1,outputs,count);
    }

public:
    bool paired=false;
    Detector(const Ort::Env& env,const Ort::SessionOptions& options)
        : palm(load(env,options,"palm_detection_mediapipe_2023feb.onnx",
                    "78ff51c38496b7fc8b8ebdb6cc8c1abb02fa6c38427c6848254cdaba57fcce7c")),
          hand(load(env,options,"handpose_estimation_mediapipe_2023feb.onnx",
                    "db0898ae717b76b075d9bf563af315b29562e11f8df5027a1ef07b02bef6d81c")) {}

    bool reusesCrop(const Frame& frame) const {
        return width==frame.width && height==frame.height && tracker.tracking();
    }

    Packet detect(const Frame& frame) {
        const auto* bgr=frame.bgr.data();
        if(width!=frame.width || height!=frame.height) {
            tracker=second={};
            search={};
            width=frame.width;
            height=frame.height;
        }
        Packet packet{frame.stamp,0,float(width)/height,{}};
        packet.paired=paired;
        if(!tracker.tracking() || (paired && !second.tracking() && search.due(frame.stamp))) {
            search.searched(frame.stamp);
            Tracker first,other;
            first.preparePalm(bgr,width,height,rgb.data());
            auto out=run(palm,192,2);
            first.locate(out[0].GetTensorData<float>(),out[1].GetTensorData<float>(),
                         paired?&other:nullptr);
            if(!tracker.tracking() || other.tracking()) {
                tracker=first;
                second=other;
            }
        }
        auto predict=[&](Tracker& crop,float& score,float* points) {
            if(!crop.tracking()) return;
            crop.prepareHand(bgr,width,height,rgb.data());
            auto out=run(hand,224,3);
            crop.finish(out[0].GetTensorData<float>(),*out[1].GetTensorData<float>(),
                        *out[2].GetTensorData<float>(),score,points);
        };
        predict(tracker,packet.score,packet.points);
        if(second.tracking()) {
            if(packet.score) predict(second,packet.secondScore,packet.secondPoints);
            else {
                tracker=second;
                second={};
                predict(tracker,packet.score,packet.points);
            }
        }
        if(packet.secondScore) search.paired(frame.stamp);
        return packet;
    }
};

// Replay only. Keep durations by path, never frames, landmarks or a trace.
struct Benchmark {
    using Clock=std::chrono::steady_clock;
    static constexpr unsigned limit=100000;
    unsigned warmup=0,seen=0;
    std::vector<double> acquire,track,lost,miss;
    std::uint64_t startCpu=0;
    Clock::time_point start;

    static std::uint64_t cpu() {
        FILETIME created,exited,kernel,user;
        if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))
            throw std::runtime_error("process time");
        auto ticks=[](FILETIME t) { return (std::uint64_t(t.dwHighDateTime)<<32)+t.dwLowDateTime; };
        return ticks(kernel)+ticks(user);
    }

    Packet sample(Detector& model,const Frame& frame) {
        if(seen>=limit) throw std::runtime_error("benchmark limit");
        ++seen;
        if(seen<=warmup) return model.detect(frame);
        if(seen==warmup+1) {
            startCpu=cpu();
            start=Clock::now();
        }
        bool reuse=model.reusesCrop(frame);
        auto begin=Clock::now();
        auto packet=model.detect(frame);
        std::chrono::duration<double,std::milli> elapsed=Clock::now()-begin;
        auto& samples=reuse ? (packet.score ? track : lost) : (packet.score ? acquire : miss);
        samples.push_back(elapsed.count());
        return packet;
    }

    static void phase(const char* name,std::vector<double>& values) {
        if(values.empty()) return;
        std::sort(values.begin(),values.end());
        auto rank=[&](size_t p) { return values[(values.size()*p-1)/100]; };
        std::fprintf(stderr,",\"%s\":{\"n\":%u,\"p50_ms\":%.6f,\"p95_ms\":%.6f,\"p99_ms\":%.6f}",
                     name,unsigned(values.size()),rank(50),rank(95),rank(99));
    }

    int report() {
        if(seen<=warmup) return 1;
        // Whole process, from first measured detect through EOF (includes pipe overhead).
        std::chrono::duration<double,std::milli> wall=Clock::now()-start;
        double cpuMs=double(cpu()-startCpu)/10000;
        PROCESS_MEMORY_COUNTERS memory{};
        if(!GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory))) return 1;
        std::fprintf(stderr,"{\"warmup_frames\":%u,\"frames\":%u,\"wall_ms\":%.3f,\"cpu_ms\":%.3f,"
                     "\"working_set_bytes\":%llu,\"peak_working_set_bytes\":%llu",
                     warmup,seen-warmup,wall.count(),cpuMs,
                     static_cast<unsigned long long>(memory.WorkingSetSize),
                     static_cast<unsigned long long>(memory.PeakWorkingSetSize));
        phase("acquire",acquire);
        phase("track",track);
        phase("lost",lost);
        phase("miss",miss);
        return std::fputs("}\n",stderr)<0?1:0;
    }
};

// Test input only. Use binary reads, including on Windows pipes.
int replay(Detector& model,Benchmark* benchmark) {
    std::uint64_t stamp=10000;
    for(;;) {
        std::uint32_t size[2];
        if(!std::cin.read(reinterpret_cast<char*>(size),sizeof(size))) {
            if(!std::cin.eof() || std::cin.gcount()) return 1;
            return benchmark?benchmark->report():0;
        }
        if(!size[0] || !size[1] || size[0]>4096 || size[1]>4096) return 1;
        Frame frame{stamp,int(size[0]),int(size[1]),std::vector<BYTE>(size[0]*size[1]*3)};
        if(!std::cin.read(reinterpret_cast<char*>(frame.bgr.data()),frame.bgr.size())) return 1;
        (benchmark?benchmark->sample(model,frame):model.detect(frame)).send();
        stamp+=67;
    }
}
} // namespace

int main(int argc,char** argv) try {
    const bool paired=argc==3 && std::string(argv[2])=="--pair";
    if(paired) --argc;
    if(argc!=2 && argc!=4) return 1;
    const std::string mode=argv[1];
    if(argc==4 && (mode!="--replay" || std::string(argv[2])!="--benchmark")) return 1;
    if(mode!="--check" && mode!="--replay" && (mode.empty() || mode.size()>6 || mode.find_first_not_of("0123456789")!=std::string::npos))
        return 1;
    if(Ort::GetVersionString()!="1.24.4") return 2;
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR,"PawCloser");
    env.DisableTelemetryEvents();
    Ort::SessionOptions options;
    char threads[2]{};
    DWORD n=GetEnvironmentVariableA("PAWCLOSER_VISION_THREADS",threads,2);
    if(n && (n!=1 || (threads[0]!='1' && threads[0]!='2'))) return 1;
    // One thread cannot track two hands within a 30 FPS frame.
    options.SetIntraOpNumThreads(n?threads[0]-'0':2);
    options.SetGraphOptimizationLevel(ORT_ENABLE_EXTENDED);
    options.AddConfigEntry("session.intra_op.allow_spinning","0");
    options.AddConfigEntry("session.inter_op.allow_spinning","0");
    Detector model(env,options);
    model.paired=paired;
    if(mode=="--check") {
        auto packet=model.detect({GetTickCount64(),640,480,std::vector<BYTE>(640*480*3)});
        packet.send();
        return packet.score!=0;
    }
    if(mode=="--replay") {
        if(_setmode(_fileno(stdin),_O_BINARY)==-1) return 1;
        if(argc==2) return replay(model,nullptr);
        Benchmark benchmark;
        const std::string count=argv[3];
        auto end=count.data()+count.size();
        auto result=std::from_chars(count.data(),end,benchmark.warmup);
        if(result.ec!=std::errc{} || result.ptr!=end || benchmark.warmup>=Benchmark::limit) return 1;
        return replay(model,&benchmark);
    }
    Capture capture(unsigned(std::stoi(mode)));
    Sampling sampling;
    std::uint64_t due=0;
    for(;;) {
        auto packet=model.detect(capture.next(due));
        packet.send();
        due=sampling.next(packet.stamp,packet.score!=0);
    }
} catch(...) {
    std::fputs("Vision worker failed. Check the local models, runtime and device.\n",stderr);
    return 2;
}
