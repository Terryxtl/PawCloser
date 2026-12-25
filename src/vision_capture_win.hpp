#pragma once

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace paw::vision {
struct Frame {
    std::uint64_t stamp;
    int width, height;
    std::vector<unsigned char> bgr;
};

namespace capture_detail {
using Microsoft::WRL::ComPtr;

inline void require(bool ok) {
    if (!ok) throw std::runtime_error("Invalid camera stream");
}

inline void check(HRESULT hr) {
    if (FAILED(hr)) throw std::runtime_error("Media Foundation capture failed");
}

// Only for the dedicated vision process. Never wait for inference or DLL teardown.
[[noreturn]] inline void fail() {
    TerminateProcess(GetCurrentProcess(), 17);
    std::terminate();
}

class Latest {
    std::mutex mutex;
    std::condition_variable ready;
    Frame slot{};
public:
    void put(Frame frame) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            std::swap(slot, frame);
        }
        ready.notify_one();
    }
    Frame take(std::uint64_t due) {
        std::unique_lock<std::mutex> lock(mutex);
        ready.wait(lock, [&] { return !slot.bgr.empty() && slot.stamp >= due; });
        return std::exchange(slot, Frame{});
    }
};

inline Frame pack(const BYTE* top, LONG pitch, UINT32 w, UINT32 h, std::uint64_t stamp) {
    const auto stride = pitch < 0 ? -std::int64_t(pitch) : std::int64_t(pitch);
    require(w && h && stride >= 4LL*w && stride*h <= MAXDWORD);
    Frame f{stamp, int(w), int(h), std::vector<BYTE>(size_t(w)*h*3)};
    auto dst = f.bgr.data();
    for (UINT32 y = 0; y < h; ++y) {
        auto src = top + std::int64_t(y)*pitch;
        for (UINT32 x = 0; x < w; ++x, src += 4) {
            *dst++ = src[0];
            *dst++ = src[1];
            *dst++ = src[2];
        }
    }
    return f;
}

inline Frame convert(IMFSample* sample, IMFMediaType* type, std::uint64_t stamp) {
    UINT32 w, h;
    GUID subtype;
    check(type->GetGUID(MF_MT_SUBTYPE, &subtype));
    require(subtype == MFVideoFormat_RGB32);
    check(MFGetAttributeSize(type, MF_MT_FRAME_SIZE, &w, &h));
    require(w && h && w <= LONG_MAX/4 && h <= MAXDWORD/(4*w));
    ComPtr<IMFMediaBuffer> buffer;
    check(sample->ConvertToContiguousBuffer(&buffer));
    ComPtr<IMF2DBuffer> surface;
    BYTE* data;
    LONG pitch;
    if (SUCCEEDED(buffer.As(&surface))) {
        check(surface->Lock2D(&data, &pitch));
        struct Unlock { IMF2DBuffer* p; ~Unlock() { p->Unlock2D(); } } unlock{surface.Get()};
        return pack(data, pitch, w, h, stamp);
    }
    UINT32 raw;
    if (SUCCEEDED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &raw))) pitch = LONG(raw);
    else check(MFGetStrideForBitmapInfoHeader(subtype.Data1, w, &pitch));
    DWORD length;
    check(buffer->Lock(&data, nullptr, &length));
    struct Unlock { IMFMediaBuffer* p; ~Unlock() { p->Unlock(); } } unlock{buffer.Get()};
    const auto offset = (pitch < 0 ? -std::int64_t(pitch) : std::int64_t(pitch))*(h-1);
    require(offset + 4LL*w <= length);
    return pack(pitch < 0 ? data + offset : data, pitch, w, h, stamp);
}

inline ComPtr<IMFSourceReader> openReader(unsigned device) {
    ComPtr<IMFAttributes> attrs;
    check(MFCreateAttributes(&attrs, 1));
    check(attrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                         MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    struct Devices {
        IMFActivate** items{};
        UINT32 count{};
        ~Devices() {
            for (UINT32 i = 0; i < count; ++i) items[i]->Release();
            CoTaskMemFree(items);
        }
    } devices;
    check(MFEnumDeviceSources(attrs.Get(), &devices.items, &devices.count));
    require(device < devices.count);
    ComPtr<IMFMediaSource> source;
    check(devices.items[device]->ActivateObject(IID_PPV_ARGS(source.GetAddressOf())));
    check(attrs->DeleteAllItems());
    check(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE));
    ComPtr<IMFSourceReader> reader;
    // The reader shuts down the source on release.
    check(MFCreateSourceReaderFromMediaSource(source.Get(), attrs.Get(), &reader));
    constexpr DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    for (DWORD i = 0; ; ++i) {
        ComPtr<IMFMediaType> native;
        if (FAILED(reader->GetNativeMediaType(video, i, &native))) break;
        UINT32 w, h, n, d;
        if (SUCCEEDED(MFGetAttributeSize(native.Get(), MF_MT_FRAME_SIZE, &w, &h)) &&
            w == 640 && h == 480 &&
            SUCCEEDED(MFGetAttributeRatio(native.Get(), MF_MT_FRAME_RATE, &n, &d)) &&
            n == 30ULL*d && SUCCEEDED(reader->SetCurrentMediaType(video, nullptr, native.Get())))
            break;
    }
    ComPtr<IMFMediaType> rgb;
    check(MFCreateMediaType(&rgb));
    check(rgb->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
    check(rgb->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32));
    check(reader->SetCurrentMediaType(video, nullptr, rgb.Get()));
    return reader;
}

struct Watch {
    std::atomic<ULONGLONG> deadline{GetTickCount64() + 15000};
    std::atomic<bool> done{false};
    void run() {
        while (!done.load()) {
            if (GetTickCount64() >= deadline.load()) fail();
            Sleep(50);
        }
    }
};
} // namespace capture_detail

class Capture {
    capture_detail::Latest latest;
    capture_detail::Watch watch;
    std::atomic<bool> stopping{false};
    std::thread guard, worker;

    void read(unsigned device) {
        using namespace capture_detail;
        auto reader = openReader(device);
        constexpr DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        ComPtr<IMFMediaType> type;
        check(reader->GetCurrentMediaType(video, &type));
        while (!stopping.load()) {
            DWORD flags;
            ComPtr<IMFSample> sample;
            check(reader->ReadSample(video, 0, nullptr, &flags, nullptr, &sample));
            auto stamp = GetTickCount64();
            if (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) fail();
            if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)
                check(reader->GetCurrentMediaType(video, type.ReleaseAndGetAddressOf()));
            if (!sample) continue;
            latest.put(convert(sample.Get(), type.Get(), stamp));
            watch.deadline = stamp + 3000;
        }
    }

public:
    explicit Capture(unsigned device) : guard([this] { watch.run(); }) {
        try {
            worker = std::thread([this, device] {
                try {
                    capture_detail::check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
                    capture_detail::check(MFStartup(MF_VERSION));
                    read(device);
                    MFShutdown();
                    CoUninitialize();
                } catch (...) { capture_detail::fail(); }
            });
        } catch (...) {
            watch.done = true;
            guard.join();
            throw;
        }
    }
    ~Capture() {
        stopping = true;
        worker.join();
        watch.done = true;
        guard.join();
    }
    Frame next(std::uint64_t due) { return latest.take(due); }
};
} // namespace paw::vision
