#pragma once
#include "support_solver.hpp"
#include <algorithm>

namespace paw::npr {
// Keeps the offsets of the dynamics from pulling a paw off its print. The drawn
// walk uses some legs to their full length for a moment, and there the trunk
// gives back as much as the leg needs. A limit can close in within a tick, so
// giving way at once would jolt the cat: the need is looked up a moment ahead
// and eased in and out.
class ReachGuard {
    // The channels that move a leg. Neck, ears, yaw and tilt move none. A shift
    // of the trunk may go either way, by a few units, the others only give back.
    struct Lever {float Posture::* channel;float either;};
    static constexpr Lever levers[]={
        {&Posture::lean,4},{&Posture::balance,4},{&Posture::hipShift,4},{&Posture::hip,0},{&Posture::shoulder,0},
        {&Posture::twist,0},{&Posture::bend,0},{&Posture::arch,0},{&Posture::squash,0},{&Posture::nod,0}};
    static constexpr int count=10;
public:
    using Change=std::array<float,count>; // one amount per lever
    static constexpr int lead=12; // ticks of notice on the contact clock
    // A paw is out of reach that the drawn pose still reached.
    static bool strained(const Posture& drawn,const Posture& p) {
        for(int i=0;i<4;i++) if(LegIK(p,i,false).limited && !LegIK(drawn,i,false).limited) return true;
        return false;
    }
    // Frees every paw of `p`, each channel only just enough, so the change is no
    // larger than the miss. Any one channel that can do it would do. They share
    // the work by how little each moves the picture: picking one would make the
    // pose flicker where two are about as good.
    static void fit(const Posture& drawn,Posture& p) {
        if(!strained(drawn,p)) return;
        Change sum{};
        float total=0;
        Posture best=p;
        float least=-1;
        auto search=[&](auto&& changed) {
            if(strained(drawn,changed(1))) return;
            float low=0,high=1;
            for(int i=0;i<10;i++) {
                const float k=.5f*(low+high);
                (strained(drawn,changed(k))?low:high)=k;
            }
            const Posture& q=changed(high);
            const float cost=travel(p,q),weight=1/(cost*cost+1.e-12f);
            total+=weight;
            for(int i=0;i<count;i++) sum[i]+=weight*(q.*levers[i].channel-p.*levers[i].channel);
            if(least<0 || cost<least) {least=cost;best=q;}
        };
        for(const auto& lever:levers) {
            Posture q=p;
            auto by=[&](float amount) {
                return [&q,&p,&lever,amount](float k)->const Posture& {q.*lever.channel=p.*lever.channel+amount*k;return q;};
            };
            const float offset=p.*lever.channel-drawn.*lever.channel;
            if(offset!=0) search(by(-offset));
            if(lever.either!=0) {search(by(lever.either));search(by(-lever.either));}
        }
        if(least<0) {
            // No single one does it, so all give alike.
            Posture q=p;
            search([&](float k)->const Posture& {
                for(const auto& lever:levers) q.*lever.channel=p.*lever.channel+(drawn.*lever.channel-p.*lever.channel)*k;
                return q;
            });
        }
        Posture mixed=p;
        if(total>0) for(int i=0;i<count;i++) mixed.*levers[i].channel+=sum[i]/total;
        p=strained(drawn,mixed)?best:mixed;
    }
    // One tick of the contact clock. `moved` is `drawn` with the offsets on it,
    // and `later` the drawn pose `lead` ticks on, if the cat is up. The most
    // needed from now until then is averaged over as many ticks past. That
    // eases in and out, and is never short of a need that was seen coming.
    // With no notice there is nothing to ease, and fit() alone does the work.
    void tick(const Posture& drawn,const Posture& moved,const Posture* later) {
        Change offset{};
        for(int i=0;i<count;i++) offset[i]=moved.*levers[i].channel-drawn.*levers[i].channel;
        // Looking is the dear part: every other tick ahead, and now only to
        // correct a need that was foreseen.
        if(seen[at]!=Change{}) seen[at]=need(drawn,moved);
        odd=!odd;
        if(odd) {
            coming={};
            if(later) {
                // The offsets change smoothly, so they go on as they did.
                Posture p=*later;
                for(int i=0;i<count;i++) p.*levers[i].channel+=offset[i]+lead*(offset[i]-last[i]);
                coming=need(*later,p);
            }
        }
        seen[(at+lead)%span]=coming;
        last=offset;
        // Both directions of a channel are kept apart, so neither flips to the other.
        Change up{},down{};
        for(const auto& c:seen) for(int i=0;i<count;i++) {
            up[i]=std::max(up[i],c[i]);
            down[i]=std::min(down[i],c[i]);
        }
        for(int i=0;i<count;i++) most[at][i]=up[i]+down[i];
        // A bell of weights, so that the speed of the change eases too.
        const auto& weights=bell();
        given={};
        for(int back=0;back<span;back++) for(int i=0;i<count;i++) given[i]+=weights[back]*most[(at-back+span)%span][i];
        at=(at+1)%span;
    }
    // Whether the next tick reads the pose ahead.
    bool looking() const {return !odd;}
    void apply(Posture& p,float k=1) const {
        for(int i=0;i<count;i++) p.*levers[i].channel+=k*given[i];
    }
    void reset() {*this={};}
private:
    // What fit() would change.
    static Change need(const Posture& drawn,const Posture& moved) {
        Posture p=moved;
        fit(drawn,p);
        Change c{};
        for(int i=0;i<count;i++) c[i]=p.*levers[i].channel-moved.*levers[i].channel;
        return c;
    }
    static constexpr int span=lead+1;
    std::array<Change,span> seen{},most{}; // by tick: needs, and the most ahead of each
    Change given{},last{},coming{};
    int at=0;
    bool odd=false;
    static const std::array<float,span>& bell() {
        static const auto weights=[] {
            std::array<float,span> w{};
            float total=0;
            for(int i=0;i<span;i++) {
                const float s=std::sin(pi*(i+1)/(span+1));
                w[i]=s*s;total+=w[i];
            }
            for(float& v:w) v/=total;
            return w;
        }();
        return weights;
    }
    // How far the head and the trunk move between two poses, squared.
    static float travel(const Posture& a,const Posture& b) {
        const Mass x(a),y(b);
        float sum=0;
        for(Vec d:{x.head-y.head,x.chest-y.chest,x.pelvis-y.pelvis}) sum+=dot(d,d);
        return sum;
    }
};
} // namespace paw::npr
