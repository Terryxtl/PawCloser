#pragma once
#include "adapters.hpp"
#include "npr/renderer.hpp"
#include "text.hpp"
#include <d2d1_1.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dcomp.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <memory>
#include <string>

namespace paw {
using Microsoft::WRL::ComPtr;
inline void check(HRESULT hr) {
    if(FAILED(hr)) throw hr;
}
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
    static constexpr auto format=DXGI_FORMAT_B8G8R8A8_UNORM;
    ComPtr<ID3D11Device> device;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<IDCompositionDevice> composition;
    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual> visual;
    std::unique_ptr<npr::Renderer> model;
    // The cat's own picture during a visit to the taskbar.
    struct Outing {
        HWND window=nullptr;
        ComPtr<IDXGISwapChain2> swap;
        ComPtr<ID3D11Texture2D> buffer;
        ComPtr<IDCompositionTarget> target;
        ComPtr<IDCompositionVisual> frame,visual;
        int cut=-1;
    } outing;
    ComPtr<IDXGISwapChain1> surface(IDXGIFactory2* dxgi,UINT w,UINT h) {
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width=w; desc.Height=h; desc.Format=format;
        desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount=2;
        desc.Scaling=DXGI_SCALING_STRETCH;
        desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
        ComPtr<IDXGISwapChain1> made;
        check(dxgi->CreateSwapChainForComposition(device.Get(),&desc,nullptr,&made));
        return made;
    }
    void openOuting(HWND window) {
        DXGI_SWAP_CHAIN_DESC1 desc{};
        check(swap->GetDesc1(&desc));
        ComPtr<IDXGIFactory2> dxgi;
        check(swap->GetParent(IID_PPV_ARGS(&dxgi)));
        Outing next;
        next.window=window;
        check(surface(dxgi.Get(),desc.Width,desc.Height).As(&next.swap));
        check(next.swap->GetBuffer(0,IID_PPV_ARGS(&next.buffer)));
        check(composition->CreateTargetForHwnd(window,TRUE,&next.target));
        check(composition->CreateVisual(&next.frame));
        check(composition->CreateVisual(&next.visual));
        check(next.visual->SetContent(next.swap.Get()));
        check(next.frame->AddVisual(next.visual.Get(),FALSE,nullptr));
        check(next.target->SetRoot(next.frame.Get()));
        outing=std::move(next);
    }
public:
    Adapter selected{};
    bool green=false;
    std::wstring description;
    void open(HWND window,IDXGIFactory2* dxgi,IDXGIAdapter1* adapter,UINT w,UINT h,const Board& keys) {
        check(D3D11CreateDevice(adapter,D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,nullptr));
        ComPtr<IDXGIDevice> surfaceDevice;
        check(device.As(&surfaceDevice));
        swap=surface(dxgi,w,h);
        check(DCompositionCreateDevice(surfaceDevice.Get(),IID_PPV_ARGS(&composition)));
        check(composition->CreateTargetForHwnd(window,TRUE,&target));
        check(composition->CreateVisual(&visual));
        check(visual->SetContent(swap.Get()));
        check(target->SetRoot(visual.Get()));
        ComPtr<ID3D11Texture2D> backBuffer;
        check(swap->GetBuffer(0,IID_PPV_ARGS(&backBuffer)));
        model=std::make_unique<npr::Renderer>(device.Get(),backBuffer.Get(),4,keys);
        description+=L" · 3D "+std::to_wstring(model->sampleCount())+L"×";
        check(composition->Commit());
    }
    // Take on another size without a new device, which would blank the window
    // while it compiles its shaders.
    void resize(UINT w,UINT h) {
        // The swap chains refuse while anything still refers to their buffers.
        outing.buffer.Reset();
        model->detach();
        check(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0));
        ComPtr<ID3D11Texture2D> buffer;
        check(swap->GetBuffer(0,IID_PPV_ARGS(&buffer)));
        model->attach(buffer.Get());
        if(outing.swap) {
            check(outing.swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0));
            check(outing.swap->GetBuffer(0,IID_PPV_ARGS(&outing.buffer)));
        }
    }
    void present(float angle,const npr::Posture& posture,
                 const npr::Scene* desk=nullptr,int cat=0,const npr::Shot& shot={}) {
        model->green=green;
        if(desk) model->draw(angle,*desk,shot);
        else model->draw(npr::View(angle),posture,cat);
        check(swap->Present(1,0));
    }
    npr::Extent extent() const { return model->extent(); }
    // Draw the cat's own picture at a point of `window`. Rows from `cut` down
    // stay empty. The swap chain carries the offset, which then reaches the
    // screen with its picture. A commit may land one frame before or after it.
    void presentOuting(HWND window,float angle,const npr::Scene& scene,const npr::Shot& shot,int x,int y,int cut) {
        if(outing.window!=window) openOuting(window);
        model->green=green;
        model->draw(angle,scene,shot,outing.buffer.Get());
        const DXGI_MATRIX_3X2_F at{1,0,0,1,float(x),float(y)};
        check(outing.swap->SetMatrixTransform(&at));
        check(outing.swap->Present(1,0));
        if(cut==outing.cut) return;
        outing.cut=cut;
        // A parent holds the clip, because one on the picture would move along.
        constexpr float open=1<<20;
        check(outing.frame->SetClip(D2D1::RectF(0,0,open,float(cut))));
        check(composition->Commit());
    }
};
inline std::unique_ptr<Graphics> connect(HWND hwnd,Preference pref,bool saver,
                                         std::optional<AdapterId> lost,float angle,const npr::Posture& posture={},
                                         const npr::Scene* desk=nullptr,std::wstring* trace=nullptr,int cat=0,bool green=false,
                                         const npr::Shot& shot={}) {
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
            graphics->green=green;
            graphics->description=device.name+L" ("+architecture(a.type)+L")";
            if(lost) graphics->description+=std::wstring(L" · ")+tr(a.id==*lost?Text::GpuRestored:Text::GpuSwitched);
            else if(fallback) graphics->description+=std::wstring(L" · ")+tr(Text::GpuFallback);
            else if(pref!=Preference::System && a.type!=GPU::Unknown && a.type!=target)
                graphics->description+=std::wstring(L" · ")+tr(Text::GpuMissing);
            graphics->open(hwnd,factory.Get(),device.gpu.Get(),r.right,r.bottom,
                           desk?*desk->bench.board:Board::compact());
            stage=L"present";
            graphics->present(angle,posture,desk,cat,shot);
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
