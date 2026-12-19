#pragma once
#include "desk_input.hpp"
#include <array>
#include <cmath>
#include <cstring>

namespace paw {
enum class KeyTone { Classic, Soft, Crisp };

// 50 ms at 16 kHz, mono signed PCM. Keep the backing storage immutable
// throughout asynchronous PlaySound calls, including rapid volume changes.
struct DeskMix {
    using Clip=std::array<char,44+1600>;
    bool enabled=false;
    KeyTone tone=KeyTone::Classic;
    unsigned keyboard=4,mouse=4; // quarter steps from mute to full

    static double sample(int voice,int i) {
        double t=i/16000.;
        constexpr double tau=6.28318530718;
        auto hit=[](double phase,double harmonic,double decay) {
            return (std::sin(phase)+harmonic*std::sin(2.63*phase))*std::exp(-decay);
        };
        switch(voice) {
        case 0: return hit(tau*565*t,.42,145*t);
        case 1: // Damped low body with a short rounded attack.
            return .86*(1-std::exp(-2600*t))*hit(tau*335*t,.18,175*t);
        case 2: { // A sharper switch followed by a quieter bottom-out.
            double after=t-.006;
            return hit(tau*1040*t,.55,260*t)+
                   (after>0?.52*hit(tau*610*after,.25,165*after):0.);
        }
        case 3: return hit(tau*1210*t,.42,205*t);
        default: return hit(tau*840*t,.42,280*t);
        }
    }
    static Clip make(int voice,unsigned level) {
        Clip data{};
        std::memcpy(data.data(),"RIFF....WAVEfmt ",16);
        auto put=[&](int pos,unsigned value,int bytes) {
            for(int i=0;i<bytes;i++) data[pos+i]=char((value>>(8*i))&255);
        };
        put(4,unsigned(data.size()-8),4);
        put(16,16,4); put(20,1,2); put(22,1,2);
        put(24,16000,4); put(28,32000,4); put(32,2,2); put(34,16,2);
        std::memcpy(data.data()+36,"data",4);
        put(40,unsigned(data.size()-44),4);
        for(int i=0;i<800;i++)
            put(44+2*i,unsigned(int(1550*level*sample(voice,i))),2);
        return data;
    }
    const Clip* clip(DeskSound sound,bool preview,bool quiet) const {
        if(quiet || sound==DeskSound::Silent || (!enabled && !preview)) return nullptr;
        unsigned level=sound==DeskSound::Tap?keyboard:mouse;
        if(!level || level>4) return nullptr;
        int voice=sound==DeskSound::Tap?int(tone):sound==DeskSound::Click?3:4;
        if(voice<0 || voice>=5) return nullptr;
        static const auto bank=[] {
            std::array<std::array<Clip,4>,5> clips{};
            for(int v=0;v<5;v++) for(unsigned step=1;step<=4;step++)
                clips[v][step-1]=make(v,step);
            return clips;
        }();
        return &bank[voice][level-1];
    }
};
} // namespace paw
