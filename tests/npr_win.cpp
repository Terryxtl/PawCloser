#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/npr/renderer.hpp"
#include <stdexcept>
#include "../tools/bench_views.hpp"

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
    Animator animator;
    int frame=0;
    constexpr int times[]={160,205,310,335,555,710};
    Study study;
    int tick=0;
    for(int step=0;step<14+int(std::size(views));step++){
        if(step<8) renderer.draw(View(step*pi/4));
        else if(step>=14) {
            auto shot=views[step-14];
            Scene scene;
            while(tick<shot.frame) {scene=study.advance(1./60); ++tick;}
            renderer.draw(shot.angle,scene);
        } else {
            while(frame<times[step-8]) {animator.advance(1./60);++frame;}
            renderer.draw(View(0),animator.advance(0));
        }
        UINT top=d.Height,eyeRows=0;
        context->CopyResource(copy.Get(),surface.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        unsigned solid=0,partial=0,shadow=0,prop=0,gold[2]{},paws[2]{};
        unsigned grip=0,ledge[2]{},fade=0,irisWidth[2]{};
        bool valid=true;
        for(UINT y=0;y<d.Height;y++){
            auto row=static_cast<unsigned char*>(data.pData)+data.RowPitch*y;
            unsigned run=0;
            for(UINT x=0;x<d.Width;x++){
                auto p=row+4*x;
                if(p[0]>p[3] || p[1]>p[3] || p[2]>p[3]) valid=false;
                if(x==0 || y==0 || x+1==d.Width || y+1==d.Height) valid&=p[3]==0;
                int side=x>=d.Width/2;
                bool amber=p[3]==255 && p[2]>211 && p[1]>138 && p[0]<110 && y<d.Height*(step>=14?7:8)/10;
                // MSAA can produce isolated amber pixels where other colours
                // meet. A visible iris spans adjacent pixels inside one half.
                if(!amber || x==d.Width/2) run=0;
                if(amber) {
                    ++gold[side];eyeRows+=y;
                    irisWidth[side]=std::max(irisWidth[side],++run);
                }
                if(!p[3]) continue;
                if(p[3]<255){
                    if(p[0]+p[1]+p[2]>0) {
                        ++partial;
                        if(x>d.Width*97/100 && y>d.Height*3/4) ++fade;
                    }
                    if(y>d.Height*4/5 && p[0]+p[1]+p[2]==0 && p[3]>4) ++shadow;
                    continue;
                }
                ++solid;
                // Cream deck at rest, blue-grey screen rim after the approach.
                if(y>d.Height*4/5 && x>d.Width*3/8 && x<d.Width*5/8) {
                    if((step==14 || step==15 || step==20) && p[2]>170 && p[1]>140 && p[0]>110) ++prop;
                    if(step==17 && p[0]>p[2]+10 && p[0]>p[1] && p[0]<135) ++prop;
                }
                top=std::min(top,y);
                if(step>=14 && p[2]>190 && p[1]>160 && p[0]>135) {
                    // Paw above the mouse shell and two separate socks above the rim.
                    if(x>d.Width*68/100 && x<d.Width*76/100 && y>d.Height*81/100 && y<d.Height*84/100) ++grip;
                    UINT dx=side?x-d.Width/2:d.Width/2-x;
                    if(dx>d.Width/10 && dx<d.Width/5 && y>d.Height*78/100 && y<d.Height*86/100)
                        ++ledge[side];
                }
                if(y>d.Height*4/5 && p[2]>195 && p[1]>165 && p[0]>138) ++paws[side];
            }
        }
        context->Unmap(copy.Get(),0);
        // A standing front view exposes the space between the legs.
        // Check the footprint of the short poses separately from sitting.
        UINT area=d.Width*d.Height;
        if(step>=14) {
            valid&=solid>area/12;
            if(step==14 || step==15 || step==17 || step==20) {
                valid&=prop>area/500 && gold[0]>15 && gold[1]>15;
            }
            if(step==14) valid&=grip==0;
            if(step==15) valid&=grip>area/2200;
            if(step==16) valid&=irisWidth[0]<3 && irisWidth[1]>=3 && gold[1]>8;
            if(step==17) valid&=ledge[0]>area/800 && ledge[1]>area/800;
            if(step==18) valid&=gold[0]>0 && irisWidth[1]<3;
            if(step==19) valid&=irisWidth[0]<3 && irisWidth[1]<3 && fade>0;
        }
        else if(step<8 || step==13) valid&=solid>area/5 && solid<area/3;
        else valid&=solid>area/9 && solid<area/5;
        if(renderer.sampleCount()>1) valid&=partial>0;
        if(step<14) valid&=shadow>0;
        if(step==0) valid&=gold[0]>30 && gold[1]>30 && paws[0]>80 && paws[1]>80;
        if(step==4) valid&=gold[0]+gold[1]==0;
        if(step==8 || step==9) valid&=top>d.Height*45/100 && top<d.Height*55/100;
        if(step==8) valid&=gold[0]>20 && gold[1]>20;
        if(step==9) valid&=gold[0]+gold[1]==0;
        if(step==10 || step==11) valid&=top>d.Height/3 && top<d.Height*42/100;
        if(step==12) {
            // A moving tip can be higher than the ears. Use the eyes
            // to distinguish standing height from crouching or sitting.
            UINT count=gold[0]+gold[1];
            valid&=top<d.Height/4 && count>40 &&
                   eyeRows>count*d.Height*40/100 && eyeRows<count*d.Height*52/100;
        }
        if(step==13) valid&=top<d.Height/5;
        if(!valid) {
            std::fprintf(stderr,"step %d: solid %u partial %u shadow %u gold %u/%u paws %u/%u\n",
                         step,solid,partial,shadow,gold[0],gold[1],paws[0],paws[1]);
            if(step>=14) std::fprintf(stderr,"%s: prop %u grip %u ledge %u/%u fade %u iris width %u/%u\n",
                views[step-14].name,prop,grip,ledge[0],ledge[1],fade,irisWidth[0],irisWidth[1]);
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
