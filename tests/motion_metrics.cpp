// MotionMetrics reports each kind of fault and nothing else, and the clips of
// the review tool are clean.
#include "../src/npr/motion_metrics.hpp"
#include "../tools/clips.hpp"
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <stdexcept>

using namespace paw::npr;
using Fault=MotionMetrics::Fault;

static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
// The seat, or with s>1 a stance in mid walk, stamped as a frame at 60 Hz.
static Scene posed(float s=0) {
    Scene scene;
    Route::sample(scene,s);
    return scene;
}
using Edit=std::function<void(Scene&,int)>;
static MotionMetrics::Report play(const Scene& base,int frames,const Edit& edit) {
    MotionMetrics metrics;
    for(int i=0;i<frames;i++) {
        Scene s=base;
        s.clock=i/60.;
        edit(s,i);
        metrics.add(s);
    }
    return metrics.report();
}
static void only(const char* what,const MotionMetrics::Report& r,Fault fault,int first=-1) {
    std::printf("%s: %s %d from frame %d\n",what,MotionMetrics::names[fault],r.faults[fault],r.first[fault]);
    for(int f=0;f<MotionMetrics::count;f++) if(f!=fault && r.faults[f]) {
        std::printf("also %s %d from frame %d\n",MotionMetrics::names[f],r.faults[f],r.first[f]);
        check(false,"a scene triggered more than its own fault");
    }
    check(r.faults[fault]>0,"a fault went unnoticed");
    check(first<0 || r.first[fault]==first,"a fault was reported at the wrong frame");
}
static void clean(const char* what,const MotionMetrics::Report& r) {
    for(int f=0;f<MotionMetrics::count;f++) if(r.faults[f]) {
        std::printf("%s: %s %d from frame %d\n",what,MotionMetrics::names[f],r.faults[f],r.first[f]);
        check(false,"a sound scene was reported");
    }
}
static void lift(Scene& s,float by) {
    for(auto& paw:s.pose.paw) paw.y+=by;
}

static void broken() {
    const float nan=std::numeric_limits<float>::quiet_NaN();
    only("NaN paw",play(posed(),20,[&](Scene& s,int i) {if(i==10) s.pose.paw[0].x=nan;}),Fault::Broken,10);
    // The turn of the head moves no joint that is watched.
    only("NaN head turn",play(posed(),20,[&](Scene& s,int i) {if(i==10) s.pose.yaw=nan;}),Fault::Broken,10);
    only("NaN tail",play(posed(),20,[&](Scene& s,int i) {if(i==10) s.pose.tail[3].curl=nan;}),Fault::Broken,10);
    only("NaN root",play(posed(),20,[&](Scene& s,int i) {if(i==10) s.root.origin.x=nan;}),Fault::Broken,10);
}
static void slid() {
    only("slid paw",play(posed(),40,[](Scene& s,int i) {if(i>=20) s.pose.paw[2].x+=.3f;}),Fault::Slid,20);
    // Below the slip limit from one frame to the next, but not over a second.
    const auto creep=play(posed(),60,[](Scene& s,int i) {s.pose.paw[2].x+=.02f*i;});
    only("creeping paw",creep,Fault::Slid);
    check(creep.slide>1,"the whole creep was not measured");
    clean("lifted paw",play(posed(),60,[](Scene& s,int i) {
        s.pose.paw[2].y+=10;
        s.pose.paw[2].x+=.1f*i;
    }));
    // The turntable walks on the spot: the way gone is kept beside the pose.
    const auto treadmill=[](bool told) {
        return [told](Scene& s,int i) {
            for(auto& paw:s.pose.paw) paw.z-=.5f*i;
            if(told) s.pose.distance=.5*i;
        };
    };
    clean("treadmill",play(posed(),30,treadmill(true)));
    check(play(posed(),30,treadmill(false)).faults[Fault::Slid]>0,"paws dragged along the floor went unnoticed");
}
static void jumped() {
    const auto head=[](Scene& s,int i) {if(i>=20) s.pose.neck.y+=50;};
    const auto r=play(posed(),40,head);
    only("jumping head",r,Fault::Jumped,20);
    check(r.faults[Fault::Jumped]==1,"one jump was counted more than once");
}
static void stretched() {
    only("leg out of reach",play(posed(),30,[](Scene& s,int) {s.pose.paw[0].z+=300;}),Fault::Stretched,0);
}
static void unsupported() {
    // All four paws off the floor leave the seat on its haunches alone, ahead of which the weight lies.
    const auto seat=play(posed(),60,[](Scene& s,int) {lift(s,10);});
    only("seat without paws",seat,Fault::Unsupported);
    check(seat.first[Fault::Unsupported]>=15,"no patience for a step");
    // Standing, nothing at all bears the weight.
    const Scene stance=posed(1.5f);
    Scene raised=stance;
    lift(raised,8);
    const Support none(raised);
    check(none.grounded,"the stance should be on the floor");
    for(float l:none.load) check(l==0,"the raised stance still has a contact");
    only("stance in mid air",play(stance,60,[](Scene& s,int) {lift(s,8);}),Fault::Unsupported);
    clean("a short hop",play(stance,60,[](Scene& s,int i) {if(i>=20 && i<32) lift(s,8);}));
    clean("two hops either side of a gap",play(stance,60,[](Scene& s,int i) {
        if(i>=18 && i<42) lift(s,8);
        if(i>=30) s.clock+=1;
    }));
}
static void gapsAndLeaps() {
    const auto moved=[](Scene& s,int i) {if(i>=20) {s.pose.neck.y+=50;s.pose.paw[2].x-=3;}};
    clean("clock gap",play(posed(),40,[&](Scene& s,int i) {moved(s,i);if(i>=20) s.clock+=.5;}));
    clean("clock running back",play(posed(),40,[&](Scene& s,int i) {moved(s,i);if(i>=20) s.clock-=10;}));
    clean("another cat",play(posed(),40,[&](Scene& s,int i) {moved(s,i);if(i>=20) s.cat=1;}));
    const auto wild=[](Scene& s,int i) {
        lift(s,20);
        s.pose.paw[0].z+=300;
        s.pose.neck.y+=(i%2)*80.f;
    };
    clean("leap",play(posed(),60,[&](Scene& s,int i) {wild(s,i);s.root.origin.y=60;}));
    clean("taskbar",play(posed(),60,[&](Scene& s,int i) {wild(s,i);s.perched=true;}));
    // Landing from a leap is not a jump of the joints.
    clean("landing",play(posed(),40,[](Scene& s,int i) {if(i<20) s.root.origin.y=60;}));
    const auto nan=play(posed(),20,[](Scene& s,int i) {
        s.root.origin.y=60;
        if(i==5) s.pose.paw[1].y=std::numeric_limits<float>::quiet_NaN();
    });
    only("NaN in a leap",nan,Fault::Broken,5);
}

