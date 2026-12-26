#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/npr/renderer.hpp"
#include <stdexcept>
#include "../tools/bench_views.hpp"

using namespace paw::npr;
static void check(HRESULT hr) { if(FAILED(hr)) throw hr; }
using Pixels=std::vector<unsigned char>;
// A visit draws the desk and the cat into two pictures. Laid over each other
// they must equal the single one, or the hand-over would show.
static void layers(ID3D11Device* device,ID3D11DeviceContext* context,UINT size,UINT samples) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width=size*4; d.Height=size*34/10;
    d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    d.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> desk,cat,copy;
    check(device->CreateTexture2D(&d,nullptr,&desk));
    check(device->CreateTexture2D(&d,nullptr,&cat));
    Renderer renderer(device,desk.Get(),samples);
    d.Usage=D3D11_USAGE_STAGING; d.BindFlags=0;
    d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check(device->CreateTexture2D(&d,nullptr,&copy));
    auto read=[&](ID3D11Texture2D* from) {
        context->CopyResource(copy.Get(),from);
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        Pixels out;
        for(UINT y=0;y<d.Height;y++) {
            auto row=static_cast<unsigned char*>(data.pData)+data.RowPitch*y;
            out.insert(out.end(),row,row+4*d.Width);
        }
        context->Unmap(copy.Get(),0);
        return out;
    };
    auto expect=[](bool ok,const char* why) {if(!ok) throw std::runtime_error(why);};
    // From standing up behind the keyboard to the far side of the desk.
    for(float progress:{.05f,.5f,1.4f,2.2f}) {
        Scene scene;
        Route::sample(scene,progress);
        Shot plain,under,over;
        plain.layer=under.layer=Shot::Desk;over.layer=Shot::Cat;
        renderer.draw(0,scene,plain);
        auto one=read(desk.Get());
        under.empty=true;
        renderer.draw(0,scene,under);
        renderer.draw(0,scene,over,cat.Get());
        auto back=read(desk.Get()),front=read(cat.Get());
        size_t wrong=0,shown=0;
        for(size_t i=0;i<one.size();i+=4) {
            int worst=0;
            for(int c=0;c<4;c++) worst=std::max(worst,std::abs(front[i+c]+back[i+c]*(255-front[i+3])/255-one[i+c]));
            wrong+=worst>(samples>1?70:6);
            shown+=front[i+3]>250;
        }
        // Edges of the props blend twice. Whole areas have to match.
        if(wrong>one.size()/4/400) std::fprintf(stderr,"progress %.2f: %zu of %zu pixels differ\n",progress,wrong,one.size()/4);
        expect(wrong<=one.size()/4/400 && shown>one.size()/4/14,"layers differ from the single picture");
    }
    // The real taskbar shows below the edge, except under the paws.
    Scene scene;
    Visit::rim(scene);
    Shot shot;
    shot.layer=Shot::Cat;
    renderer.draw(0,scene,shot,cat.Get());
    auto peek=read(cat.Get());
    unsigned above=0,paws[2]{},stray=0,shadow=0;
    for(UINT y=0;y<d.Height;y++) for(UINT x=0;x<d.Width;x++) {
        auto p=&peek[4*(size_t(y)*d.Width+x)];
        const float px=x*100.f/size,py=y*100.f/size;
        if(py<Stage::edge-2) {above+=p[3]==255;continue;}
        if(py<Stage::edge+2) continue;
        const float dx=std::abs(px-200);
        const bool under=dx>50 && dx<108 && py<Stage::edge+30;
        if(p[3]==255 && under) ++paws[px>200];
        else if(p[3]>4 && under && !p[0] && !p[1] && !p[2]) ++shadow;
        else if(p[3]>4 && !under) ++stray;
    }
    const unsigned area=d.Width*d.Height;
    if(!(above>area/8 && paws[0]>area/500 && paws[1]>area/500 && shadow>area/2000 && !stray))
        std::fprintf(stderr,"above %u paws %u/%u shadow %u stray %u of %u\n",above,paws[0],paws[1],shadow,stray,area);
    expect(above>area/8 && paws[0]>area/500 && paws[1]>area/500,"no cat at the taskbar");
    expect(shadow>area/2000 && !stray,"picture covers the taskbar");
    // A green screen is for the desk window only. The visit covers the desktop.
    renderer.green=true;
    renderer.draw(0,scene,shot,cat.Get());
    auto keyed=read(cat.Get());
    size_t veiled=0;
    for(size_t i=3;i<peek.size();i+=4) veiled+=!peek[i] && keyed[i];
    expect(!veiled,"green screen over the desktop");
    renderer.draw(0,scene);
    expect(read(desk.Get())[3]==255,"no green screen at the desk");
    renderer.green=false;
    // Out of sight means an empty picture.
    shot.empty=true;
    renderer.draw(0,scene,shot,cat.Get());
    for(auto byte:read(cat.Get())) expect(!byte,"left something behind");
}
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
    // A mapped strike must keep the same cap color as an anonymous strike.
    Scene desk;
    desk.bench.press[1].key={0,2};
    auto orangePixels=[&](const wchar_t* legend) {
        desk.bench.press[1].legend=legend;
        renderer.draw(0,desk);
        context->CopyResource(copy.Get(),surface.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        unsigned count=0;
        for(UINT y=d.Height*4/5;y<d.Height;y++) {
            auto row=static_cast<unsigned char*>(data.pData)+data.RowPitch*y;
            for(UINT x=d.Width/2;x<d.Width;x++) {
                auto p=row+4*x;
                if(p[2]>170 && p[1]<150 && p[0]<90) ++count;
            }
        }
        context->Unmap(copy.Get(),0);
        return count;
    };
    auto privateCount=orangePixels(nullptr);
    if(orangePixels(L"2")!=privateCount || orangePixels(nullptr)!=privateCount)
        throw std::runtime_error("unexpected key highlight");
    auto heartPixels=[&](float amount) {
        desk.heart=amount;
        renderer.draw(0,desk);
        context->CopyResource(copy.Get(),surface.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        unsigned count=0;
        for(UINT y=d.Height/10;y<d.Height/4;y++) {
            auto row=static_cast<unsigned char*>(data.pData)+data.RowPitch*y;
            for(UINT x=d.Width*7/10;x<d.Width*9/10;x++) {
                auto p=row+4*x;
                if(p[2]>175 && p[1]<100 && p[0]>p[1]) ++count;
            }
        }
        context->Unmap(copy.Get(),0);
        return count;
    };
    if(heartPixels(1)<30 || heartPixels(0)) throw std::runtime_error("missing or stale heart");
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
        unsigned grip=0,ledge[2]{},low=0,irisWidth[2]{};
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
                    }
                    if(y>d.Height*4/5 && p[0]+p[1]+p[2]==0 && p[3]>4) ++shadow;
                    continue;
                }
                ++solid;
                if(y>d.Height*4/5) ++low;
                // Cream deck at rest.
                if(y>d.Height*4/5 && x>d.Width*3/8 && x<d.Width*5/8) {
                    if((step==14 || step==15 || step==20) && p[2]>170 && p[1]>140 && p[0]>110) ++prop;
                }
                top=std::min(top,y);
                if(step>=14 && p[2]>190 && p[1]>160 && p[0]>135) {
                    // Paw above the mouse shell and two separate socks over the edge.
                    if(x>d.Width*24/100 && x<d.Width*32/100 && y>d.Height*81/100 && y<d.Height*84/100) ++grip;
                    UINT dx=side?x-d.Width/2:d.Width/2-x;
                    if(dx>d.Width*15/100 && dx<d.Width/4 && y>d.Height*62/100 && y<d.Height*76/100)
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
            if(step==14 || step==15 || step==17 || step==20) valid&=gold[0]>15 && gold[1]>15;
            if(step==14 || step==15 || step==20) valid&=prop>area/500;
            if(step==14) valid&=grip==0;
            if(step==15) valid&=grip>area/2200;
            if(step==16) valid&=irisWidth[0]<3 && irisWidth[1]>=3 && gold[1]>8;
            // Nothing but the paws shows below the edge.
            if(step==17) valid&=ledge[0]>area/800 && ledge[1]>area/800 && !low;
            // From behind on the way home, then both eyes to one side in the turn.
            if(step==18) valid&=irisWidth[0]<3 && irisWidth[1]<3;
            if(step==19) valid&=irisWidth[0]<3 && irisWidth[1]>=3 && gold[1]>8;
        }
        // The head and haunches cover three percent more of the frame
        // sitting and four percent more in the short poses. Both windows
        // moved up by that much and kept their width.
        else if(step<8 || step==13) valid&=solid>area*23/100 && solid<area*363/1000;
        else valid&=solid>area*153/1000 && solid<area*242/1000;
        if(renderer.sampleCount()>1) valid&=partial>0;
        if(step<14) valid&=shadow>0;
        if(step==0) valid&=gold[0]>30 && gold[1]>30 && paws[0]>80 && paws[1]>80;
        if(step==4) valid&=gold[0]+gold[1]==0;
        // The larger head raises both windows by three and a half percent.
        if(step==8 || step==9) valid&=top>d.Height*415/1000 && top<d.Height*515/1000;
        if(step==8) valid&=gold[0]>20 && gold[1]>20;
        if(step==9) valid&=gold[0]+gold[1]==0;
        if(step==10 || step==11) valid&=top>d.Height*298/1000 && top<d.Height*385/1000;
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
            if(step>=14) std::fprintf(stderr,"%s: prop %u grip %u ledge %u/%u low %u iris width %u/%u\n",
                views[step-14].name,prop,grip,ledge[0],ledge[1],low,irisWidth[0],irisWidth[1]);
            throw std::runtime_error("NPR pixel check failed");
        }
    }
}
// Changing the size on the same device gives the picture of a new renderer.
static void resizing(ID3D11Device* device,ID3D11DeviceContext* context,UINT samples) {
    auto texture=[&](UINT size,bool readable) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width=size*4; d.Height=size*34/10;
        d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        if(readable) {d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;}
        else d.BindFlags=D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> made;
        check(device->CreateTexture2D(&d,nullptr,&made));
        return made;
    };
    auto shoot=[&](Renderer& renderer,ID3D11Texture2D* from,UINT size) {
        Scene scene;
        renderer.draw(0,scene);
        auto copy=texture(size,true);
        context->CopyResource(copy.Get(),from);
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        Pixels out;
        for(UINT y=0;y<size*34/10;y++) {
            auto row=static_cast<unsigned char*>(data.pData)+data.RowPitch*y;
            out.insert(out.end(),row,row+16*size);
        }
        context->Unmap(copy.Get(),0);
        return out;
    };
    auto first=texture(100,false);
    Renderer kept(device,first.Get(),samples);
    for(UINT size:{40u,200u,70u}) {
        auto surface=texture(size,false),other=texture(size,false);
        kept.detach();
        kept.attach(surface.Get());
        Renderer fresh(device,other.Get(),samples);
        auto a=shoot(kept,surface.Get(),size),b=shoot(fresh,other.Get(),size);
        if(a!=b || std::all_of(a.begin(),a.end(),[](auto v){return !v;})) throw std::runtime_error("resized picture differs");
    }
}
int main() {
    try {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
        for(UINT size:{40u,100u,140u})
            for(UINT samples:{1u,2u,4u}) {
                verify(device.Get(),context.Get(),size,samples);
                layers(device.Get(),context.Get(),size,samples);
            }
        for(UINT samples:{1u,4u}) resizing(device.Get(),context.Get(),samples);
        return 0;
    } catch(HRESULT hr) {
        std::fprintf(stderr,"D3D11 0x%08X\n",unsigned(hr));
    } catch(const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
    }
    return 1;
}
