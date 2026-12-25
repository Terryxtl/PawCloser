#include "npr/workbench.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace paw;
using namespace paw::npr;
using B=Behavior;
using G=Gesture;
constexpr double tick=1./240;
// Height of a paw that holds the taskbar, seen from the body behind it.
constexpr float held=Bench::rim.y-Visit::stand.y+12;

static void check(bool ok,const char* what) {
    if(!ok) {std::fprintf(stderr,"interaction: %s\n",what);std::exit(1);}
}

static void response(G g,bool rim,int side) {
    Workbench desk;
    if(rim) desk.beckon({});
    for(int i=0;i<(rim?61:8);i++) desk.advance(.1);
    Workbench control=desk;
    check(desk.gesture({g,{side?.7:-.7,-.25}}),"gesture rejected");
    int active=0;
    float peak=0;
    for(int i=0;i<720;i++) {
        auto scene=desk.advance(tick);
        auto& p=scene.pose;
        if(desk.reacting()!=g) {
            if(active) break;
            continue;
        }
        ++active;
        for(int j=0;j<4;j++) {
            auto leg=LegIK(p,j);
            if(leg.limited || !std::isfinite(dot(leg.sole,leg.sole))) {
                std::fprintf(stderr,"gesture %d rim %d side %d tick %d leg %d\n",int(g),rim,side,active,j);
                check(false,"gesture outside IK reach");
            }
        }
        switch(g) {
        case G::Wave: peak=std::max(peak,p.articulation[side].presentPad); break;
        case G::Pinch: peak=std::max(peak,p.articulation[side].toe[0].curl-p.articulation[side].toe[1].curl);break;
        case G::ThumbsUp: peak=std::max(peak,p.blink);break;
        case G::Peace: peak=std::max(peak,std::abs(p.tilt));break;
        case G::Heart: peak=std::max(peak,scene.heart);break;
        case G::Fist: peak=std::max(peak,-p.ears[0]);break;
        case G::Pounce: peak=std::max(peak,p.paw[0].y-(rim?held:12));break;
        default: break;
        }
    }
    check(active>=240 && active<=408 && peak>.15f,"missing gesture response");
    for(int when:{1,active/2,active-1}) {
        Workbench run=control;
        run.gesture({g,{side?.7:-.7,-.25}});
        int elapsed=0;
        for(int n=0;n<720;n++) {
            auto scene=run.advance(tick);
            if(run.reacting()!=g) {
                if(elapsed) break;
                continue;
            }
            if(++elapsed==when) {
                if(rim) run.retreat();else run.beckon({});
            }
            check(scene.depart==(rim?1:0) && scene.close==(rim?1:0),"early departure");
        }
        check(elapsed==active,"truncated gesture");
        auto s=run.advance(.1);
        check(rim?s.close<1:s.depart>0,"failed to resume route");
    }
}

static void requests() {
    Workbench desk;
    desk.gesture({G::Wave});
    for(int i=0;i<8;i++) desk.advance(.1);
    check(desk.reacting()==G::Wave,"wave not started");
    desk.gesture({G::Fist});
    desk.gesture({G::Heart});
    Workbench stopped=desk;
    stopped.clearVision();
    for(int i=0;i<17;i++) {desk.advance(.1);stopped.advance(.1);}
    check(desk.reacting()==G::Heart && stopped.reacting()==G::None,"pending merge or revoke");
    desk.recover();
    check(desk.reacting()==G::None && !desk.approaching(),"recovery");
    desk.configure({false});
    for(int i=0;i<400;i++) {
        desk.advance(.1);
        check(desk.behavior()==B::None,"disabled");
    }
    desk.configure({});
    desk.setLive(true);
    for(int i=0;i<500;i++) {
        if(i%2) desk.tap();else desk.mouse({1,0});
        desk.advance(.1);
        check(desk.behavior()==B::None,"activity preemption");
    }
    desk.dragging(true);
    for(int i=0;i<50;i++) {
        desk.advance(.1);
        check(desk.behavior()==B::None,"drag");
    }
    desk.dragging(false);
    desk.setLive(false);
    desk.beckon({});
    for(int n=0;n<15;n++) desk.advance(.1);
    check(desk.gesture({G::Wave}),"request on route");
    bool waved=false;
    for(int n=0;n<65;n++) {
        desk.advance(.1);
        if(desk.reacting()==G::Wave) {
            check(desk.atRim(),"waved mid-step");
            waved=true;
        }
    }
    check(waved,"lost request on arrival");
}

