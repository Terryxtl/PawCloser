#include "autonomy.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if(!(x)){ std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::abort(); } } while(0)

namespace paw {
struct AutonomyTest {
    using A=Autonomy;
    using B=Behavior;
    static void withdrawal(){
        A a;
        for(int i=0;i<A::pause;++i) a.tick(true,false);
        CHECK(a.current()!=B::None && a.phase()==0);
        a.activity();
        a.withdraw();
        CHECK(!a.tree && a.recent.back()==B::None);
        for(int t:a.cool) CHECK(!t);
        for(int i=0;i<=A::pause;++i) a.tick(true,false);
        CHECK(a.tree && a.phase()>0);
        B before=a.current();
        a.withdraw();
        CHECK(a.current()==before);
    }
    static void leaves(){
        std::array<bool,A::count> seen{};
        int worst=0, cases=0;
        for(auto& tree:A::trees){
            A a;
            a.activity(true);
            CHECK(a.score(tree)>0);
            a.tree=&tree;
            a.start(tree.steps[0]);
            for(int i=0;tree.steps[i]!=B::None;++i){
                B b=tree.steps[i];
                CHECK(a.current()==b && a.phase()==0);
                a.nap=0; // see naps()
                seen[int(b)]=true;
                bool outbound=b==B::Approach, home=b==B::Return;
                bool rim=tree.need==A::Bond && !outbound;
                int ticks=outbound?1120:home?812:a.length;
                for(int point:{0,ticks/2,ticks-1}){
                    A c=a;
                    for(int n=0;n<point;++n) c.tick(!home,rim);
                    CHECK(c.current()==b);
                    if(i || point){ c.withdraw(); CHECK(c.current()==b); }
                    if(point==0) c.interrupt();
                    else if(point==ticks/2) c.activity();
                    else c.configure({false});
                    int latency=0;
                    while(c.current()==b){
                        c.tick(false,rim);
                        CHECK(++latency<=3000);
                    }
                    if(!outbound && !home) CHECK(latency==ticks-point);
                    CHECK(c.cool[int(b)]>=A::cooldown(b));
                    if(A::prone(b)){
                        CHECK(c.current()==B::Wake);
                        c.interrupt();
                        c.withdraw();
                        CHECK(c.current()==B::Wake);
                    }
                    while(c.tree){
                        CHECK(c.current()==B::Wake || c.current()==B::Return);
                        c.tick(false,false);
                        CHECK(++latency<=5000);
                    }
                    worst=std::max(worst,latency);

                    ++cases;
                }
                A blocked=a;
                blocked.configure({false});
                CHECK(!blocked.score(tree));
                for(int n=1;n<=ticks;++n){
                    CHECK(a.current()==b && a.phase()>=0 && a.phase()<1);
                    a.tick(!home || n==ticks,outbound?n==ticks:rim && (!home || n<ticks));
                }
                CHECK(a.cool[int(b)]>=A::cooldown(b));
                A probe;
                probe.activity(true);
                probe.cool[int(b)]=1;
                CHECK(!probe.score(tree));
                probe.update();
                CHECK(probe.score(tree)>0);
            }
            CHECK(!a.tree);
        }
        for(int i=1;i<A::count;++i) CHECK(seen[i]);
        std::printf("leaves=%d interruptions=%d worst_with_watchdog=%d ticks\n",A::count-1,cases,worst);
    }
    // A lasting leaf goes on until its time is up or anything at all asks for
    // the cat. A pose ends at once and a rhythm with its lap.
    static void naps(){
        for(auto& t:A::trees) for(int i=0;t.steps[i]!=B::None;++i){
            B b=t.steps[i];
            A a;
            a.tree=&t;
            a.step=i;
            a.start(b);
            const auto d=dwell(b);
            CHECK((a.nap>0)==(d.high>0));
            if(!a.nap) continue;
            int planned=a.nap;
            const int part=d.loops()?a.lapTicks:A::hz;
            CHECK(planned>=d.low*part && planned<=d.high*part);
            if(d.loops()) CHECK(planned%a.lapTicks==0);
            const bool rim=t.need==A::Bond;
            const B next=A::prone(b)?B::Wake:rim?B::Return:B::None;
            while(!a.dwelling()) a.tick(true,rim);
            CHECK(std::abs(a.phase()-d.at)<.01f && a.napping()==d.still());
            for(int cause=0;cause<5;++cause){
                A c=a;
                for(int n=0;n<A::hz/2;++n) c.tick(true,rim);
                CHECK(c.dwelling() && c.phase()==a.phase());
                if(d.loops()) CHECK(c.style().lap>=0 && c.style().lap<d.period);
                if(cause==0) c.activity();
                if(cause==1) c.interrupt();
                if(cause==2) c.configure({false});
                if(cause==4 && t.need!=A::Rest && t.need!=A::Work) continue; // music
                int ticks=0,length=c.length;
                while(c.current()==b){
                    c.tick(cause!=3,rim,cause==4);
                    CHECK(++ticks<=length+(d.loops()?c.lapTicks:0));
                }
                CHECK(c.current()==(cause<2 && rim?B::None:next));
            }
            int slept=0;
            while(a.current()==b){ a.tick(true,rim); ++slept; }
            CHECK(slept>=planned && slept<planned+1500);
        }
    }
    // Input never shortens a rest, and a pause in typing is not an invitation.
    static void rests(){
        A a;
        a.finish();
        int planned=a.wait;
        CHECK(planned>=30*A::hz);
        a.activity(true);
        CHECK(a.wait==planned);
        for(int i=0;i<planned+10*A::hz;++i){
            if(i%A::hz==0) a.activity();
            a.tick(true,false);
            CHECK(!a.tree);
        }
        float before=1e9f;
        for(auto o:{AutonomyOptions{true,true,true,1},{true,true,false,0},{true,true,false,1},{true,true,false,2}}){
            CHECK(A::rest(o)<before);
            before=A::rest(o);
        }
    }
    static void guards(){
        A a;
        for(auto& t:A::trees){
            if(t.steps[0]==B::TrackMouse){
                CHECK(!a.score(t));
                a.activity(true);
                CHECK(a.score(t)>0);
                for(int i=0;i<2400;++i) a.tick(false,false);
                CHECK(!a.score(t));
            }
            if(t.need==A::Bond){
                A c;
                c.configure({true,false});
                CHECK(!c.score(t));
                c.configure({});
                c.tree=&t;
                c.start(B::Approach);
                for(int i=0;i<2880;++i) c.tick(false,false);
                CHECK(c.current()==B::Return);
                for(int i=0;i<2880;++i) c.tick(false,true);
                CHECK(!c.tree);
            }
            A q;
            q.configure({true,true,true});
            if(t.need>=A::Play) CHECK(!q.score(t));
            q.tick(false,false,true);
            if(t.need==A::Work || t.need==A::Rest) CHECK(!q.score(t));
        }
        for(int i=0;i<24000;++i){
            if(i%20==0) a.activity(true);
            a.tick(true,false);
            CHECK(!a.tree);
        }
        A idle;
        int rests=0;
        for(int i=0;i<240*1800;++i){
            idle.tick(true,idle.current()>=B::Approach && idle.current()<=B::WaitPet);
            CHECK(idle.current()!=B::TrackMouse);
            if(idle.current()==B::Lie && idle.phase()==0) ++rests;
        }
        CHECK(rests>0);
        for(auto& t:A::trees) if(t.steps[0]==B::Lie){
            A c;
            c.tree=&t;
            c.start(B::Lie);
            int ticks=c.length;
            for(int i=0;i<ticks;++i) c.tick(true,false,true);
            CHECK(c.current()==B::Wake);
            c.reset();
            CHECK(c.current()==B::None);
        }
        A fast,slow;
        fast.personality({2,2,2,2,.5f});
        slow.personality({1,1,1,.5f,2});
        fast.start(B::Blink); slow.start(B::Blink);
        CHECK(fast.length<slow.length);
        fast.finish(); slow.finish();
        CHECK(fast.wait<slow.wait);
        for(auto& t:A::trees) if(t.need==A::Play) CHECK(fast.score(t)>slow.score(t));
        a.reset();
        CHECK(!a.tree && !a.mouse && a.phase()==0);
    }
    using Trace=std::vector<std::pair<int,int>>;
    static Trace replay(unsigned seed,int fps,int frequency=1,bool report=false){
        A a(seed);
        a.configure({true,true,false,frequency});
        Trace log;
        std::array<int,A::count> hits{};
        int repeats=0, roots=0, tick=0;
        B last=B::None;
        for(int frame=1;frame<=1800*fps;++frame){
            while(tick<frame*240/fps){
                if(tick%7200==0) a.activity(true);
                B b=a.current();
                bool rim=b>=B::Rub && b<=B::WaitPet;
                if(b==B::Approach && a.elapsed>=1119) rim=true;
                a.tick(b!=B::Return || a.elapsed>=811,rim,tick>=72000 && tick<86400);
                if(b!=a.current()){
                    log.emplace_back(tick,int(a.current()));
                    if(a.tree){
                        ++hits[int(a.current())];
                        if(!a.step){
                            ++roots;
                            repeats+=last==a.current();
                            last=a.current();
                        }
                    }
                }
                auto s=a.state();
                for(float v:{s.energy,s.sleepiness,s.curiosity,s.activity,s.boredom,s.mood,s.affinity})
                    CHECK(v>=0 && v<=1);
                ++tick;
            }
        }
        if(report){
            std::printf("1800s roots=%d consecutive=%d counts:",roots,repeats);
            for(int i=1;i<A::count;++i) std::printf(" %d",hits[i]);
            std::puts("");
        }
        CHECK(roots>(frequency==0?6:frequency==1?18:50) && repeats<=1+roots/10);
        return log;
    }
    // Which leaves an unattended cat picks, given its habit and its desk.
    static std::array<int,A::count> picks(B habit,bool keys){
        std::array<int,A::count> hits{};
        for(unsigned seed=1;seed<=12;++seed){
            A a(seed);
            a.configure({true,true,false,2});
            a.favour(habit);
            a.activity();
            B last=B::None;
            for(int i=0;i<1800*A::hz;++i){
                bool atRim=a.tree && a.tree->need==A::Bond && a.current()!=B::Approach;
                bool ready=a.current()!=B::Return || a.phase()>=.5f;
                a.tick(ready,atRim || (a.current()==B::Approach && a.phase()>=.5f),false,keys);
                if(a.current()!=last) ++hits[int(a.current())];
                last=a.current();
            }
        }
        return hits;
    }
    static void habits(){
        auto plain=picks(B::None,true),fond=picks(B::Knead,true),bare=picks(B::KeyPlay,false);
        std::printf("knead: usual %d, favoured %d\n",plain[int(B::Knead)],fond[int(B::Knead)]);
        CHECK(fond[int(B::Knead)]*2>plain[int(B::Knead)]*3);
        for(B b:{B::Type,B::KeyPlay,B::MousePlay}){
            CHECK(plain[int(b)]>0);
            CHECK(!bare[int(b)]);
        }
    }
    static void run(){
        withdrawal(); leaves(); naps(); rests(); guards(); habits();
        auto trace=replay(42,60,1,true);
        for(int fps:{24,30,90,120,144,165,240}) CHECK(trace==replay(42,fps));
        CHECK(trace!=replay(123,60));
        CHECK(replay(42,60,0).size()<trace.size());
        CHECK(replay(42,60,2).size()>trace.size());
    }
};
}
int main(){ paw::AutonomyTest::run(); }

