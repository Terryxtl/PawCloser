#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace paw {
// What the cat hears. Only these few numbers ever leave the analyser.
struct Music {
    bool playing=false;     // audible within the last moment
    float confidence=0;     // 0..1, how strongly a pulse repeats
    double period=.5;       // seconds per beat
    double phase=0;         // beats since the last one, at the newest sample
    float level=0,bass=0,mid=0,treble=0; // 0..1 against the recent loudest
    bool dance=false;       // sustained pulse, with a grace period for breaks
};
// Count analysed frames, independent of rendering speed and repeated UI polls.
class DanceGate {
    int pulse=0,weak=0,silent=0;
    bool active=false;
public:
    bool tick(const Music& m) { // 100 Hz
        if(!active) {
            pulse=m.playing && m.confidence>=.35f?pulse+1:0;
            if(pulse>=150) {active=true;weak=silent=0;}
        } else {
            silent=m.playing?0:silent+1;
            weak=m.playing && m.confidence>=.2f?0:weak+1;
            if(silent>=300 || weak>=600) {active=false;pulse=0;}
        }
        return active;
    }
};
// Onset strength at 100 Hz, tempo from its autocorrelation, phase from
// folding the same history onto that tempo. Nothing keeps raw audio beyond
// one transform window. Independent of the platform, so tests can drive it.
class BeatTracker {
    static constexpr double pi=3.14159265358979;
    static constexpr int frames=100,history=600,bands=24;
    static constexpr int shortest=33,longest=100; // 182..60 BPM
    int size=1024,hop=0;
    double rate,due=0;
    std::vector<float> ring,window;
    std::vector<std::complex<float>> work,twiddle;
    std::array<int,bands+1> edge{};
    std::array<float,bands> last{};
    std::array<float,history> onset{};
    int head=0,seen=0,sinceTempo=0,quiet=frames,rejected=0;
    float loudest=1e-4f,peak[3]{1e-6f,1e-6f,1e-6f};
    double beatFrames=0,anchor=0; // the last beat, in frames before now
    Music out;
    DanceGate dance;

