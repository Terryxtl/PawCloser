#pragma once
#include "adapters.hpp"
#include "desk.hpp"
#include "npr/renderer.hpp"
#include "d2d_canvas.hpp"
#include <d3d11.h>
#include <d3d12.h>
#include <dcomp.h>
#include <dxgi1_6.h>
#include <memory>
#include <string>
#include <cwchar>

namespace paw {
// A D3D12 architecture query is optional. Rendering only requires D3D11.
// Preserve DXGI preference order for drivers with no reliable UMA information.
inline GPU classify(IDXGIAdapter1* adapter) {
    ComPtr<ID3D12Device> probe;
    D3D12_FEATURE_DATA_ARCHITECTURE info{};
    if(FAILED(D3D12CreateDevice(adapter,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&probe))) ||
       FAILED(probe->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE,&info,sizeof(info))))
        return GPU::Unknown;
    return info.UMA?GPU::Integrated:GPU::Discrete;
}
class Graphics {
    ComPtr<ID3D11Device> device;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<IDCompositionDevice> composition;
    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual> visual;
    ComPtr<ID2D1Factory1> factory;
    ComPtr<ID2D1Device> d2d;
    ComPtr<ID2D1DeviceContext> dc;
    ComPtr<ID2D1Bitmap1> bitmap;
    std::unique_ptr<D2DCanvas> canvas;
    std::unique_ptr<npr::Renderer> model;
    double scale=1;
public:
    Adapter selected{};
    std::wstring description;
    void open(HWND window,IDXGIFactory2* dxgi,IDXGIAdapter1* adapter,UINT w,UINT h,bool preview) {
        check(D3D11CreateDevice(adapter,D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,nullptr));
        ComPtr<IDXGIDevice> surfaceDevice;
        check(device.As(&surfaceDevice));
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width=w; desc.Height=h; desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount=2;
        desc.Scaling=DXGI_SCALING_STRETCH;
        desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
        check(dxgi->CreateSwapChainForComposition(device.Get(),&desc,nullptr,&swap));
        check(DCompositionCreateDevice(surfaceDevice.Get(),IID_PPV_ARGS(&composition)));
        check(composition->CreateTargetForHwnd(window,TRUE,&target));
        check(composition->CreateVisual(&visual));
        check(visual->SetContent(swap.Get()));
        check(target->SetRoot(visual.Get()));
        if(preview) {
            ComPtr<ID3D11Texture2D> backBuffer;
            check(swap->GetBuffer(0,IID_PPV_ARGS(&backBuffer)));
            model=std::make_unique<npr::Renderer>(device.Get(),backBuffer.Get());
            description+=L" · 3D "+std::to_wstring(model->sampleCount())+L"×";
            check(composition->Commit());
            return;
        }
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        check(factory->CreateDevice(surfaceDevice.Get(),&d2d));
        check(d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&dc));
        ComPtr<IDXGISurface> surface;
        check(swap->GetBuffer(0,IID_PPV_ARGS(&surface)));
        auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                    D2D1::PixelFormat(desc.Format,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        check(dc->CreateBitmapFromDxgiSurface(surface.Get(),&props,&bitmap));
        dc->SetTarget(bitmap.Get());
        canvas=std::make_unique<D2DCanvas>(dc.Get(),factory.Get());
        scale=w/400.;
        check(composition->Commit());
    }
    void present(const Pose& pose,float angle,const npr::Posture& posture,
                 const npr::Scene* desk=nullptr) {
        if(model) {
            if(desk) model->draw(angle,*desk);
            else model->draw(npr::View(angle),posture);
            check(swap->Present(1,0));
            return;
        }
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0u,0.f));
        auto g=canvas->group({},0,scale,scale);
        scene(*canvas,pose);
        check(dc->EndDraw());
        check(swap->Present(1,0));
    }
};
inline std::unique_ptr<Graphics> connect(HWND hwnd,Preference pref,bool saver,
                                         std::optional<AdapterId> lost,const Pose& pose,
                                         bool preview,float angle,const npr::Posture& posture={},
                                         const npr::Scene* desk=nullptr,std::wstring* trace=nullptr) {
    ComPtr<IDXGIFactory2> factory;
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIFactory6> modern;
    factory.As(&modern);
    SYSTEM_POWER_STATUS power{};
    bool battery=GetSystemPowerStatus(&power) && power.ACLineStatus==0;
    auto target=preferredGPU(pref,saver,battery);
    auto mode=target==GPU::Integrated?DXGI_GPU_PREFERENCE_MINIMUM_POWER:DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE;
    struct Device { ComPtr<IDXGIAdapter1> gpu; std::wstring name; };
    std::vector<Device> devices;
    std::vector<Adapter> candidates;
    HRESULT error=DXGI_ERROR_UNSUPPORTED;
    auto code=[](HRESULT hr) {
        wchar_t value[16]{};
        swprintf_s(value,L"0x%08X",unsigned(hr));
        return std::wstring(value);
    };
    bool byPreference=modern && pref!=Preference::System;
    for(UINT i=0;;) {
        ComPtr<IDXGIAdapter1> gpu;
        HRESULT hr=byPreference?modern->EnumAdapterByGpuPreference(i,mode,IID_PPV_ARGS(&gpu)):
                                factory->EnumAdapters1(i,&gpu);
        if(hr==DXGI_ERROR_NOT_FOUND) break;
        if(FAILED(hr) && byPreference) {
            // Keep hardware available on drivers that reject preference enumeration.
            if(trace) *trace+=L"enum_fallback\t"+code(hr)+L"\r\n";
            byPreference=false;
            devices.clear(); candidates.clear();
            i=0;
            continue;
        }
        check(hr);
        DXGI_ADAPTER_DESC1 desc{};
        hr=gpu->GetDesc1(&desc);
        ++i;
        if(FAILED(hr)) {
            if(trace) *trace+=L"descriptor_failed\t"+std::to_wstring(i-1)+L"\t"+code(hr)+L"\r\n";
            error=hr;
            continue;
        }
        if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) continue;
        const auto id=(AdapterId(unsigned(desc.AdapterLuid.HighPart))<<32)|desc.AdapterLuid.LowPart;
        candidates.push_back({unsigned(devices.size()),classify(gpu.Get()),false,id});
        devices.push_back({gpu,desc.Description});
    }
    if(trace) {
        for(auto a:candidates)
            *trace+=L"adapter\t"+adapterKey(a.id)+L"\t"+devices[a.index].name+L"\t"+architecture(a.type)+L"\r\n";
    }
    RECT r{};
    GetClientRect(hwnd,&r);
    bool fallback=false;
    for(auto a:order(candidates,pref,saver,battery,lost)) {
        const auto& device=devices[a.index];
        if(trace) *trace+=L"try\t"+adapterKey(a.id)+L"\t"+device.name+L"\t"+architecture(a.type);
        const wchar_t* stage=L"open";
        try {
            auto graphics=std::make_unique<Graphics>();
            graphics->selected=a;
            graphics->description=device.name+L" ("+architecture(a.type)+L")";
            if(lost) graphics->description+=a.id==*lost?L" · 原设备恢复":L" · 切换设备恢复";
            else if(fallback) graphics->description+=L" · 建卡或呈现失败后回退";
            else if(pref!=Preference::System && a.type!=GPU::Unknown && a.type!=target)
                graphics->description+=L" · 未发现首选类型";
            graphics->open(hwnd,factory.Get(),device.gpu.Get(),r.right,r.bottom,preview);
            stage=L"present";
            graphics->present(pose,angle,posture,desk);
            if(trace) *trace+=L"\tok\r\n";
            return graphics;
        } catch(HRESULT hr) {
            if(trace) *trace+=L"\t"+code(hr)+L"\t"+stage+L"\r\n";
            error=hr; fallback=true;
        }
    }
    throw error;
}
} // namespace paw
