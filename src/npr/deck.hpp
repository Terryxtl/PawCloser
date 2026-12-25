#pragma once
#include "../beat.hpp"
#include "model.hpp"
#include <random>

namespace paw::npr {
// Layout of the mixing console, in rig units. It takes the footprint of the
// keyboard, and every surface a paw can meet shares the height of a key cap.
struct Console {
    static constexpr float height=14,radius=23,ride=12;
    static constexpr int padCount=8,litBase=200;
    static Vec platter(int i) {return {i?52.f:-52.f,height,104};}
    static Vec pad(int k) {return {(k%4-1.5f)*12,height,k<4?98.f:86.f};}
    static constexpr Vec dial{-17,height,119};
    static Vec slider(float at) {return {4+18*at,height,119};}
};
// What the props show. Angles are absolute, so a frame never accumulates.
struct DeckPose {
    float swap=0;               // 0 keyboard, 1 console
    float platter[2]{},dial=0,slider=.5f;
    struct Hit {int pad=-1;float drop=0;} hit[2];
};
// Keeps time between analyser updates and plans complete paw movements.
// A stroke starts before its beat so that contact, not the lift, is on time.
class DeckPlayer {
public:
    enum class Act { None, Pad, Scratch, Dial, Slide };
    struct Hand {
        Act act=Act::None;
        int pad=0;
        double t=0,hold=0;      // contact is [0,hold], in seconds
        float from=0,to=0,base=0;
        bool held=false;        // a record already caught by the paw
        float drag=0;           // how far it has turned under the paw
        bool contact() const {return act!=Act::None && t>=0 && t<=hold;}
    };
    struct Touch {
        Vec point;
        float aim=0,land=0,drop=0,yaw=0;
    };
    static constexpr double lead=.17,tail=.13;
private:
    static constexpr double dt=1./240;
    enum class Style { Pads, Scratch, Mix, Tweak };
    Hand hand[2];
    Music heard;
    std::mt19937 rng{0xD1u};
    Style style=Style::Pads;
    double beat=0,period=.5;
    float speed[2]{},angle[2]{},dial=0,slider=.5f,groove=0,trend=0,average=0;
    int stale=1000,rested[4]{};
    static float ramp01(double t,double a,double b) {return ease(float((t-a)/(b-a)));}
    static constexpr float cruise=3.4f; // rad/s, a touch over 33 rpm
    float draw() {return (rng()>>8)*(1.f/16777216);}
    float reachX(const Hand& h,int i) const {
        switch(h.act) {
        case Act::Pad: return Console::pad(h.pad).x;
        case Act::Scratch: return Console::platter(i).x-(i?1:-1)*Console::ride;
        case Act::Dial: return Console::dial.x;
        case Act::Slide: return Console::slider(std::min(h.from,h.to)).x;
        default: return i?100.f:-100.f;
        }
    }
    bool begin(int i,Hand next) {
        if(hand[i].act!=Act::None) return false;
        // Two paws need a paw's width between them.
        if(hand[1-i].act!=Act::None && std::abs(reachX(next,i)-reachX(hand[1-i],1-i))<34) return false;
        next.t=-lead;
        hand[i]=next;
        return true;
    }
    void strike(int i,bool wide) {
        Hand h;
        h.act=Act::Pad;h.hold=.10;
        // The outer columns leave room for the other paw.
        int column=wide?0:int(rng()%2);
        h.pad=(i?3-column:column)+(rng()%3?4:0);
        begin(i,h);
    }
    void choose() {
        float weight[]={.35f+.8f*heard.bass,.20f+.7f*heard.treble,.22f+std::min(.6f,3*std::abs(trend)),.18f+.4f*heard.mid};
        // Come back to whatever has been left alone the longest.
        float total=0;
        for(int i=0;i<4;i++) {
            weight[i]*=i==int(style)?.3f:1+.5f*rested[i]++;
            total+=weight[i];
        }
        float at=draw()*total;
        for(int i=0;i<4;i++) if((at-=weight[i])<=0) {style=Style(i);rested[i]=0;break;}
    }
    // Called once for every beat, a little before it falls.
    void plan(long long n) {
        int at=int(n&3),side=int((n>>2)&1);
        if((n&7)==0) choose();
        double p=period;
        switch(style) {
        case Style::Pads:
            if(at==0 && heard.level>.6f) {strike(0,true);strike(1,true);}
            else strike(int(n&1),false);
            break;
        case Style::Scratch: {
            Hand h;
            h.act=Act::Scratch;h.hold=2.4*p;
            if(at==0) begin(side,h);
            else if(at!=2) strike(1-side,true);
            break;
        }
        case Style::Mix: {
            Hand h;
            if(at==0) {
                h.act=Act::Slide;h.hold=1.8*p;h.from=slider;
                h.to=slider>.5f?.1f+.2f*draw():.7f+.2f*draw();
                begin(1,h);
            } else if(at==1) {h.act=Act::Scratch;h.hold=1.4*p;begin(0,h);}
            else if(at==3) strike(0,true);
            break;
        }
        case Style::Tweak: {
            Hand h;
            if(at==0) {
                h.act=Act::Dial;h.hold=1.5*p;h.base=dial;
                h.from=dial>.4f?.42f:-.42f;h.to=-h.from;
                begin(0,h);
            } else strike(1,true);
            break;
        }
        }
    }
    static float wiggle(const Hand& h,double beatLength) {
        // Two strokes a beat that fade in and out, so the grip never jerks.
        float window=ramp01(h.t,.05,.05+.25*beatLength)*(1-ramp01(h.t,h.hold-.25*beatLength,h.hold));
        return .62f*window*std::sin(float(2*pi*2*(h.t-.05)/beatLength));
    }
public:
    void hear(const Music& m) {
        heard=m;stale=0;
        if(m.confidence<.3f || !m.playing) return;
        if(std::abs(m.period-period)>.12*period) {period=m.period;beat=std::floor(beat)+m.phase;return;}
        period+=.2*(m.period-period);
        // Never run the beat backwards. Lean on the clock instead.
        double error=std::remainder(m.phase-beat,1.);
        beat+=std::clamp(.12*error,-.4*dt/period,.03);
    }
    bool playing() const {return heard.playing && stale<240;}
    bool pulse() const {return playing() && heard.confidence>=.3f;}
    bool busy() const {return hand[0].act!=Act::None || hand[1].act!=Act::None;}
    bool still() const {return !busy() && !playing() && groove<.004f && !speed[0] && !speed[1];}
    const Hand& paw(int i) const {return hand[i];}
    double now() const {return beat;}
    void tick(bool ready) {
        if(stale<1000) ++stale;
        if(!playing()) heard=Music{};
        average+=(heard.level-average)*float(dt/2);
        trend+=((heard.level-average)-trend)*float(dt/.6);
        groove+=((ready && playing()?.35f+.65f*heard.level:0)-groove)*float(dt/.45);
        if(groove<.0005f) groove=0;
        double before=beat;
        beat+=dt/period;
        if(ready && pulse()) {
            // Plan when the next beat comes within one lead time.
            double a=before+lead/period,b=beat+lead/period;
            if(std::floor(a)!=std::floor(b)) plan((long long)std::floor(b));
        }
        for(int i=0;i<2;i++) {
            auto& h=hand[i];
            float target=playing()?cruise:0;
            if(h.act==Act::Scratch && h.contact()) {
                if(!h.held) {h.held=true;h.base=angle[i];h.from=speed[i];}
                // The paw stops the record in 50 ms, then drags it along.
                float s=std::min(1.f,float(h.t/.05));
                h.drag=h.from*.05f*(s-.5f*s*s)+wiggle(h,period);
                angle[i]=h.base+h.drag;
                speed[i]=0;
            } else {
                float step=float(dt)*cruise/.35f;
                speed[i]+=std::clamp(target-speed[i],-step,step);
                angle[i]=std::fmod(angle[i]+speed[i]*float(dt),2*pi);
            }
            if(h.act==Act::Dial && h.contact()) dial=h.base+twist(h)-h.from;
            if(h.act==Act::Slide && h.contact()) slider=h.from+(h.to-h.from)*ramp01(h.t,.06,h.hold-.06);
            if(h.act!=Act::None && (h.t+=dt)>h.hold+tail) h=Hand{};
        }
    }
    void reset() {*this=DeckPlayer{};}
    static float twist(const Hand& h) {return h.from+(h.to-h.from)*ramp01(h.t,.05,h.hold-.05);}
    // Where one paw goes. The caller owns the lift from the floor.
    Touch touch(int i) const {
        auto& h=hand[i];
        Touch o;
        if(h.act==Act::None) return o;
        o.aim=ramp01(h.t,-.17,-.04)*(1-ramp01(h.t,h.hold+.02,h.hold+.11));
        o.land=ramp01(h.t,-.11,0)*(1-ramp01(h.t,h.hold,h.hold+.09));
        switch(h.act) {
        case Act::Pad:
            o.point=Console::pad(h.pad);
            o.drop=2.4f*ramp01(h.t,0,.028)*(1-ramp01(h.t,.062,.10));
            break;
        case Act::Scratch: {
            float a=(i?pi:0)-h.drag;
            o.point=Console::platter(i)+Vec{std::cos(a),0,std::sin(a)}*Console::ride;
            break;
        }
        case Act::Dial: o.point=Console::dial;o.yaw=twist(h)*o.aim;break;
        case Act::Slide:
            o.point=Console::slider(h.t<0?h.from:h.t>h.hold?h.to:slider);
            break;
        default: break;
        }
        return o;
    }
    void show(DeckPose& deck) const {
        for(int i=0;i<2;i++) {
            deck.platter[i]=angle[i];
            auto& h=hand[i];
            if(h.act==Act::Pad && h.t>=-.01) deck.hit[i]={h.t<.16?h.pad:-1,touch(i).drop};
        }
        deck.dial=dial;deck.slider=slider;
    }
    // Head, ears and weight. Peaks on the beat, sways over two.
    void dance(Posture& p) const {
        if(groove==0) return;
        float clear=pulse()?1.f:.25f;
        float swing=float(beat-std::floor(beat)),half=float(beat*.5-std::floor(beat*.5));
        float down=std::pow(.5f+.5f*std::cos(2*pi*swing),2.f);
        float sway=std::sin(2*pi*half);
        p.nod+=groove*(.16f*down*clear-.03f);
        p.lean+=groove*(4*down*clear+2);
        p.balance+=groove*3.2f*sway;
        p.tilt+=groove*.075f*sway;
        p.shoulder-=groove*.018f*down*clear;
        p.ears[0]+=groove*.35f*down*clear;p.ears[1]+=groove*.35f*down*clear;
        p.blink=std::max(p.blink,.24f*groove);
        for(int i=0;i<6;i++) {
            p.tail[i].sweep+=groove*.13f*std::sin(2*pi*(half-.07f*i))*(.6f+.1f*i);
            p.tail[i].curl+=groove*.05f*down*clear;
        }
        // The caller turns the eyes and the weight towards the busy paw.
        for(int i=0;i<2;i++) p.nod+=.02f*touch(i).drop+(hand[i].act==Act::Pad?0:.05f*touch(i).aim);
    }
};
} // namespace paw::npr
