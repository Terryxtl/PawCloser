#include "beat.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <thread>

using namespace paw;
static void check(bool ok,const char* what,double a=0,double b=0) {
    if(ok) return;
    std::fprintf(stderr,"%s (%.3f, %.3f)\n",what,a,b);
    std::exit(1);
}
constexpr double tau=6.283185307;
// Kick on the beat, snare on two and four, eighth-note hats and a pad.
struct Track {
    double rate,bpm,offset=.137;
    float gain=.3f;
    std::mt19937 rng{7};
    double noise() {return (rng()>>8)*(2./16777216)-1;}
    float at(double t) {
        double beat=60/bpm,x=(t-offset)/beat;
        int n=int(std::floor(x));
        double since=(x-n)*beat,half=std::fmod(x+100,.5)*beat;
        double v=.16*std::sin(tau*220*t)+.1*std::sin(tau*277.2*t)+.1*std::sin(tau*329.6*t);
        v+=1.1*std::sin(tau*(52*since+3*(1-std::exp(-40*since))))*std::exp(-11*since);
        if(n&1) v+=.55*noise()*std::exp(-22*since);
        v+=.16*noise()*std::exp(-70*half);
        return float(gain*v);
    }
};
static void rhythm(double rate,double bpm,float gain) {
    BeatTracker tracker(rate);
    Track track{rate,bpm};
    track.gain=gain;
    std::vector<float> chunk(size_t(rate/100));
    double worst=0;
    for(int k=0;k<1400;k++) {
        for(size_t i=0;i<chunk.size();i++) chunk[i]=track.at((k*double(chunk.size())+i)/rate);
        tracker.push(chunk.data(),chunk.size());
        if(k<700) continue;
        auto m=tracker.music();
        double ratio=60/m.period/bpm;
        // Half time is a legitimate reading of a very fast track.
        bool half=bpm>140 && std::abs(ratio-.5)<.01;
        check(m.dance && m.playing && m.confidence>.35,"no pulse",bpm,m.confidence);
        check(half || std::abs(ratio-1)<.01,"tempo",bpm,60/m.period);
        double now=(k+1)*double(chunk.size())/rate-track.offset;
        double error=std::remainder(m.phase*m.period-now,60/bpm);
        worst=std::max(worst,std::abs(error));
    }
    std::printf("%.0f Hz %.0f BPM: %.1f ms\n",rate,bpm,worst*1000);
    check(worst<.030,"beat drift",bpm,worst*1000);
}
static void silence() {
    BeatTracker tracker;
    std::vector<float> zero(480);
    for(int k=0;k<500;k++) tracker.push(zero.data(),480);
    check(!tracker.music().playing && tracker.music().confidence==0,"silence");
    // Dither is not music.
    std::mt19937 rng(3);
    for(int k=0;k<300;k++) {
        for(auto& v:zero) v=((rng()>>8)*(2.f/16777216)-1)/32768;
        tracker.push(zero.data(),480);
    }
    check(!tracker.music().playing,"dither");
    // Start, stop, and start again at another tempo.
    int k=0;
    for(double bpm:{100.,132.}) {
        Track track{48000,bpm};
        int begin=k;
        for(;k<begin+800;k++) {
            for(int i=0;i<480;i++) zero[i]=track.at((k*480.+i)/48000);
            tracker.push(zero.data(),480);
            if(k==begin+20) check(tracker.music().playing,"late start");
        }
        check(std::abs(60/tracker.music().period/bpm-1)<.01,"new tempo",bpm,60/tracker.music().period);
        std::fill(zero.begin(),zero.end(),0.f);
        for(int i=0;i<100;i++) {
            tracker.push(zero.data(),480);
            if(i==20) check(tracker.music().playing,"a rest between notes stopped the music");
        }
        check(!tracker.music().playing,"late stop");
    }
    // Bad samples must not poison the state.
    float bad[]={NAN,INFINITY,-INFINITY,1e30f};
    tracker.push(bad,4);
    for(int j=0;j<100;j++) tracker.push(zero.data(),480);
    check(std::isfinite(tracker.music().level) && !tracker.music().playing,"bad samples");
}
// A gradual or abrupt change of tempo inside one continuous mix.
static void change() {
    BeatTracker tracker;
    std::vector<float> chunk(480);
    Track slow{48000,96},fast{48000,128};
    int locked=-1;
    for(int k=0;k<2000;k++) {
        for(int i=0;i<480;i++) chunk[i]=(k<800?slow:fast).at((k*480.+i)/48000);
        tracker.push(chunk.data(),480);
        auto m=tracker.music();
        if(k==790) check(std::abs(60/m.period-96)<1,"first tempo",60/m.period);
        if(k>800 && locked<0 && std::abs(60/m.period-128)<1.3) locked=k;
        if(k==1990) check(std::abs(60/m.period-128)<1,"second tempo",60/m.period);
    }
    std::printf("tempo change after %.2f s\n",(locked-800)*.01);
    check(locked>0 && locked<1500,"slow to follow");
}
// Speech-like bursts and steady noise must not look like a dance track.
static void irregular() {
    std::mt19937 rng(11);
    std::vector<float> chunk(480);
    BeatTracker noise,talk;
    double worst=0,burst=0,envelope=0;
    for(int k=0;k<3000;k++) {
        for(auto& v:chunk) v=.1f*((rng()>>8)*(2.f/16777216)-1);
        noise.push(chunk.data(),480);
        if(burst<=0) {envelope=(rng()%100)*.01;burst=6+rng()%70;}
        --burst;
        for(auto& v:chunk) v*=float(envelope);
        talk.push(chunk.data(),480);
        check(!noise.music().dance && !talk.music().dance,"irregular sound triggered console");
        if(k>400) worst=std::max(worst,double(std::max(noise.music().confidence,talk.music().confidence)));
    }
    std::printf("irregular confidence %.2f\n",worst);
    check(worst<.3,"imagined a pulse",worst);
}
static void automaticDesk() {
    DanceGate gate;
    Music m;
    auto hold=[&](int frames,bool expected) {
        for(int i=0;i<frames;i++) check(gate.tick(m)==expected,"unexpected desk change",i);
    };
    m.playing=true;m.confidence=.8f;
    hold(100,false);
    m.confidence=.1f;hold(10,false);
    m.confidence=.8f;hold(149,false);hold(1,true);
    m={};hold(200,true);
    m.playing=true;m.confidence=.3f;hold(700,true);
    m.confidence=.1f;hold(599,true);hold(1,false);
    m.confidence=.8f;hold(149,false);hold(1,true);
    m={};hold(299,true);hold(1,false);
}
int main() {
    automaticDesk();
    std::vector<std::thread> jobs;
    for(double rate:{44100.,48000.,96000.}) jobs.emplace_back([rate]{
        for(double bpm:{80.,92.,100.,118.,128.,140.,160.,174.}) rhythm(rate,bpm,bpm==100?.02f:.3f);
    });
    jobs.emplace_back(silence);
    jobs.emplace_back(change);
    jobs.emplace_back(irregular);
    for(auto& job:jobs) job.join();
}
