#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../tools/reel.hpp"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <string>
#include "../src/d2d_canvas.hpp"
#include <d3d11.h>
#include <iostream>

// Exercise the native drawing backend even on CI hosts with no physical GPU.
// WARP and readback are test-only. They are never selected by the desktop app.
using namespace paw;
int main(int argc,char** argv){
    const bool record=argc==2 && std::string(argv[1])=="--record";
    if(record && _setmode(_fileno(stdout),_O_BINARY)==-1) return 2;
    try {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
        ComPtr<IDXGIDevice> dxgi;
        check(device.As(&dxgi));
        ComPtr<ID2D1Factory1> factory;
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        ComPtr<ID2D1Device> d2d;
        check(factory->CreateDevice(dxgi.Get(),&d2d));
        ComPtr<ID2D1DeviceContext> dc;
        check(d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&dc));
        D2DCanvas canvas(dc.Get(),factory.Get());
        for(UINT size:{40u,100u,140u,270u}) {
            if((size==270)!=record) continue;
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width=size*4; desc.Height=size*34/10;
            desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
            desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> target,copy;
            check(device->CreateTexture2D(&desc,nullptr,&target));
            desc.Usage=D3D11_USAGE_STAGING; desc.BindFlags=0;
            desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            check(device->CreateTexture2D(&desc,nullptr,&copy));
            ComPtr<IDXGISurface> surface;
            check(target.As(&surface));
            ComPtr<ID2D1Bitmap1> bitmap;
            auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                        D2D1::PixelFormat(desc.Format,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
            check(dc->CreateBitmapFromDxgiSurface(surface.Get(),&props,&bitmap));
            dc->SetTarget(bitmap.Get());
            Motion m;
            m.beckon({-.5,-.4});
            Reel reel;
            for(int frame=record?0:-1;frame<(record?Reel::frames:80);frame++){
                Pose pose;
                if(record) pose=reel.next();
                else if(frame<0) {
                    // A known front view for pixel probes of pupil masks and Esc.
                    pose.head={200,110}; pose.gaze={0,0};
                } else {
                    if(frame==35) m.retreat();
                    pose=m.advance(.1);
                    if(frame>34 ? (frame!=50 && frame!=79) : frame%3!=0) continue;
                }
                dc->BeginDraw();
                if(record) {
                    dc->Clear(D2D1::ColorF(0xe3e5d6u));
                    drawReel(canvas,reel,pose,size*.01);
                } else {
                    auto transform=canvas.group({},0,size*.01,size*.01);
                    dc->Clear(D2D1::ColorF(0u,0.f));
                    scene(canvas,pose);
                }
                check(dc->EndDraw());
                context->CopyResource(copy.Get(),target.Get());
                D3D11_MAPPED_SUBRESOURCE pixels{};
                check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&pixels));
                if(record) {
                    // Stream packed rows. D3D11 staging surfaces may pad the pitch.
                    for(UINT y=0;y<desc.Height;y++) {
                        auto row=static_cast<char*>(pixels.pData)+y*pixels.RowPitch;
                        std::cout.write(row,desc.Width*4);
                    }
                    context->Unmap(copy.Get(),0);
                    if(!std::cout) return 2;
                    continue;
                }
                unsigned solid=0,clear=0,amber=0;
                for(UINT y=0;y<desc.Height;y++){
                    auto row=static_cast<unsigned char*>(pixels.pData)+y*pixels.RowPitch;
                    for(UINT x=0;x<desc.Width;x++) {
                        auto px=row+x*4;
                        if(px[3]==0) clear++;
                        if(px[3]==255) solid++;
                        if(px[2]>209 && px[1]>130 && px[0]<120 && y<desc.Height*3/4) amber++;
                    }
                }
                if(frame<0) {
                    auto pixel=[&](double x,double y) {
                        return static_cast<unsigned char*>(pixels.pData)+
                               UINT(y*size/100)*pixels.RowPitch+UINT(x*size/100)*4;
                    };
                    bool ok=true;
                    for(int side:{-1,1}) {
                        auto pupil=pixel(200+side*29.5,135);
                        auto iris=pixel(200+side*47.,135);
                        ok=ok && pupil[3]==255 && pupil[2]<105 && iris[2]>185 && iris[0]<144;
                    }
                    auto esc=pixel(276,302);
                    auto corner=pixel(124,302);
                    ok=ok && esc[2]>201 && esc[1]<187 && esc[0]<116 && corner[0]>132;
                    // Wheel, ivory shell and the clear gap beside the keyboard.
                    auto wheel=pixel(331,289), ivory=pixel(321,275), gap=pixel(297,303);
                    ok=ok && wheel[2]>wheel[0]+45 && ivory[2]>192 && ivory[1]>163 && gap[3]<32;
                    if(!ok) {
                        std::cerr<<size<<"%: unexpected eye, keyboard or mouse pixels\n";
                        context->Unmap(copy.Get(),0);
                        return 1;
                    }
                }
                context->Unmap(copy.Get(),0);
                unsigned area=desc.Width*desc.Height;
                // Both amber eyes disappear during the rear-view walk and
                // must be visible again once seated at the keyboard.
                bool rear=frame==50;
                bool wrongView=rear ? (pose.away!=1 || amber>area/1600)
                                    : (pose.away!=0 || amber<area/600);
                if(clear<area/5 || solid<area/6 || wrongView){
                    std::cerr<<size<<"% frame "<<frame<<" transparent="<<clear
                             <<" opaque="<<solid<<" amber="<<amber<<"\n";
                    return 1;
                }
            }
            dc->SetTarget(nullptr);
            if(!record) std::cout<<size<<"%: 13 poses and static eye + Esc probes passed\n";
        }
    } catch(HRESULT hr) {
        std::cerr<<"D3D11/D2D failure: "<<std::hex<<unsigned(hr)<<"\n";
        return 1;
    }
}
