#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/npr/renderer.hpp"
#include <stdexcept>

using namespace paw::npr;
static void check(HRESULT hr) { if(FAILED(hr)) throw hr; }
static void verify(ID3D11Device* device,ID3D11DeviceContext* context,UINT size,UINT samples) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width=size*4; d.Height=size*34/10;
    d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    d.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> surface,copy;
    check(device->CreateTexture2D(&d,nullptr,&surface));
    Renderer renderer(device,surface.Get(),samples);
    d.Usage=D3D11_USAGE_STAGING; d.BindFlags=0;
    d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check(device->CreateTexture2D(&d,nullptr,&copy));
    std::printf("width %u, requested %u, actual %u samples\n",d.Width,samples,renderer.sampleCount());
    for(int step=0;step<8;step++){
        renderer.draw(View(step*pi/4));
        context->CopyResource(copy.Get(),surface.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        unsigned solid=0,partial=0,gold[2]{},paws[2]{};
        bool valid=true;
        for(UINT y=0;y<d.Height;y++){
            auto row=static_cast<unsigned char*>(data.pData)+data.RowPitch*y;
            for(UINT x=0;x<d.Width;x++){
                auto p=row+4*x;
                if(p[0]>p[3] || p[1]>p[3] || p[2]>p[3]) valid=false;
                if(x==0 || y==0 || x+1==d.Width || y+1==d.Height) valid&=p[3]==0;
                if(!p[3]) continue;
                if(p[3]<255){++partial;continue;}
                ++solid;
                int side=x>=d.Width/2;
                if(p[2]>192 && p[1]>112 && p[0]<110 && y<d.Height*2/3) ++gold[side];
                if(y>d.Height*4/5 && p[2]>195 && p[1]>165 && p[0]>138) ++paws[side];
            }
        }
        context->Unmap(copy.Get(),0);
        valid&=solid>d.Width*d.Height/6 && solid<d.Width*d.Height*3/4;
        if(renderer.sampleCount()>1) valid&=partial>0;
        if(step==0) valid&=gold[0]>30 && gold[1]>30 && paws[0]>80 && paws[1]>80;
        if(step==4) valid&=gold[0]+gold[1]==0;
        if(!valid) {
            std::fprintf(stderr,"step %d: solid %u partial %u gold %u/%u paws %u/%u\n",
                         step,solid,partial,gold[0],gold[1],paws[0],paws[1]);
            throw std::runtime_error("NPR pixel check failed");
        }
    }
}
int main() {
    try {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
        for(UINT size:{40u,100u,140u})
            for(UINT samples:{1u,2u,4u}) verify(device.Get(),context.Get(),size,samples);
        return 0;
    } catch(HRESULT hr) {
        std::fprintf(stderr,"D3D11 0x%08X\n",unsigned(hr));
    } catch(const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
    }
    return 1;
}