// The cat stays for as long as someone plays with it, however the visit began,
// and goes home five seconds after they stop.
static void company() {
    constexpr int fps=60;
    for(int cat=0;cat<breedCount;cat++) for(int origin=0;origin<3;origin++) {
        Workbench desk;
        desk.seatNow(cat);
        desk.setLive(true);
        for(int i=0;i<fps;i++) desk.advance(1./fps);
        auto arrive=[&] {
            if(origin==0) desk.beckon({});
            if(origin==1) desk.gesture({G::Beckon,{}});
            if(origin==2) {desk.configure({});check(desk.rehearse(B::Rub),"no visit of its own");}
            for(int i=0;i<30*fps && !desk.atRim();i++) {
                desk.advance(1./fps);
                // Working with the mouse is no reason to turn back.
                if(origin==2 && desk.approaching()) desk.mouse({3,1});
            }
            check(desk.atRim(),"never arrived");
        };
        auto stay=[&](Workbench& run) {
            int n=0;
            while(run.atRim() && n<60*fps) {run.advance(1./fps);++n;}
            return double(n)/fps;
        };
        arrive();
        const Workbench ready=desk;
        if(origin<2) {
            double alone=stay(desk);
            check(alone>4.8 && alone<5.2,"wrong wait without company");
        }
        for(int how=0;how<2;how++) {
            Workbench run=ready;
            for(int i=0;i<60*fps;i++) {
                if(i%(4*fps)==0) {
                    if(how) check(run.gesture({G::Track,{.4,0}}),"track");
                    else run.play();
                }
                run.advance(1./fps);
                check(run.atRim(),"left in the middle of a game");
            }
            // The last move was four seconds before the end of the loop.
            double left=stay(run);
            check(left>.7 && left<1.3,"wrong wait after a game");
            for(int i=0;i<15*fps && run.away();i++) run.advance(1./fps);
            check(!run.away(),"never went home");
        }
        for(auto action:{G::Wave,G::Pet,G::Beckon}) {
            Workbench run=ready;
            for(int i=0;i<4*fps;i++) run.advance(1./fps);
            check(run.gesture({action}),"gesture at the rim");
            int waited=0;
            bool answered=action==G::Beckon;
            while(run.atRim() && waited<60*fps) {
                run.advance(1./fps);++waited;
                if(run.reacting()!=G::None) {answered=true;waited=0;}
                if(run.behavior()!=B::None) waited=0;
            }
            // Some cats enjoy being petted for longer.
            const double wait=5+(action==G::Pet?breeds[cat].linger:0);
            check(answered && std::abs(double(waited)/fps-wait)<.3,"wrong wait after a gesture");
        }
        // Sending it home works at once.
        Workbench sent=ready;
        sent.play();sent.retreat();
        check(!sent.atRim(),"ignored being sent home");
        for(int i=0;i<20*fps && sent.away();i++) sent.advance(1./fps);
        check(!sent.away(),"never came home");
    }
}

static void priority() {
    Workbench desk;
    desk.setLive(true);
    desk.configure({true,true,false,2});
    bool visited=false,tracked=false;
    for(int frame=0;frame<18000 && !visited;frame++) {
        desk.advance(.1);
        if(desk.behavior()!=B::Approach) continue;
        check(desk.listening() && desk.approaching(),"uninterruptible autonomous approach");
        desk.tap({{0,0},L"Esc"});
        check(!desk.approaching(),"ignored live activity");
        for(int i=0;i<110;i++) {
            auto s=desk.advance(.1);
            for(auto key:s.bench.press) check(!key.legend,"stale key after approach");
        }
        visited=true;
    }
    check(visited,"missing autonomous approach");
    for(int burst=0;burst<100 && !tracked;burst++) {
        desk.mouse({3,2});
        desk.aim({1,-1});
        for(int i=0;i<70;i++) {
            desk.advance(.1);
            if(desk.behavior()==B::TrackMouse) {
                tracked=true;
                desk.setLive(false);
                auto s=desk.advance(tick);
                check(!desk.followsPointer() && !s.pointer.x && !s.pointer.y,"revocation retained pointer");
                break;
            }
        }
    }
    check(tracked,"missing authorized tracking");
}