// Known faults of the drawn moves themselves, seen on the authored animation as
// well. Between the seat and four legs, paws of one side, both hind paws or for
// a few frames all four leave the floor with the trunk still up: in the steps
// of the lie-down and the rise, and in the rise from the seat. Only there, and
// only briefly, may these clips lose their support.
static constexpr const char* hops[]={"lie","wake","stretch","crawl","call","visit","chaos:1","chaos:2","chaos:3"};
constexpr int longest=10;  // frames past the patience of the metric

static bool excused(const std::string& name) {
    for(auto* clip:hops) if(name==clip) return true;
    return false;
}
static bool judge(const std::string& name) {
    const auto clip=record(name);
    MotionMetrics metrics;
    const bool known=excused(name);
    int before=0,run=0,worst=0,steady=0;
    for(auto& s:clip) {
        metrics.add(s);
        const int now=metrics.report().faults[Fault::Unsupported];
        run=now>before?run+1:0;
        worst=std::max(worst,run);
        if(now>before && !(s.pose.chest>.2f && s.pose.chest<.98f)) ++steady;
        before=now;
    }
    const auto& r=metrics.report();
    bool ok=true;
    for(int f=0;f<MotionMetrics::count;f++) if(r.faults[f] && !(f==Fault::Unsupported && known && worst<=longest && !steady)) {
        std::printf("%s: %s %d from frame %d\n",name.c_str(),MotionMetrics::names[f],r.faults[f],r.first[f]);
        ok=false;
    }
    if(ok && before) std::printf("%s: known hop, %d frames, longest %d\n",name.c_str(),before,worst);
    return ok;
}

int main(int argc,char** argv) {
    if(argc>1 && !std::strcmp(argv[1],"faults")) {
        for(float s:{0.f,1.5f}) clean("still scene",play(posed(s),120,[](Scene&,int) {}));
        broken();
        slid();
        jumped();
        stretched();
        unsupported();
        gapsAndLeaps();
        return 0;
    }
    const int part=argc>1?std::atoi(argv[1]):0,parts=argc>2?std::atoi(argv[2]):1;
    auto names=library();
    for(const char* extra:{"chaos:1","chaos:2","chaos:3"}) names.push_back(extra);
    int measured=0;
    bool failed=false;
    for(size_t n=size_t(part);n<names.size();n+=size_t(parts),++measured) failed=!judge(names[n]) || failed;
    std::printf("part %d of %d, %d clips\n",part,parts,measured);
    check(!failed,"a clip has a motion fault");
}
