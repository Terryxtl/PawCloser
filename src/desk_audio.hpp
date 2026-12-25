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
    // Voices from here on are calls. Pitch in Hz times two, plus one for the
    // short answer of the cat that leaves.
    static constexpr int callVoice=16;
    static constexpr int callId(double pitch,bool answer) {return callVoice+2*int(pitch)+int(answer);}
    static double call(int id,double t,double length) {
        const bool answer=id&1;
        const double base=(id>>1)*(answer?.82:1.),u=t/length;
        auto swell=[](double x) {x=std::max(0.,std::min(1.,x));return x*x*(3-2*x);};
        // Integrate the glide in closed form to keep the harmonics clean.
        // A meow rises and falls, an answer only climbs a little.
        constexpr double pi=3.14159265358979;
        double turns=answer?base*(t+.16*length*u*u):
                            base*(t*.92+.30*length*(1-std::cos(pi*u))/pi*(1-.35*u));
        double pulse=answer?.62+.38*std::sin(2*pi*27*t):1+.03*std::sin(2*pi*6.5*t);
        // The mouth opens and closes, moving both resonances with it.
        double open=answer?.35+.25*u:swell(u/.38)*(1-.75*swell((u-.45)/.55));
        double first=420+620*open,second=1250+1150*open,sum=0;
        // sin(kx) by recurrence. One call must not cost a visible frame.
        double x=2*pi*turns,wave=std::sin(x),before=0,twice=2*std::cos(x);
        for(int k=1;k<=12 && base*k<7000;k++) {
            double f=base*k,now=wave;
            wave=twice*wave-before;before=now;
            auto crest=[&](double centre,double width) {double d=(f-centre)/width;return 1/(1+d*d);};
            sum+=(crest(first,210)+.55*crest(second,330)+.05)*now/std::sqrt(double(k));
        }
        return .95*pulse*sum*swell(u/.12)*swell((1-u)/.34);
    }
    template<int samples=800>
    static std::array<char,44+samples*2> make(int voice,unsigned level) {
        std::array<char,44+samples*2> data{};
        std::memcpy(data.data(),"RIFF....WAVEfmt ",16);
        auto put=[&](int pos,unsigned value,int bytes) {
            for(int i=0;i<bytes;i++) data[pos+i]=char((value>>(8*i))&255);
        };
        put(4,unsigned(data.size()-8),4);
        put(16,16,4); put(20,1,2); put(22,1,2);
        put(24,16000,4); put(28,32000,4); put(32,2,2); put(34,16,2);
        std::memcpy(data.data()+36,"data",4);
        put(40,unsigned(data.size()-44),4);
        for(int i=0;i<samples;i++) {
            double signal;
            if(voice==5) {
                double t=6.28318530718*i/16000.;
                double pulse=.65+.35*std::sin(24*t);
                signal=pulse*std::sin(t*.5)*(.62*std::sin(96*t)+.28*std::sin(144*t));
            } else if(voice>=callVoice) signal=call(voice-callVoice,i/16000.,samples/16000.);
            else signal=sample(voice,i);
            put(44+2*i,unsigned(int(1550*level*signal)),2);
        }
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