    float past(double back) const {
        if(back<0 || back>=history-1) return 0;
        int whole=int(back);
        float t=float(back-whole);
        auto at=[&](int k){return onset[(head-1-k+2*history)%history];};
        return at(whole)*(1-t)+at(whole+1)*t;
    }
    void transform() {
        for(int i=1,j=0;i<size;i++) {
            int bit=size>>1;
            for(;j&bit;bit>>=1) j^=bit;
            j^=bit;
            if(i<j) std::swap(work[i],work[j]);
        }
        for(int span=2;span<=size;span*=2) {
            int step=size/span;
            for(int i=0;i<size;i+=span) for(int k=0;k<span/2;k++) {
                auto w=twiddle[k*step],b=work[i+k+span/2];
                std::complex<float> v{b.real()*w.real()-b.imag()*w.imag(),
                                      b.real()*w.imag()+b.imag()*w.real()};
                work[i+k+span/2]=work[i+k]-v;
                work[i+k]+=v;
            }
        }
    }
    void frame() {
        float power=0;
        for(int i=0;i<size;i++) {
            float v=ring[(hop+i)%size];
            power+=v*v;
            work[i]=v*window[i];
        }
        float level=std::sqrt(power/size);
        // About -60 dBFS. Dither and an idle mixer stay below it.
        if(level>.001f) quiet=0;
        else if(quiet<100*frames) ++quiet;
        bool was=out.playing;
        out.playing=quiet<frames*7/10;
        if(was && !out.playing) forget();
        loudest=std::max(level,std::max(1e-4f,loudest*.9993f));
        out.level=std::clamp(level/loudest,0.f,1.f);
        float flux=0,total[3]{};
        if(out.playing) {
            transform();
            float gain=30/loudest/size;
            for(int b=0;b<bands;b++) {
                float sum=0;
                for(int k=edge[b];k<edge[b+1];k++) sum+=std::norm(work[k]);
                int part=b<6?0:b<15?1:2;
                total[part]+=sum;
                float value=std::log1p(gain*std::sqrt(sum/float(edge[b+1]-edge[b])));
                // Drums carry the pulse. Trust the low bands more.
                flux+=std::max(0.f,value-last[b])*(b<6?1.6f:1.f);
                last[b]=value;
            }
        } else last.fill(0);
        for(int i=0;i<3;i++) {
            float value=std::sqrt(total[i])/size;
            peak[i]=std::max(value,std::max(1e-6f,peak[i]*.9993f));
            float shown=value/peak[i];
            float& band=i==0?out.bass:i==1?out.mid:out.treble;
            band+=(shown-band)*(shown>band?.5f:.12f);
        }
        onset[head]=flux;
        head=(head+1)%history;
        seen=std::min(history,seen+1);
        ++anchor;
        if(++sinceTempo>=frames/4 && out.playing && seen>=2*frames) {sinceTempo=0;estimate();}
        out.dance=dance.tick(out);
        // Compensate for the analysis window. Calibrated against clicks.
        if(beatFrames>0) {
            double since=anchor+latency();
            out.phase=since/beatFrames-std::floor(since/beatFrames);
            out.period=beatFrames/frames;
        }
    }
    double latency() const {return .32*size/rate*frames;}
    void forget() {
        onset.fill(0);
        last.fill(0);
        seen=rejected=0;
        beatFrames=0;
        out.confidence=0;
        out.bass=out.mid=out.treble=0;
    }
    void estimate() {
        std::array<float,history> x{};
        float mean=0;
        for(int i=0;i<seen;i++) {x[i]=past(i);mean+=x[i];}
        mean/=float(seen);
        double zero=0;
        for(int i=0;i<seen;i++) {x[i]-=mean;zero+=x[i]*x[i];}
        if(zero<1e-6) {out.confidence*=.8f;return;}
        // Normalise by the overlap so long lags are not penalised.
        std::array<double,4*longest+3> r{};
        int limit=std::min(int(r.size())-1,seen*3/4);
        for(int lag=shortest/2;lag<=limit;lag++) {
            double sum=0;
            for(int i=0;i+lag<seen;i++) sum+=double(x[i])*x[i+lag];
            r[lag]=sum/zero*seen/(seen-lag);
        }
        auto crest=[&](int centre,int reach) {
            int best=std::clamp(centre,1,limit-1);
            for(int l=std::max(1,centre-reach);l<=std::min(limit-1,centre+reach);l++) if(r[l]>r[best]) best=l;
            return best;
        };
        double best=0;
        int lag=0;
        for(int l=shortest;l<=longest && l<limit;l++) {
            double octave=std::log2(6000./l/120);
            double score=r[l];
            if(2*l+2<limit) score+=.5*r[crest(2*l,1)];
            score*=std::exp(-.5*octave*octave/.64);
            if(beatFrames && std::abs(l-beatFrames)<2) score*=1.2;
            if(score>best) {best=score;lag=l;}
        }
        if(!lag) {out.confidence*=.8f;return;}
        lag=crest(lag,1);
        float strength=float(std::clamp(1.25*(r[lag]-.12),0.,1.));
        out.confidence+=(strength-out.confidence)*.45f;
        // The furthest clean multiple gives the finest tempo.
        double period=lag;
        for(int k=1;k<=4;k++) {
            int c=crest(int(period*k+.5),k==1?0:2);
            if(c+1>=limit || r[c]<.5*r[lag]) break;
            double a=r[c-1],b=r[c],d=r[c+1],curve=a-2*b+d;
            period=(c+(curve<0?.5*(a-d)/curve:0))/k;
        }
        double phase=0,top=-1;
        std::array<double,longest+4> fold{};
        int steps=int(std::ceil(period));
        for(int p=0;p<steps;p++) {
            double weight=1;
            for(int k=0;k<10;k++,weight*=.86) fold[p]+=weight*past(p+k*period);
            if(fold[p]>top) {top=fold[p];phase=p;}
        }
        int p=int(phase);
        double a=fold[(p+steps-1)%steps],d=fold[(p+1)%steps],curve=a-2*top+d;
        if(curve<0) phase+=.5*(a-d)/curve;
        // Glide small errors out. A different answer has to repeat itself
        // before the pulse jumps, so a fill cannot throw the cat off.
        double error=beatFrames?std::remainder(phase-anchor,period)/period:1;
        bool same=beatFrames && std::abs(period/beatFrames-1)<.04 && std::abs(error)<.18;
        if(same) {
            rejected=0;
            beatFrames+=.35*(period-beatFrames);
            anchor=std::fmod(anchor+.4*error*period+4*beatFrames,beatFrames);
        } else if(!beatFrames || ++rejected>=3) {
            rejected=0;
            beatFrames=period;
            anchor=phase;
        }
    }
public:
    explicit BeatTracker(double sampleRate=48000):rate(std::clamp(sampleRate,8000.,384000.)) {
        while(size<rate/47) size*=2;
        ring.assign(size,0);
        window.resize(size);
        work.resize(size);
        twiddle.resize(size/2);
        for(int i=0;i<size;i++) window[i]=float(.5-.5*std::cos(2*pi*i/size));
        for(int i=0;i<size/2;i++) twiddle[i]=std::polar(1.f,float(-2*pi*i/size));
        // Logarithmic bands from 40 Hz to 10 kHz, at least one bin each.
        double top=std::min(10000.,rate*.45);
        for(int b=0;b<=bands;b++)
            edge[b]=int(40*std::pow(top/40,double(b)/bands)*size/rate+.5);
        edge[0]=std::max(1,edge[0]);
        for(int b=1;b<=bands;b++) edge[b]=std::min(size/2,std::max(edge[b],edge[b-1]+1));
        due=rate/frames;
    }
    void push(const float* mono,size_t count) {
        for(size_t i=0;i<count;i++) {
            float v=mono[i];
            ring[hop]=std::isfinite(v)?std::clamp(v,-8.f,8.f):0;
            hop=(hop+1)%size;
            if(--due<=0) {due+=rate/frames;frame();}
        }
    }
    const Music& music() const {return out;}
    // Seconds of audio received since the last reading.
    double pending() const {return (rate/frames-due)/rate;}
};
} // namespace paw