static void sleeping(Workbench desk) {
    auto start=desk.progress();
    Workbench control=desk;
    Workbench drag=desk;
    drag.dragging(true);
    drag.retreat();
    for(int i=0;i<50;i++) drag.advance(.1);
    check(drag.behavior()==B::Wake,"drag skipped wake");
    for(int i=0;i<35;i++) drag.advance(.1);
    check(drag.behavior()==B::None && !drag.approaching(),"drag failed to settle");
    Workbench stalled=desk,limited=desk;
    stalled.advance(8.);
    limited.advance(.1);
    check(stalled.progress()==limited.progress(),"unbounded frame catch-up");
    Workbench key=desk;
    key.setLive(true);
    key.tap({{0,0},L"Esc"});
    bool landed=false;
    for(int i=0;i<7*240;i++) {
        auto s=key.advance(tick);
        for(auto press:s.bench.press) {
            check(!press.legend,"delayed key disclosed after waking");
            if(press.drop) {
                check(key.behavior()==B::None,"key during sleep");
                landed=true;
            }
        }
    }
    check(landed,"lost tap during sleep");
    desk.gesture({G::Beckon,{.8,-.7}});
    bool awake=false;
    int feedback=0,delay=0;
    for(int i=1;i<=14*240;i++) {
        auto s=desk.advance(tick),reference=control.advance(tick);
        if(!feedback && s.pose.ears[0]>reference.pose.ears[0]+.01f) feedback=i;
        if(desk.behavior()==B::Wake) awake=true;
        if(!awake) check(desk.behavior()==B::Curl && desk.progress()>=start,"sleep cut short");
        if(!delay && s.depart>0) {
            check(awake && desk.behavior()==B::None,"left before awake");
            delay=i;
        }
        if(desk.atRim()) break;
    }
    check(desk.atRim() && delay>0 && feedback>0 && feedback<12,"sleep response");
    std::printf("sleep request: first ear %d ticks, departure %d ticks\n",feedback,delay);
}

// Standby may halve the frame rate only while nothing quick is moving.
static void standby() {
    Workbench quiet;
    quiet.setLive(true);
    for(int i=0;i<10;i++) quiet.advance(.1);
    check(quiet.calm(),"restless standby");
    for(int event=0;event<6;event++) {
        Workbench desk=quiet;
        switch(event) {
        case 0: desk.tap(); break;
        case 1: desk.mouse({4,0}); break;
        case 2: desk.beckon({}); break;
        case 3: desk.gesture({G::Wave}); break;
        case 4: desk.gesture({G::Track,{.8,0}}); break;
        case 5: desk.dragging(true); break;
        }
        check(!desk.calm(),"calm after an event");
        bool settled=false;
        for(int i=0;i<40*240 && !settled;i++) {
            if(i==240) desk.dragging(false);
            auto s=desk.advance(tick);
            settled=desk.calm();
            if(settled) check(!s.depart && !s.grip && !s.bench.press[0].drop && !s.bench.press[1].drop,"calm in motion");
        }
        check(settled,"never settled");
    }
    // Bound the pose change across one standby frame. Autonomous behaviors
    // keep interrupting the calm.
    Workbench desk;
    desk.setLive(true);
    desk.configure({});
    int calm=0;
    constexpr int frames=1800*30;
    float paws=0,head=0;
    auto before=desk.advance(1./30);
    for(int i=0;i<frames;i++) {
        bool was=desk.calm();
        auto s=desk.advance(1./30);
        if(was && desk.calm()) {
            ++calm;
            auto& a=before.pose;
            auto& b=s.pose;
            for(int j=0;j<4;j++) paws=std::max(paws,std::sqrt(dot(a.paw[j]-b.paw[j],a.paw[j]-b.paw[j])));
            for(float d:{a.yaw-b.yaw,a.nod-b.nod,a.tilt-b.tilt,a.hip-b.hip,(a.lean-b.lean)/60,(a.balance-b.balance)/60})
                head=std::max(head,std::abs(d));
        }
        before=s;
    }
    std::printf("standby %.1f%% of 1800s, paw %.4f, head %.4f rad per calm frame\n",100.*calm/frames,paws,head);
    check(calm>frames*3/4 && paws<.01f && head<.03f,"visible motion at the standby rate");
}

