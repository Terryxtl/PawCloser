#include "../src/desk_audio.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw;
static void check(bool ok,const char* reason) {
    if(!ok) throw std::runtime_error(reason);
}
static unsigned read(const DeskMix::Clip& c,int at,int count) {
    unsigned value=0;
    for(int i=0;i<count;i++) value|=unsigned(static_cast<unsigned char>(c[at+i]))<<(8*i);
    return value;
}
static int pcm(const DeskMix::Clip& c,int i) {
    int value=int(read(c,44+2*i,2));
    return value>=32768?value-65536:value;
}
static void verify(const DeskMix::Clip& clip,const DeskMix::Clip& full,unsigned level) {
    check(!std::memcmp(clip.data(),"RIFF",4) && !std::memcmp(clip.data()+8,"WAVEfmt ",8) &&
          !std::memcmp(clip.data()+36,"data",4),"wave markers");
    check(read(clip,4,4)==clip.size()-8 && read(clip,16,4)==16 && read(clip,20,2)==1 &&
          read(clip,22,2)==1 && read(clip,24,4)==16000 && read(clip,28,4)==32000 &&
          read(clip,32,2)==2 && read(clip,34,2)==16 && read(clip,40,4)==1600,"PCM format");
    int peak=0;
    for(int i=0;i<800;i++) {
        int value=pcm(clip,i);
        peak=std::max(peak,std::abs(value));
        check(std::abs(value*4-pcm(full,i)*int(level))<=3,"nonlinear gain");
    }
    check(peak>500 && peak<12000 && pcm(clip,0)==0 && std::abs(pcm(clip,799))<10,
          "silent, clipped or truncated");
}
int main() {
    DeskMix mix;
    check(!mix.enabled,"default playback");
    std::array<const DeskMix::Clip*,5> voices{};
    for(int i=0;i<5;i++) {
        auto sound=i<3?DeskSound::Tap:i==3?DeskSound::Click:DeskSound::Wheel;
        mix.tone=i<3?KeyTone(i):KeyTone::Classic;
        mix.keyboard=mix.mouse=4;
        mix.enabled=false;
        check(!mix.clip(sound,false,false),"disabled live sound");
        auto full=mix.clip(sound,true,false);
        check(full && !mix.enabled,"preview changed consent");
        voices[i]=full;
        for(int j=0;j<i;j++) check(*voices[j]!=*full,"identical voices");
        auto copy=*full;
        mix.enabled=true;
        for(unsigned k=0;k<=4;k++) for(unsigned m=0;m<=4;m++) {
            mix.keyboard=k;
            mix.mouse=m;
            unsigned level=i<3?k:m;
            auto live=mix.clip(sound,false,false);
            check(!mix.clip(sound,true,true) && !mix.clip(sound,false,true),"quiet state bypass");
            check(live==mix.clip(sound,true,false),"preview mismatch");
            check(bool(live)==(level!=0),"channel mute");
            if(live) verify(*live,*full,level);
        }
        check(copy==*full,"async clip overwritten");
    }
    mix.tone=KeyTone::Crisp;
    check(mix.clip(DeskSound::Click,false,false)==voices[3] &&
          mix.clip(DeskSound::Wheel,false,false)==voices[4],"key tone affected mouse");
    check(!mix.clip(DeskSound::Silent,true,false),"silent cue played");
    std::puts("5 voices, 25 keyboard/mouse mixes, quiet states and PCM checks passed");
}
