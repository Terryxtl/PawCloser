#pragma once
#include "adapters.hpp"
#include "desk.hpp"
#include "npr/renderer.hpp"
#include "text.hpp"
#include "d2d_canvas.hpp"
#include <d3d11.h>
#include <d3d12.h>
#include <dcomp.h>
#include <dwrite.h>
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
    static constexpr auto format=DXGI_FORMAT_B8G8R8A8_UNORM;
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
    ComPtr<IDWriteTextFormat> label;
    ComPtr<ID2D1SolidColorBrush> ink;
    double scale=1;
    npr::Extent badges;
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
    void openCanvas() {
        ComPtr<IDXGIDevice> surfaceDevice;
        check(device.As(&surfaceDevice));
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        check(factory->CreateDevice(surfaceDevice.Get(),&d2d));
        check(d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&dc));
        ComPtr<IDXGISurface> surface;
        check(swap->GetBuffer(0,IID_PPV_ARGS(&surface)));
        auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                    D2D1::PixelFormat(format,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        check(dc->CreateBitmapFromDxgiSurface(surface.Get(),&props,&bitmap));
        dc->SetTarget(bitmap.Get());
    }
    void drawLabels(const npr::Bench& bench) {
        badges={};
        if(!bench.press[0].legend && !bench.press[1].legend) return;
        if(!label) {
            openCanvas();
            ComPtr<IDWriteFactory> fonts;
            check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown**>(fonts.GetAddressOf())));
            check(fonts->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
                  DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,16,L"",&label));
            check(label->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER));
            check(label->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
            check(dc->CreateSolidColorBrush(D2D1::ColorF(0u),&ink));
            dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        }
        dc->BeginDraw();
        float zoom=std::max(.70f,float(scale));
        dc->SetTransform(D2D1::Matrix3x2F::Scale(zoom,zoom));
        for(int i=0;i<2;i++) {
            auto text=bench.press[i].legend;
            if(!text) continue;
            float x=(i?293.f:107.f)*float(scale)/zoom,y=238*float(scale)/zoom;
            const float wide=46*zoom/float(scale);
            badges.add((i?293.f:107.f)-wide,(i?293.f:107.f)+wide);
            auto box=D2D1::RectF(x-46,y-14,x+46,y+14);
            ink->SetColor(D2D1::ColorF(0x51372e,.95f));
            dc->FillRoundedRectangle(D2D1::RoundedRect(box,13,13),ink.Get());
            ink->SetColor(D2D1::ColorF(0xffe1ad));
            dc->DrawText(text,UINT32(std::wcslen(text)),label.Get(),box,ink.Get());
        }
        check(dc->EndDraw());
    }
public:
    Adapter selected{};
    bool green=false;
    std::wstring description;
    void open(HWND window,IDXGIFactory2* dxgi,IDXGIAdapter1* adapter,UINT w,UINT h,bool preview,
              const Board& keys=Board::compact()) {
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
        if(preview) {
            ComPtr<ID3D11Texture2D> backBuffer;
            check(swap->GetBuffer(0,IID_PPV_ARGS(&backBuffer)));
            model=std::make_unique<npr::Renderer>(device.Get(),backBuffer.Get(),4,keys);
            description+=L" · 3D "+std::to_wstring(model->sampleCount())+L"×";
        } else {
            openCanvas();
            canvas=std::make_unique<D2DCanvas>(dc.Get(),factory.Get());
        }
        scale=w/400.;
        check(composition->Commit());
    }
    void present(const Pose& pose,float angle,const npr::Posture& posture,
                 const npr::Scene* desk=nullptr,int cat=0,const npr::Shot& shot={}) {
        if(model) {
            model->green=green;
            if(desk) {
                model->draw(angle,*desk,shot);
                drawLabels(desk->bench);
            } else model->draw(npr::View(angle),posture,cat);
            check(swap->Present(1,0));
            return;
        }
        dc->BeginDraw();
        dc->Clear(green?D2D1::ColorF(0x00ff00):D2D1::ColorF(0u,0.f));
        auto g=canvas->group({},0,scale,scale);
        scene(*canvas,pose);
        check(dc->EndDraw());
        check(swap->Present(1,0));
    }
    bool threeD() const {return model!=nullptr;}
    // Columns used by the desk and its key names.
    npr::Extent extent() const {
        auto e=model?model->extent():npr::Extent::whole();
        if(badges.left<badges.right) e.add(badges.left,badges.right);
        return e;
    }
    // Draw the cat's own picture at a point of `window`. Rows from `cut` down
    // stay empty. The swap chain carries the offset, which then reaches the
    // screen with its picture. A commit may land one frame before or after it.
    void presentOuting(HWND window,float angle,const npr::Scene& scene,const npr::Shot& shot,int x,int y,int cut) {
        if(outing.window!=window) openOuting(window);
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
                                         std::optional<AdapterId> lost,const Pose& pose,
                                         bool preview,float angle,const npr::Posture& posture={},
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
            graphics->open(hwnd,factory.Get(),device.gpu.Get(),r.right,r.bottom,preview,
                           desk?*desk->bench.board:Board::compact());
            stage=L"present";
            graphics->present(pose,angle,posture,desk,cat,shot);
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