// Without the demonstration only the user works the keys and the mouse. The
// cat mostly just sits there, at every activity level.
static void unattended() {
    for(bool live:{false,true}) for(int frequency=0;frequency<3;frequency++) {
        Workbench desk(5+frequency);
        desk.show(live?Demo::Keys:Demo::Rest);
        desk.setLive(live);
        desk.configure({true,true,false,frequency});
        for(int i=0;i<10;i++) desk.advance(.1);
        int still=0,starts=0;
        B last=B::None;
        constexpr int frames=1800*30;
        for(int i=0;i<frames;i++) {
            auto s=desk.advance(1./30);
            check(!s.grip && !s.bench.press[0].drop && !s.bench.press[1].drop,"worked without the user");
            B b=desk.behavior();
            starts+=b!=last && last==B::None;
            last=b;
            still+=desk.calm();
        }
        std::printf("unattended live %d frequency %d: %d sequences, still %.1f%%\n",live,frequency,starts,100.*still/frames);
        check(starts>3 && still>frames*(frequency==2?.4:.75),"restless");
    }
}

// Record the actual desk once per second, including the travel and withdrawal
// time absent from the scheduler-only tests.
static std::vector<int> observe(int fps) {
    // The demonstration at the liveliest setting reaches every leaf.
    Workbench desk(3);
    desk.configure({true,true,false,2});
    std::vector<int> trace;
    std::array<int,int(B::Count)> counts{};
    B last=B::None;
    int starts=0,visits=0;
    for(int second=0;second<1800;second++) {
        Scene s;
        for(int i=0;i<fps;i++) {
            s=desk.advance(1./fps);
            B b=desk.behavior();
            if(b==last) continue;
            last=b;
            if(b==B::None) continue;
            ++starts;
            if(b==B::Rub) {check(desk.atRim(),"rub without rim");++visits;}
            if(++counts[int(b)]==1 && b==B::Curl && fps==240) sleeping(desk);
        }
        trace.insert(trace.end(),{int(last),int(10000*desk.progress()),int(100*s.depart),
                                  int(100*s.pose.paw[0].y),int(100*s.pose.yaw)});
    }
    if(fps==240) {
        std::printf("workbench 1800s: %d actions, %d visits, counts",starts,visits);
        for(size_t i=1;i<counts.size();i++) std::printf(" %d",counts[i]);
        std::puts("");
    }
    check(starts>100 && visits>0 && counts[int(B::Curl)]>0,"starved tree");
    check(!counts[int(B::TrackMouse)],"unconsented tracking");
    return trace;
}
// An argument picks one part, so they can run side by side.
int main(int argc,char** argv) {
    const int only=argc>1?std::atoi(argv[1]):-1;
    auto part=[&](int k) {return only<0 || only==k;};
    if(part(0)) {
        for(int i=int(G::Wave);i<int(G::Count);i++)
            for(bool rim:{false,true}) for(int side:{0,1}) response(G(i),rim,side);
        requests();
        priority();
        standby();
    }
    if(part(1)) unattended();
    if(part(4)) company();
    for(int k=0;k<2;k++) if(part(2+k)) {
        auto trace=observe(240);
        for(int fps:k?std::array<int,3>{120,144,165}:std::array<int,3>{30,60,0})
            if(fps) check(observe(fps)==trace,"different refresh-rate trajectory");
    }
}
