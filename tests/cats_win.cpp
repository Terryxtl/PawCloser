#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/npr/renderer.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;
static void check(HRESULT hr) {if(FAILED(hr)) throw hr;}
static void verify(bool ok,const char* why) {if(!ok) throw std::runtime_error(why);}
struct Target {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> surface,copy;
    UINT w=400,h=340;
    Target() {
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context));
        D3D11_TEXTURE2D_DESC d{};
        d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=1;
        d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
        d.BindFlags=D3D11_BIND_RENDER_TARGET;
        check(device->CreateTexture2D(&d,nullptr,&surface));
        d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        check(device->CreateTexture2D(&d,nullptr,&copy));
    }
    // Premultiplied BGRA with an untouched border.
    std::vector<unsigned char> read(bool green=false) {
        context->CopyResource(copy.Get(),surface.Get());
        D3D11_MAPPED_SUBRESOURCE data{};
        check(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&data));
        std::vector<unsigned char> out(size_t(w)*h*4);
        bool valid=true;
        for(UINT y=0;y<h;y++) for(UINT x=0;x<w;x++) {
            auto p=static_cast<unsigned char*>(data.pData)+data.RowPitch*y+4*x;
            memcpy(&out[4*(size_t(y)*w+x)],p,4);
            valid&=p[0]<=p[3] && p[1]<=p[3] && p[2]<=p[3];
            if(!x || !y || x+1==w || y+1==h) valid&=green?p[1]==255 && !p[0] && !p[2]:p[3]==0;
        }
        context->Unmap(copy.Get(),0);
        verify(valid,"premultiplied colour or border");
        return out;
    }
};
// Opacity after the OBS chroma key at its default settings.
static float keyed(const unsigned char* p) {
    float r=p[2]/255.f,g=p[1]/255.f,b=p[0]/255.f;
    float cb=-.100644f*r-.338572f*g+.439216f*b+.338572f,cr=.439216f*r-.398942f*g-.040274f*b+.398942f;
    return std::pow(std::clamp((std::sqrt(cb*cb+cr*cr)-.4f)/.08f,0.f,1.f),1.5f);
}
// Everything opaque on a transparent desktop survives the key, and nothing
// is left where the desktop would show through.
static void greenScreen(Target& target,Renderer& renderer,const Scene* desk,int cat,float angle) {
    auto draw=[&](bool green) {
        renderer.green=green;
        if(desk) renderer.draw(angle,*desk);
        else renderer.draw(View(angle),{},cat);
        renderer.green=false;
        return target.read(green);
    };
    auto clear=draw(false),green=draw(true);
    unsigned body=0,background=0,thin=0,residue=0,changed=0,iris=0,dull=0;
    for(size_t i=0;i<clear.size();i+=4) {
        verify(green[i+3]==255,"transparent green screen");
        float left=keyed(&green[i]);
        if(clear[i+3]==255) {
            ++body;thin+=left<.99f;
            changed+=std::abs(int(clear[i])-green[i])+std::abs(int(clear[i+1])-green[i+1])+std::abs(int(clear[i+2])-green[i+2])>3;
            // A green iris may change hue but not fade to grey.
            int r=clear[i+2],g=clear[i+1],b=clear[i];
            if(!desk && g>std::max(r,b)+15 && g>90) {
                ++iris;
                dull+=std::max({green[i],green[i+1],green[i+2]})-std::min({green[i],green[i+1],green[i+2]})<20;
            }
        } else if(clear[i]+clear[i+1]+clear[i+2]==0) {++background;residue+=left>.01f;}
    }
    // Multisampled pixels on a line between two opaque colours are fine too.
    if(thin || residue || body<8000 || changed>body/8)
        std::fprintf(stderr,"cat %d: %u body, %u thin, %u background, %u residue, %u changed\n",cat,body,thin,background,residue,changed);
    verify(body>8000 && !thin && background>8000 && !residue,"chroma key eats the cat");
    verify(dull*5<=iris,"iris lost its colour");
    verify(changed<=body/8,"colours changed without need");
}
static unsigned solid(const std::vector<unsigned char>& image,UINT from,UINT to) {
    unsigned n=0;
    for(size_t i=0;i<image.size();i+=4) {
        UINT x=UINT(i/4%400);
        n+=x>=from && x<to && image[i+3]==255;
    }
    return n;
}
int main() {
    try {
        Target target;
        Renderer renderer(target.device.Get(),target.surface.Get());
        // Any two cats must be easy to tell apart, from the front and behind.
        for(float angle:{0.f,pi/2}) {
            std::vector<std::vector<unsigned char>> shots;
            for(int cat=0;cat<breedCount;cat++) {
                renderer.draw(View(angle),{},cat);
                shots.push_back(target.read());
                for(int other=0;other<cat;other++) {
                    double sum=0;
                    unsigned count=0;
                    for(size_t i=0;i<shots[cat].size();i+=4) if(shots[cat][i+3]==255 && shots[other][i+3]==255) {
                        int worst=0;
                        for(int c=0;c<3;c++) worst=std::max(worst,std::abs(int(shots[cat][i+c])-shots[other][i+c]));
                        sum+=worst;++count;
                    }
                    if(sum/count<6) std::fprintf(stderr,"cats %d and %d differ by %.1f\n",other,cat,sum/count);
                    verify(sum/count>=6,"two cats look alike");
                }
            }
        }
        for(int cat=0;cat<breedCount;cat++) for(float angle:{0.f,pi/4}) greenScreen(target,renderer,nullptr,cat,angle);
        // The guest buffer exists only while two cats are on stage.
        Workbench desk;
        desk.setLive(true);
        desk.advance(.1);
        renderer.draw(0,desk.advance(0));
        verify(!renderer.holdsGuest(),"guest before a change");
        desk.relieve(4);
        bool met=false;
        int pairs=0;
        for(int i=0;desk.changing() && i<30*60;i++) {
            auto s=desk.advance(1./60);
            if(i%12) continue;
            renderer.draw(0,s);
            auto image=target.read();
            verify(renderer.holdsGuest()==(s.guest.cat>=0),"guest lifetime");
            if(s.guest.cat>=0) {
                ++pairs;
                met|=solid(image,0,200)>4000 && solid(image,200,400)>4000;
            }
        }
        renderer.draw(0,desk.advance(1./60));
        verify(met && pairs>30 && !renderer.holdsGuest() && desk.resident()==4,"shift change");
        // Keyboard, then nothing mid-swap, then the console with one lit pad.
        Scene s=desk.advance(0);
        auto deskArea=[&](float swap,int pad) {
            s.deck=DeckPose{};
            s.deck.swap=swap;s.deck.hit[0].pad=pad;
            renderer.draw(0,s);
            return target.read();
        };
        auto differ=[](const std::vector<unsigned char>& a,const std::vector<unsigned char>& b) {
            unsigned n=0;
            for(size_t i=0;i<a.size();i+=4) n+=std::abs(int(a[i])-b[i])+std::abs(int(a[i+1])-b[i+1])+std::abs(int(a[i+2])-b[i+2])>24;
            return n;
        };
        auto keyboard=deskArea(0,-1),gone=deskArea(.5f,-1),console=deskArea(1,-1),lit=deskArea(1,5);
        verify(differ(keyboard,gone)>2000 && differ(gone,console)>2000,"props did not trade places");
        verify(differ(console,lit)>8 && differ(console,lit)<400,"lit pad");
        greenScreen(target,renderer,&s,0,0);
        s.deck=DeckPose{};
        s.bench.press[1]={{0,2},2,L"2"};
        greenScreen(target,renderer,&s,0,0);
        // Each keyboard draws, and lights the cap that was struck.
        for(int k=0;k<9;k++) {
            auto& board=paw::Board::of(paw::Standard(k/3),paw::BoardSize(k%3));
            Renderer other(target.device.Get(),target.surface.Get(),4,board);
            Scene desk;
            desk.bench.board=&board;
            auto cue=board.find(0x06,false);
            auto shot=[&](const wchar_t* legend) {
                desk.bench.press[1]={cue.key,0,legend};
                other.draw(0,desk);
                return target.read();
            };
            auto dark=shot(nullptr),bright=shot(cue.legend);
            verify(differ(dark,bright)>3 && differ(dark,bright)<200,"lit cap");
        }
        std::printf("%d cats, %d shared frames\n",breedCount,pairs);
        return 0;
    } catch(HRESULT hr) {std::fprintf(stderr,"D3D11 0x%08X\n",unsigned(hr));}
    catch(const std::exception& e) {std::fprintf(stderr,"%s\n",e.what());}
    return 1;
}
