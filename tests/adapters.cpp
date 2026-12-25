#include "../src/adapters.hpp"
#include "../src/metrics.hpp"
#include <cstdlib>
#include <iostream>
using namespace paw;
#define CHECK(x) do { if(!(x)) {std::cerr<<"failed at line "<<__LINE__<<": "<<#x<<'\n'; std::exit(1);} } while(false)

void adapters(){
    using G=GPU; using P=Preference;
    std::vector<Adapter> all={{0,G::Integrated,false,10},{1,G::Discrete,true,11},{2,G::Discrete,false,12}};
    CHECK(order(all,P::Auto,false,true).front().index==2);
    CHECK(order(all,P::Auto,true,true).front().index==0);
    CHECK(order(all,P::Discrete,true,true).front().index==2);
    CHECK(order(all,P::System,false,false).front().index==0);
    CHECK(order(all,P::Auto,false,false,12).front().index==0);
    CHECK(order({all[2]},P::Auto,false,false,12).size()==1);
    CHECK(order({all[1]},P::Auto,false,false).empty());
    CHECK(order({all[0]},P::Auto,false,false).front().index==0);
    // Same low 32 bits, different LUIDs. The old GPU is now first in DXGI order.
    CHECK(adapterKey(0xABCD1234FEDC9876ULL)==L"ABCD1234FEDC9876");
    constexpr AdapterId old=(AdapterId(1)<<32)+10;
    all={{0,G::Discrete,false,old},{1,G::Integrated,false,10},{2,G::Unknown,false,0}};
    for(auto pref:{P::Auto,P::Discrete,P::Integrated,P::System}) {
        auto retry=order(all,pref,false,false,old);
        CHECK(retry.size()==3 && retry.back().id==old);
        CHECK(retry.front().id==(pref==P::System || pref==P::Integrated?10u:0u));
    }
    CHECK(order(all,P::Auto,false,false,99).front().id==old); // removed
    CHECK(order(all,P::Integrated,true,false,10).front().id==0);
    CHECK(order(all,P::System,true,true,0).back().id==0);
    CHECK(order(all,P::Auto,true,false).front().id==old);
    CHECK(order(all,P::System,true,true).front().id==old);
    CHECK(order(all,P::Integrated,false,false).front().id==10);
}
int main(){
    adapters();
    Metrics m;
    m.start(); m.record(0);
    for(int i=1;i<=99;i++) m.record(i*16.);
    m.pause(); m.record(5000); m.record(5050);
    auto stats=m.finish();
    CHECK(m.intervals.size()==100 && stats.p50==16 && stats.p95==16 && stats.p99==16);
    CHECK(stats.slowPercent==1);
    m.record(5100);
    CHECK(m.intervals.size()==100);
}
