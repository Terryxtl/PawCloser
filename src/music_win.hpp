#pragma once
#include "beat.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <windows.h>
#include <wrl/client.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace paw {
// Reads back what the default speakers are playing. Samples stay on this
// thread, pass through one short window and are gone. Only Music comes out.
class MusicCapture {
    template<class T> using ComPtr=Microsoft::WRL::ComPtr<T>;
    struct Memory {void* p=nullptr;~Memory(){CoTaskMemFree(p);}};
    std::thread worker;
    HANDLE wake=nullptr;
    std::mutex guard;
    Music latest;
    double stamp=0; // seconds on the performance counter at the newest sample
    std::atomic<bool> missing{false};
    std::atomic<unsigned> packets{0};

    static double clock() {
        LARGE_INTEGER now,rate;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&rate);
        return double(now.QuadPart)/double(rate.QuadPart);
    }
    void publish(const Music& m,double at) {
        std::lock_guard<std::mutex> lock(guard);
        latest=m;stamp=at;
    }
    static std::wstring identity(IMMDevice* device) {
        Memory id;
        LPWSTR text=nullptr;
        if(FAILED(device->GetId(&text))) return {};
        id.p=text;
        return text;
    }
    // One endpoint until it disappears, is replaced as the default or stop().
    // Returns false when there was nothing to open.
    bool listen(IMMDeviceEnumerator* devices) {
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioCaptureClient> capture;
        if(FAILED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))) return false;
        const auto id=identity(device.Get());
        if(FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,
                                   reinterpret_cast<void**>(client.GetAddressOf())))) return false;
        WAVEFORMATEX* format=nullptr;
        if(FAILED(client->GetMixFormat(&format))) return false;
        Memory owner{format};
        Sample kind=sampleKind(*format);
        const unsigned channels=format->nChannels,stride=format->nBlockAlign;
        const double rate=format->nSamplesPerSec;
        constexpr REFERENCE_TIME quarter=2500000;
        if(kind==Sample::Unknown || !channels || !stride || rate<8000 ||
           FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,quarter,0,format,nullptr)) ||
           FAILED(client->GetService(__uuidof(IAudioCaptureClient),reinterpret_cast<void**>(capture.GetAddressOf()))) ||
           FAILED(client->Start())) return false;
        missing=false;
        BeatTracker tracker(rate);
        std::vector<float> mono;
        const std::vector<float> rest(size_t(rate/50));
        double heard=clock(),checked=heard;
        // Poll twice per packet. Loopback raises no event while nothing plays.
        while(WaitForSingleObject(wake,12)==WAIT_TIMEOUT) {
            bool any=false;
            double newest=0;
            for(;;) {
                BYTE* data=nullptr;
                UINT32 frames=0;
                DWORD flags=0;
                UINT64 when=0;
                HRESULT hr=capture->GetBuffer(&data,&frames,&flags,nullptr,&when);
                if(hr==AUDCLNT_S_BUFFER_EMPTY) break;
                if(FAILED(hr)) {client->Stop();return true;}
                mono.assign(frames,0);
                if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT)) downmix(data,frames,channels,stride,kind,mono);
                newest=flags&AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR?clock():when*1e-7+frames/rate;
                hr=capture->ReleaseBuffer(frames);
                tracker.push(mono.data(),mono.size());
                ++packets;
                any=true;
                if(FAILED(hr)) {client->Stop();return true;}
            }
            double now=clock();
            if(any) {heard=now;publish(tracker.music(),newest-tracker.pending());}
            else if(now-heard>.06) {
                // The mixer goes quiet by sending nothing at all.
                tracker.push(rest.data(),rest.size());
                heard+=.02;
                publish(tracker.music(),now);
            }
            if(now-checked>1) {
                checked=now;
                ComPtr<IMMDevice> current;
                if(FAILED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&current)) ||
                   identity(current.Get())!=id) break;
            }
        }
        client->Stop();
        // Do not keep the last buffer of someone's audio in the heap.
        if(!mono.empty()) SecureZeroMemory(mono.data(),mono.capacity()*sizeof(float));
        return true;
    }
    void run() {
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) {missing=true;return;}
        {
            ComPtr<IMMDeviceEnumerator> devices;
            if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices)))) missing=true;
            else while(WaitForSingleObject(wake,0)==WAIT_TIMEOUT) {
                bool opened=listen(devices.Get());
                publish({},clock());
                missing=!opened;
                // A device that vanished takes a moment to be replaced.
                if(WaitForSingleObject(wake,opened?150:1000)!=WAIT_TIMEOUT) break;
            }
        }
        CoUninitialize();
    }
public:
    enum class Sample { Unknown, Float32, Int16, Int24, Int32 };
    static Sample sampleKind(const WAVEFORMATEX& f) {
        unsigned tag=f.wFormatTag;
        if(tag==WAVE_FORMAT_EXTENSIBLE && f.cbSize>=22)
            tag=reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(f).SubFormat.Data1;
        if(!f.nChannels || f.nBlockAlign!=f.nChannels*(f.wBitsPerSample/8)) return Sample::Unknown;
        if(tag==3 && f.wBitsPerSample==32) return Sample::Float32;
        if(tag!=1) return Sample::Unknown;
        return f.wBitsPerSample==16?Sample::Int16:f.wBitsPerSample==24?Sample::Int24:
               f.wBitsPerSample==32?Sample::Int32:Sample::Unknown;
    }
    // Front left and right carry the music on every speaker layout.
    static void downmix(const BYTE* data,size_t frames,unsigned channels,unsigned stride,Sample kind,std::vector<float>& mono) {
        const unsigned used=std::min(2u,channels),bytes=stride/channels;
        for(size_t i=0;i<frames;i++) {
            float sum=0;
            for(unsigned c=0;c<used;c++) {
                const BYTE* p=data+i*stride+c*bytes;
                if(kind==Sample::Float32) {float v;memcpy(&v,p,4);sum+=v;}
                else if(kind==Sample::Int16) {int16_t v;memcpy(&v,p,2);sum+=v/32768.f;}
                else if(kind==Sample::Int24) sum+=float(int32_t(uint32_t(p[0])<<8|uint32_t(p[1])<<16|uint32_t(p[2])<<24)/2147483648.);
                else {int32_t v;memcpy(&v,p,4);sum+=float(v/2147483648.);}
            }
            mono[i]=sum/float(used);
        }
    }
    MusicCapture()=default;
    MusicCapture(const MusicCapture&)=delete;
    MusicCapture& operator=(const MusicCapture&)=delete;
    ~MusicCapture() {stop();}
    bool active() const {return worker.joinable();}
    bool unavailable() const {return active() && missing;}
    unsigned received() const {return packets;}
    bool start() {
        if(active()) return true;
        wake=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(!wake) return false;
        missing=false;packets=0;
        latest={};stamp=0;
        try {worker=std::thread([this]{run();});}
        catch(const std::system_error&) {CloseHandle(wake);wake=nullptr;return false;}
        return true;
    }
    void stop() {
        if(!active()) return;
        SetEvent(wake);
        worker.join();
        CloseHandle(wake);
        wake=nullptr;
        latest={};
    }
    // Move the newest reading forward to this moment.
    Music poll() {
        std::lock_guard<std::mutex> lock(guard);
        Music m=latest;
        double age=std::clamp(clock()-stamp,-.1,.5);
        m.phase+=age/m.period;
        return m;
    }
};
} // namespace paw
