// Everything with a memory or a chance between the authored pose and the bones:
// support, the join of two actions, the springs of the trunk and the neck, the
// gait, and the desk as a whole, which must keep every paw where it was drawn.
#include "../src/npr/stage.hpp"
#include <cstdio>
#include <cstring>
#include <random>
#include <stdexcept>
#include <vector>

using namespace paw::npr;
using paw::Behavior;

static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static constexpr float tick=1.f/240;
static float length(Vec v) {return std::sqrt(dot(v,v));}
static bool same(Vec a,Vec b) {return a.x==b.x && a.y==b.y && a.z==b.z;}
static Scene posed(float s=0) {
    Scene scene;
    Route::sample(scene,s);
    return scene;
}
// Stands level with the paws at the corners of a rectangle about `middle`,
// measured from the centre of weight.
static Scene square(float x=0,float z=0,float halfWidth=40,float halfDepth=70) {
    Scene scene;
    auto& p=scene.pose;
    p.chest=p.head=p.reach=1;
    p.hip=p.shoulder=.82f;
    const Vec m=Mass(p).center();
    for(int i=0;i<4;i++) p.paw[i]={m.x+x+(i%2?halfWidth:-halfWidth),i<2?12.f:11.f,m.z+z+(i<2?halfDepth:-halfDepth)};
    return scene;
}
static float total(const Support& s) {
    float sum=0;
    for(float l:s.load) sum+=l;
    return sum;
}
static bool touching(const Support& s) {
    for(float t:s.touch) if(t>.01f) return true;
    return false;
}
static void sane(const Support& s) {
    for(float l:s.load) check(std::isfinite(l) && l>-2.e-5f && l<1.001f,"a load is out of range");
    check(std::isfinite(s.off.x) && std::isfinite(s.off.z),"the centre of pressure is not a number");
}

// --- Support -----------------------------------------------------------------

static void stances() {
    const Support level(square());
    std::printf("square: loads %.3f %.3f %.3f %.3f, off %.3f\n",level.load[0],level.load[1],level.load[2],level.load[3],length(level.off));
    check(level.grounded,"a standing cat is on the floor");
    for(int i=0;i<4;i++) check(std::abs(level.load[i]-.25f)<.005f,"a square stance should share the weight evenly");
    check(length(level.off)<.2f,"the pressure of a square stance should lie under the weight");
    // The centre of pressure follows the weight wherever it is inside the paws.
    const Support moved(square(12,25));
    std::printf("shifted square: off %.3f %.3f\n",moved.off.x,moved.off.z);
    check(length(moved.off)<1,"the pressure should still reach the weight");

    // Weight outside the rectangle: off points from the pressure to the weight.
    const Support right(square(60,0)),left(square(-60,0)),front(square(0,100)),back(square(0,-100));
    std::printf("paws aside: off.x %.1f / %.1f, ahead or behind: off.z %.1f / %.1f\n",right.off.x,left.off.x,front.off.z,back.off.z);
    check(right.off.x<-10 && left.off.x>10 && front.off.z<-10 && back.off.z>10,"off does not point at the weight");
    for(const auto* s:{&right,&left,&front,&back}) {sane(*s);check(std::abs(total(*s)-1)<1.e-3f,"loads should sum to one");}
}
// One and two contacts, also on the same spot.
static void few() {
    int cases=0;
    float worst=0;
    for(int keep=1;keep<16;keep++) {
        int n=0;
        for(int i=0;i<4;i++) n+=(keep>>i)&1;
        if(n>2) continue;
        for(int coincide=0;coincide<2;coincide++) {
            Scene s=square();
            for(int i=0;i<4;i++) {
                if(coincide) {s.pose.paw[i].x=0;s.pose.paw[i].z=0;}
                if(!((keep>>i)&1)) s.pose.paw[i].y+=20;
            }
            const Support support(s);
            sane(support);
            check(std::abs(total(support)-1)<1.e-3f,"one or two paws should bear everything");
            for(int i=0;i<4;i++) if(!((keep>>i)&1)) check(support.load[i]==0,"a lifted paw bears weight");
            worst=std::max(worst,length(support.off));
            ++cases;
        }
    }
    std::printf("one or two paws: %d cases, largest off %.1f\n",cases,worst);
}
static void lifting() {
    for(int paw=0;paw<4;paw++) {
        Scene s=square(8,10);
        std::array<float,Support::count> last=Support(s).load;
        const float first=last[paw];
        float jump=0;
        for(int k=1;k<=800;k++) {
            s.pose.paw[paw].y=(paw<2?12.f:11.f)+k*.005f;
            const Support support(s);
            sane(support);
            check(std::abs(total(support)-1)<1.e-3f,"loads should sum to one while a paw lifts");
            for(int i=0;i<Support::count;i++) jump=std::max(jump,std::abs(support.load[i]-last[i]));
            last=support.load;
        }
        std::printf("lifting paw %d: %.3f to %.3f, largest change per .005 units %.4f\n",paw,first,last[paw],jump);
        check(first>.05f && last[paw]==0,"a lifted paw was not unloaded");
        check(jump<.02f,"the loads jump as a paw lifts");
    }
    // A paw pressing a key rests on it, higher than the floor.
    Scene s=square();
    s.pose.paw[0].y=32;
    check(Support(s).load[0]==0,"a paw in the air bears nothing");
    s.pose.articulation[0].support=20;
    check(Support(s).load[0]>.2f,"a paw resting on a key bears weight");
}
static void jumpsAndSeat() {
    Scene s=posed();
    const Support seat(s);
    const float haunches=seat.load[Support::Haunch]+seat.load[Support::Haunch+1];
    std::printf("seat: paws %.2f %.2f, haunches %.2f\n",seat.fore(),seat.hind(),haunches);
    check(haunches>.15f && haunches<.85f && seat.fore()>.1f,"the seat is shared by the haunches and the paws");
    s.root.origin.y=40;
    const Support air(s);
    check(!air.grounded && total(air)==0 && !touching(air) && length(air.off)==0,"nothing holds a cat in a jump");
}
// Recorded walks, jumps and behaviours, not made up poses.
static void realSupport(const std::vector<Scene>& scenes) {
    int grounded=0,airborne=0,free=0;
    for(const auto& s:scenes) {
        const Support support(s);
        sane(support);
        if(!support.grounded) {++airborne;check(total(support)==0,"a jumping cat has a load");continue;}
        ++grounded;
        if(touching(support)) check(std::abs(total(support)-1)<2.e-3f,"loads of a grounded cat should sum to one");
        else {++free;check(total(support)==0 || std::abs(total(support)-1)<2.e-3f,"loads are neither none nor whole");}
    }
    std::printf("recorded: %d grounded frames (%d with no contact at all), %d in a jump\n",grounded,free,airborne);
    check(grounded>3000 && airborne>50,"the recording lacks walks or jumps");
}

// --- Inertialization ---------------------------------------------------------

struct Line {float Posture::* channel;float base,before,after;const char* name;};
static void joins() {
    constexpr Line lines[]={
        {&Posture::hip,.5f,.6f,-.3f,"hip"},{&Posture::lean,8,40,-20,"lean"},{&Posture::nod,.1f,.8f,-.6f,"nod"},
        {&Posture::yaw,0,.5f,1.5f,"yaw"},{&Posture::squash,.1f,-.2f,.3f,"squash"}};
    constexpr int join=240,end=join+240;
    for(const auto& line:lines) {
        Inertialization blend;
        std::vector<float> authored,out;
        for(int n=0;n<end;n++) {
            Posture p;
            p.*line.channel=line.base+(n-join)*tick*(n<join?line.before:line.after);
            blend.tick(p,n<join?0:1,tick);
            authored.push_back(p.*line.channel);
            blend.apply(p);
            out.push_back(p.*line.channel);
        }
        const float change=std::abs(line.after-line.before);
        float step=0,peak=0;
        for(int n=2;n<end;n++) step=std::max(step,std::abs(out[n]-2*out[n-1]+out[n-2])/tick);
        for(int n=0;n<end;n++) peak=std::max(peak,std::abs(out[n]-authored[n]));
        const int later=join+120;
        const float left=std::abs(out[later]-authored[later]),speed=(out[later]-out[later-1])/tick;
        std::printf("join of %s: largest velocity step %.1f%% of the change, offset %.4f at most, %.5f after .5 s\n",
                    line.name,100*step/change,peak,left);
        check(step<.15f*change,"the velocity steps at a join");
        check(peak>.01f*change,"the old motion did not carry on");
        check(left<.05f*peak && std::abs(speed-line.after)<.03f*change,"the offset has not died away");
    }
}
static Posture wavy(int n) {
    Posture p;
    const float t=n*tick;
    p.hip=.4f+.2f*std::sin(7*t);p.shoulder=.3f*std::sin(3*t);p.lean=9*std::sin(11*t);p.nod=.2f*std::sin(5*t);
    p.yaw=std::sin(2*t);p.twist=.3f*std::cos(9*t);p.neck={3*std::sin(6*t),std::cos(4*t),2*std::sin(8*t)};
    p.ears={std::sin(13*t),std::cos(17*t)};
    return p;
}
static void untouched() {
    constexpr float Posture::* channels[]={&Posture::hip,&Posture::shoulder,&Posture::lean,&Posture::nod,&Posture::yaw,&Posture::twist};
    Inertialization blend;
    for(int n=0;n<600;n++) {
        Posture p=wavy(n),out=p;
        blend.tick(p,3,tick);
        blend.apply(out);
        for(auto k:channels) check(out.*k==p.*k,"one action alone was altered");
        check(same(out.neck,p.neck) && out.ears==p.ears,"one action alone moved the neck or the ears");
    }
    // Two joins on neighbouring ticks still leave no step, and paws are left out.
    Inertialization twice;
    float last[2]{},step=0;
    for(int n=0;n<360;n++) {
        Posture p;
        p.lean=(n-240)*tick*(n<240?40.f:-20.f);
        p.paw[0].x=n<240?0.f:30.f;
        twice.tick(p,n<240?0:n==240?1:2,tick);
        twice.apply(p);
        check(p.paw[0].x==(n<240?0.f:30.f),"a paw was smoothed");
        const float speed=n?(p.lean-last[0])/tick:0;
        if(n>2) step=std::max(step,std::abs(speed-last[1]));
        last[0]=p.lean;last[1]=speed;
    }
    std::printf("two joins in a row: velocity step %.1f of a change of 60\n",step);
    check(step<9,"the velocity steps at a second join");
}

// --- Springs of the trunk and the neck ---------------------------------------

struct Swinging {float lag,past,rest,cruise;};
// Starts, walks at 240 units a second and stops, along the given axis.
static Swinging drive(float tension,Vec axis) {
    BodyDynamics body;
    Scene s=posed(1.5f);
    s.root={{0,0,0},0};
    float gone=0;
    Swinging r{0,0,0,0};
    for(int n=0;n<240*5;n++) {
        const float t=n*tick,speed=240*std::clamp(std::min((t-1)/.25f,(2.25f-t)/.25f),0.f,1.f);
        gone+=speed*tick;
        s.root.origin=axis*gone;
        body.tick(s,true,tension,tension,tick);
        Posture p=s.pose;
        body.apply(p);
        const float d=axis.z?p.lean-s.pose.lean:p.balance-s.pose.balance;
        if(t>1 && t<1.3f) r.lag=std::min(r.lag,d);
        if(t>2 && t<2.6f) r.past=std::max(r.past,d);
        if(t>1.9f && t<2) r.cruise=std::max(r.cruise,std::abs(d));
        if(t>4) r.rest=std::max(r.rest,std::abs(d));
    }
    return r;
}
static void springs() {
    for(Vec axis:{Vec{0,0,1},Vec{1,0,0}}) {
        const Swinging loose=drive(0,axis),usual=drive(MuscleTension::rest,axis),tense=drive(1,axis);
        std::printf("trunk along %c: lags %.2f, swings past %.2f, steady %.3f, at rest %.4f; past when loose %.2f, tense %.2f\n",
                    axis.z?'z':'x',usual.lag,usual.past,usual.cruise,usual.rest,loose.past,tense.past);
        check(usual.lag<-.3f,"the trunk does not lag at a start");
        check(usual.past>.3f,"the trunk does not swing past at a stop");
        check(usual.cruise<.15f && usual.rest<.01f,"the trunk does not come to rest");
        check(tense.past<.7f*loose.past && -tense.lag<.7f*-loose.lag,"tense muscles should swing less");
    }
}
static void violent() {
    BodyDynamics body;
    std::mt19937 rng(3);
    auto draw=[&](float a) {return a*(int(rng()%2001)-1000)/1000.f;};
    Scene s=posed(1.5f);
    const Posture base=s.pose;
    float lean=0,balance=0,hips=0,twist=0,lift=0;
    for(int n=0;n<240*6;n++) {
        // Thrown about the floor, then only up and down: the push is capped as a whole.
        if(n<240*4) {
            s.root={{draw(600),0,draw(600)},draw(3)};
            s.pose.twist=base.twist+draw(1);
        } else {
            s.root={{0,0,0},0};
            s.pose.twist=base.twist;
            s.pose.hip=base.hip+draw(.5f);
            s.pose.shoulder=base.shoulder+draw(.5f);
        }
        body.tick(s,true,0,0,tick);
        Posture p=base;
        body.apply(p);
        lean=std::max(lean,std::abs(p.lean-base.lean));
        balance=std::max(balance,std::abs(p.balance-base.balance));
        hips=std::max(hips,std::abs(p.hipShift-base.hipShift));
        twist=std::max(twist,std::abs(p.twist-base.twist));
        lift=std::max({lift,std::abs(p.hip-base.hip),std::abs(p.shoulder-base.shoulder)});
    }
    std::printf("violent input: lean %.2f, balance %.2f, hips %.2f, twist %.3f, lift %.3f\n",lean,balance,hips,twist,lift);
    check(lean<6 && balance<4 && hips<8 && twist<.1f && lift>.001f && lift<.08f,"a violent input is not held in bounds");
    // A cut only lets the springs come to rest, however far the cat has gone.
    float left=0;
    for(int n=0;n<480;n++) {
        s.root={{draw(600),0,draw(600)},0};
        body.tick(s,false,0,0,tick);
        Posture p=base;
        body.apply(p);
        if(n>400) left=std::max({left,std::abs(p.lean-base.lean),std::abs(p.balance-base.balance)});
    }
    check(left<.01f,"a jump cut still pushes the springs");
}
static Vec skull(const Posture& p) {return HeadFrame(p).origin;}
static void neck() {
    const Posture stance=posed(1.5f).pose;
    const float beat=240.f/Route::strideTicks(1,false);
    // Sway of the shoulders, and the turns and nods the head makes itself.
    HeadStabilizer walking,still,gaze,stopping;
    float low=1e9f,high=-1e9f,lowHeld=1e9f,highHeld=-1e9f,kept=0,after=0;
    for(int n=0;n<240*6;n++) {
        const float t=n*tick,swing=std::sin(2*pi*beat*t);
        Posture p=stance;
        p.balance+=6*swing;
        walking.tick(p,true,.55f,tick);
        Posture held=p;
        walking.apply(held);
        still.tick(p,false,.55f,tick);
        Posture quiet=p;
        still.apply(quiet);
        check(same(quiet.neck,p.neck),"the neck moved without a walk");
        stopping.tick(p,t<3,.55f,tick);
        Posture eased=p;
        stopping.apply(eased);
        if(t>5) after=std::max(after,length(eased.neck-p.neck));
        Posture turning=stance;
        turning.yaw+=.6f*swing;turning.nod+=.2f*swing;turning.tilt+=.3f*swing;
        gaze.tick(turning,true,.55f,tick);
        Posture looked=turning;
        gaze.apply(looked);
        kept=std::max(kept,length(looked.neck-turning.neck));
        if(t<3) continue;
        low=std::min(low,skull(p).x);high=std::max(high,skull(p).x);
        lowHeld=std::min(lowHeld,skull(held).x);highHeld=std::max(highHeld,skull(held).x);
    }
    const float free=.5f*(high-low),held=.5f*(highHeld-lowHeld);
    std::printf("skull at %.2f Hz: swings %.2f free and %.2f held, %.4f against its own turns, %.4f after the walk\n",beat,free,held,kept,after);
    check(free>2 && held<.5f*free,"the walk is not taken out of the head");
    check(kept<.001f,"the neck fights the turns and nods of the head");
    check(after<.05f,"the correction stays after the walk");
}

// --- Balance, tension, gait ---------------------------------------------------

static void balance() {
    for(int b:{0,5}) {
        const Breed& breed=breeds[b];
        Trip trip;
        BalanceController control;
        double plain=0,leant=0;
        int walked=0;
        bool called=true;
        for(int n=0;n<240*40;n++) {
            trip.travel(called,breed);
            if(trip.move==Trip::Move::Rim) called=false;
            if(!called && !trip.away()) break;
            Scene s;
            trip.pose(s,breed);
            control.tick(Support(trip.walking()?trip.later(BalanceController::foresight,breed):s),tick);
            if(!trip.walking()) continue;
            Scene corrected=s;
            control.apply(corrected.pose);
            for(int i=0;i<4;i++) check(same(corrected.pose.paw[i],s.pose.paw[i]),"balance moved a paw");
            plain+=length(Support(s).off);
            leant+=length(Support(corrected).off);
            ++walked;
        }
        std::printf("balance, cat %d: mean off %.3f drawn, %.3f leaning, %d ticks of walking\n",b,plain/walked,leant/walked,walked);
        check(walked>800 && !trip.away(),"the walk did not happen");
        check(leant<.93*plain,"leaning does not bring the weight over the paws");
    }
}
static float tensed(Behavior action,const Support& support,float attention=0,bool walking=false) {
    MuscleTension m;
    for(int n=0;n<240*4;n++) m.tick(support,action,attention,walking,tick);
    for(float v:{m.trunk(),m.neck(),m.chest(),m.pelvis()}) check(v>=0 && v<=1,"tension out of range");
    check(m.slack()>.5f && m.slack()<1.5f,"slack out of range");
    return m.trunk();
}
static void muscles() {
    const Support seat(posed());
    Scene s=posed();
    s.root.origin.y=40;
    const Support air(s);
    for(int b=0;b<int(Behavior::Count);b++) tensed(Behavior(b),seat);
    const float sleep=tensed(Behavior::Curl,seat),rest=tensed(Behavior::None,seat),pounce=tensed(Behavior::Pounce,seat);
    const float walk=tensed(Behavior::None,seat,0,true),jump=tensed(Behavior::None,air);
    std::printf("tension: asleep %.2f, rest %.2f, walk %.2f, pounce %.2f, jump %.2f\n",sleep,rest,walk,pounce,jump);
    check(sleep<rest-.1f && rest<walk && walk<pounce && jump>.8f,"effort and tension disagree");

    MuscleTension m,alert;
    for(int n=0;n<960;n++) alert.tick(seat,Behavior::None,1,false,tick);
    for(int n=0;n<960;n++) m.tick(seat,Behavior::None,0,false,tick);
    check(alert.neck()>m.neck()+.2f && alert.trunk()==m.trunk(),"attention should stiffen the neck alone");
    const float slack=m.slack(),low=m.trunk();
    int up=0,down=0;
    while(m.trunk()<.5f*(low+pounce) && up<2400) {m.tick(seat,Behavior::Pounce,0,false,tick);++up;}
    for(int n=0;n<960;n++) m.tick(seat,Behavior::Pounce,0,false,tick);
    check(m.slack()<slack,"a tense cat should be less loose");
    while(m.trunk()>.5f*(low+pounce) && down<2400) {m.tick(seat,Behavior::None,0,false,tick);++down;}
    std::printf("tension: halfway up in %.0f ms, halfway down in %.0f ms\n",up*1000*tick,down*1000*tick);
    check(up<2400 && down<2400 && down>2*up,"muscles should set faster than they let go");
    // The pair of legs under the most weight strains the most.
    MuscleTension front;
    const Support forward(square(0,-55));
    for(int n=0;n<960;n++) front.tick(forward,Behavior::None,0,false,tick);
    std::printf("weight forward: fore load %.2f, hind %.2f, chest %.2f, pelvis %.2f\n",forward.fore(),forward.hind(),front.chest(),front.pelvis());
    check(forward.fore()>.6f && front.chest()>front.pelvis(),"the loaded pair should strain");
}
static void gait() {
    for(float bend=-2;bend<=2;bend+=.25f) for(float side:{-1.f,0.f,1.f}) for(bool fore:{false,true}) {
        const GaitAdaptation a(1,bend,side,fore);
        check(a.reach==0 && a.lift==1 && a.sway==1,"a speed of one is not the walk as drawn");
        GaitAdaptation last(.5f,bend,side,fore);
        for(float speed=.52f;speed<=2;speed+=.02f) {
            const GaitAdaptation next(speed,bend,side,fore);
            check(next.lift>=last.lift && next.sway<=last.sway,"lift or sway is not monotonic in speed");
            check(std::abs(next.reach-last.reach)<1,"the reach jumps with speed");
            check(next.reach>=last.reach,"the reach is not monotonic in speed");
            last=next;
        }
    }
    const GaitAdaptation slow(.8f),quick(1.3f);
    check(slow.reach<0 && quick.reach>0 && slow.lift<1 && quick.lift>1 && slow.sway>1 && quick.sway<1,"speed has no effect");
    // Turning towards +X, the paws at -X run outside.
    const float outer=GaitAdaptation(1.3f,.4f,-1).reach,inner=GaitAdaptation(1.3f,.4f,1).reach;
    std::printf("fast bend: outer paw reaches %.2f, inner %.2f; straight %.2f\n",outer,inner,quick.reach);
    check(outer>quick.reach && quick.reach>inner,"the outside should reach further in a fast bend");
    check(GaitAdaptation(1.3f,-.4f,1).reach==outer,"the two bends differ");
    check(GaitAdaptation(1.3f,.4f,-1,true).reach>=GaitAdaptation(1.3f,.4f,1,true).reach,"forepaws reach further inside");
}
static void variation() {
    float low=1,high=0,sway=0,outings=0;
    for(int k=0;k<200;k++) {
        const MotionVariation none{7.3f*k,0},one{7.3f*k,1},next{7.3f*(k+1),1};
        for(int stride=0;stride<6;stride++) for(int paw=0;paw<4;paw++) {
            check(none.lift(stride,paw)==1,"no variation should leave the swing alone");
            const float lift=one.lift(stride,paw);
            check(lift<=1 && lift>.7f && lift==one.lift(stride,paw),"the lift leaves its range or does not repeat");
            low=std::min(low,lift);high=std::max(high,lift);
            outings=std::max(outings,std::abs(lift-next.lift(stride,paw)));
        }
        for(double clock=0;clock<5;clock+=.37) {
            check(none.sway(clock)==1,"no variation should leave the trunk alone");
            sway=std::max(sway,std::abs(one.sway(clock)-1));
        }
    }
    check(sway>.05f && sway<.2f && high-low>.05f,"the variation is out of proportion");
    // The same outing draws the same walk, another one a different one.
    const auto walk=[](int outing) {
        Trip trip;
        trip.outings=outing;
        std::vector<float> heights;
        for(int n=0;n<240*4;n++) {
            trip.travel(true,breeds[0]);
            Scene s;
            trip.pose(s,breeds[0]);
            for(auto& paw:s.pose.paw) heights.push_back(paw.y);
        }
        return heights;
    };
    const auto a=walk(1),b=walk(1),c=walk(2);
    float apart=0;
    for(size_t i=0;i<a.size();i++) apart=std::max(apart,std::abs(a[i]-c[i]));
    std::printf("variation: lift %.3f to %.3f, sway +-%.3f, outings differ by %.2f units of paw height\n",low,high,sway,apart);
    check(a==b,"the same outing did not repeat");
    check(apart>.2f && outings>.02f,"two outings walk alike");
}
// Dynamics over walks and behaviours: the trunk and the neck move, nothing else.
static void layered() {
    Dynamics dynamics;
    int frames=0,moved=0,added=0;
    float most=0;
    const auto step=[&](Scene s,int source,Behavior action,bool walking) {
        dynamics.tick(s,{source,action,walking},tick);
        Scene out=s;
        dynamics.apply(out);
        Scene off=s;
        dynamics.apply(off,0);
        check(off.pose.lean==s.pose.lean && same(off.pose.neck,s.pose.neck) && off.give==s.give,"no strength should change nothing");
        check(same(out.root.origin,s.root.origin) && out.root.heading==s.root.heading,"dynamics moved the root");
        for(int i=0;i<4;i++) {
            check(same(out.pose.paw[i],s.pose.paw[i]),"dynamics moved a paw");
            const auto &a=out.pose.articulation[i],&b=s.pose.articulation[i];
            check(a.anchorYaw==b.anchorYaw && a.support==b.support && a.pitch==b.pitch,"dynamics turned a paw");
            added+=LegIK(out.pose,i).limited && !LegIK(s.pose,i).limited;
        }
        const float d=std::abs(out.pose.lean-s.pose.lean)+std::abs(out.pose.balance-s.pose.balance)+length(out.pose.neck-s.pose.neck);
        most=std::max(most,d);
        moved+=d>.05f;
        ++frames;
    };
    Trip trip;
    bool called=true;
    for(int n=0;n<240*30;n++) {
        trip.travel(called,breeds[0]);
        if(trip.move==Trip::Move::Rim) called=false;
        Scene s;
        trip.pose(s,breeds[0]);
        step(s,int(trip.move)*8+trip.node,Behavior::None,trip.walking());
    }
    for(auto action:{Behavior::Stretch,Behavior::Loaf,Behavior::Pounce,Behavior::Sit}) for(int n=0;n<=480;n++) {
        Scene s=posed();
        behaviorPose(s,action,n/480.f);
        step(s,100+int(action),action,false);
    }
    std::printf("dynamics: %d ticks, trunk or neck moved in %d, by %.1f at most, %d legs pushed to their limit\n",frames,moved,most,added);
    check(moved>frames/10 && most<40,"dynamics does nothing, or far too much");
    check(added==0,"dynamics pushed a leg to its limit");
}

// --- The desk as a whole ------------------------------------------------------

// The pose before anything with inertia. An explicit instantiation may name a
// private member, so the workbench needs no hook for this.
struct Authored {
    using Type=Scene(Workbench::*)() const;
    friend Type open(Authored);
};
template<Authored::Type member> struct Open {
    friend Authored::Type open(Authored) {return member;}
};
template struct Open<&Workbench::authored>;
// The trip, to tell a walk on the floor from the rest.
struct Journey {
    using Type=Trip Workbench::*;
    friend Type open(Journey);
};
template<Journey::Type member> struct OpenTrip {
    friend Journey::Type open(Journey) {return member;}
};
template struct OpenTrip<&Workbench::trip>;
static Scene drawn(const Workbench& cat) {
    Scene s=(cat.*open(Authored{}))();
    // Then the limbs are kept apart, as for every frame.
    const bool aimed=cat.aloft() || (s.depart<1 && cat.behavior()==Behavior::None);
    Separation::resolve(s.pose,{aimed,aimed,false,false});
    return s;
}
static std::vector<float> signature(const Scene& s) {
    const auto& p=s.pose;
    std::vector<float> v={s.root.origin.x,s.root.origin.y,s.root.origin.z,s.root.heading,p.hip,p.shoulder,p.chest,p.lean,
                          p.balance,p.hipShift,p.nod,p.yaw,p.tilt,p.twist,p.neck.x,p.neck.y,p.neck.z,p.ears[0],p.ears[1],s.give};
    for(int i=0;i<4;i++) for(float k:{p.paw[i].x,p.paw[i].y,p.paw[i].z,p.articulation[i].swivel}) v.push_back(k);
    for(auto& joint:p.tail) {v.push_back(joint.sweep);v.push_back(joint.curl);}
    return v;
}
// Orders given at whole seconds, the same for every frame rate.
static void order(Workbench& cat,int second) {
    switch(second) {
    case 1: cat.beckon({.3,-.2}); break;
    case 3: cat.retreat(); break;
    case 4: cat.beckon({-.5,.1}); break;
    case 12: cat.retreat(); break;
    case 20: cat.rehearse(Behavior::Stretch); break;
    case 26: cat.gesture({paw::Gesture::Five,{.6,-.25}}); break;
    default: break;
    }
}
static void rates() {
    std::vector<std::vector<float>> base;
    int ticks=0;
    for(int rate:{240,30,60,144}) {
        Workbench cat(7u);
        cat.configure({true});
        cat.setLive(true);
        std::vector<std::vector<float>> seen;
        Scene s;
        // Every sixth of a second falls on a whole frame at all four rates.
        for(int k=0;k<6*32;k++) {
            if(k%6==0) order(cat,k/6);
            for(int f=0;f<rate/6;f++) s=cat.advance(1./rate);
            seen.push_back(signature(s));
        }
        if(rate==240) {base=seen;continue;}
        float worst=0;
        size_t when=0,what=0;
        for(size_t k=0;k<seen.size();k++) for(size_t i=0;i<seen[k].size();i++) {
            const float d=std::abs(seen[k][i]-base[k][i]);
            if(d>worst) {worst=d;when=k;what=i;}
        }
        std::printf("%d Hz against 240 Hz: %zu common times, largest difference %g (channel %zu at %.2f s)\n",
                    rate,seen.size(),worst,what,when/6.);
        check(worst<1.e-4f,"the pose depends on the frame rate");
        ++ticks;
    }
    float travelled=0;
    for(auto& v:base) travelled=std::max(travelled,std::abs(v[0]));
    check(ticks==3 && travelled>60,"the orders did not move the cat");
}
// Paws and root of the frame on screen against those of the drawn motion.
static void anchored() {
    int frames=0,floor=0,leant=0;
    float paws=0,lifted=0,root=0,trunk=0;
    for(int b:{0,3,7}) {
        Workbench cat(11u+b);
        cat.configure({true});
        cat.setLive(true);
        cat.seatNow(b);
        for(int n=0;n<60*40;n++) {
            if(n%60==0) order(cat,n/60%32);
            if(n%900==450) cat.gesture({paw::Gesture::Wave,{.2,.1}});
            const Scene s=cat.advance(1./60);
            if(cat.aloft()) continue;
            const Scene a=(cat.*open(Authored{}))(),ref=drawn(cat);
            root=std::max({root,length(s.root.origin-ref.root.origin),std::abs(s.root.heading-ref.root.heading)});
            for(int i=0;i<4;i++) {
                const float d=length(s.pose.paw[i]-ref.pose.paw[i]);
                // Keeping limbs apart may steer a paw in the air round the leaning trunk.
                if(clearance(a.pose,i)==0) {paws=std::max(paws,d);++floor;}
                else lifted=std::max(lifted,d);
            }
            const float d=std::abs(s.pose.lean-ref.pose.lean)+std::abs(s.pose.balance-ref.pose.balance)+length(s.pose.neck-ref.pose.neck);
            trunk=std::max(trunk,d);
            leant+=d>.05f;
            ++frames;
        }
    }
    std::printf("on screen against drawn: %d frames, %d paws on the floor off by %g, root by %g, paws in the air by %.2f; "
                "trunk or neck moved in %d frames, %.1f at most\n",frames,floor,paws,root,lifted,leant,trunk);
    check(frames>3000 && leant>frames/20,"the dynamics never showed on screen");
    check(paws<1.e-4f,"a paw on the floor left the drawn contact");
    check(root==0,"the root left the drawn motion");
    check(lifted<8,"a lifted paw strays from the drawn motion");
}
// Acceleration of the head, the chest and the pelvis, one tick of the contact
// clock at a time.
struct Jolts {
    Vec at[3],speed[3];
    int seen=0;
    std::array<float,3> add(const Scene& s) {
        const Girdles trunk(s.pose);
        const Vec now[]={s.root.world(HeadFrame(s.pose).origin),s.root.world(trunk.chest),s.root.world(trunk.pelvis)};
        std::array<float,3> out{};
        for(int i=0;i<3;i++) {
            const Vec v=(now[i]-at[i])*240;
            if(seen>1) out[i]=length((v-speed[i])*240);
            at[i]=now[i];speed[i]=v;
        }
        ++seen;
        return out;
    }
};
// The most a part may jolt above the drawn motion within a tenth of a second.
// The springs of the dynamics swell up to about 5200 on their own. 6000 is a
// bend of a tenth of a unit within one tick, far below a pixel. A strength
// chosen afresh for every frame reached 140000 where a leg met its limit.
static constexpr float jolt=6000;
struct Walk {
    std::vector<std::array<float,3>> drawn,shown;
    std::vector<bool> walking;
    float excess[3]{};
    void measure() {
        constexpr int around=24;
        const int n=int(walking.size());
        for(int t=2;t<n;t++) {
            // All three poses behind an acceleration are of a walk.
            if(!walking[t] || !walking[t-1] || !walking[t-2]) continue;
            for(int k=0;k<3;k++) {
                float most=0;
                for(int j=std::max(2,t-around);j<std::min(n,t+around+1);j++)
                    if(walking[j]) most=std::max(most,drawn[j][k]);
                excess[k]=std::max(excess[k],shown[t][k]-most);
            }
        }
    }
};
// Every cat, out of either side and on several outings, one of them called
// back and sent out again on the way. No leg may be asked for more than it has,
// and nothing may jolt on the walk.
static void reach() {
    float jolted[3]{};
    int frames=0,bad=0,trips=0;
    float worst=0;
    for(int b=0;b<breedCount;b++) for(bool right:{false,true}) {
        Workbench cat;
        cat.setLive(true);
        cat.seatNow(b);
        cat.taskbar(Visit::usual,right);
        int here=0,outing=0,n=0;
        Walk walk;
        Jolts plain,dressed;
        // Every tick of the contact clock, a single one out of reach counts.
        const auto frame=[&] {
            const Scene s=cat.advance(1./240);
            ++n;
            const Trip& trip=cat.*open(Journey{});
            walk.walking.push_back(trip.walking());
            walk.drawn.push_back(plain.add(drawn(cat)));
            walk.shown.push_back(dressed.add(s));
            if(cat.aloft()) return;
            ++frames;
            for(int i=0;i<4;i++) {
                const LegIK leg(s.pose,i);
                if(!leg.limited) continue;
                const float miss=length(leg.sole+Vec{0,i<2?12.f:11.f,0}-s.pose.paw[i]);
                if(!here++) std::printf("cat %d, %s side, outing %d, frame %d: leg %d short by %.3f\n",b,right?"right":"left",outing,n,i,miss);
                worst=std::max(worst,miss);
            }
        };
        const auto run=[&](int count) {for(int k=0;k<count*4;k++) frame();}; // in sixtieths
        for(outing=1;outing<=3;outing++) {
            run(60);
            cat.beckon({});
            if(outing==2) {run(150);cat.retreat();run(70);cat.beckon({});}
            for(int k=0;k<9600 && !cat.atRim();k++) frame();
            check(cat.atRim() && cat.ontoRight()==right,"the cat did not get to the taskbar");
            run(30);
            cat.retreat();
            for(int k=0;k<9600 && (k<240 || cat.away());k++) frame();
            check(!cat.away(),"the cat did not come home");
            ++trips;
        }
        if(here) std::printf("cat %d, %s side: %d leg frames out of reach\n",b,right?"right":"left",here);
        bad+=here;
        walk.measure();
        if(std::max({walk.excess[0],walk.excess[1],walk.excess[2]})>jolt)
            std::printf("cat %d, %s side: head %.0f, chest %.0f, pelvis %.0f over the drawn jolt\n",b,right?"right":"left",walk.excess[0],walk.excess[1],walk.excess[2]);
        for(int k=0;k<3;k++) jolted[k]=std::max(jolted[k],walk.excess[k]);
    }
    std::printf("reach: %d cats, %d outings, %d frames on the desk, %d leg frames out of reach, worst %.3f\n",
                breedCount,trips,frames,bad,worst);
    std::printf("jolts on the walk over the drawn motion, at most: head %.0f, chest %.0f, pelvis %.0f units/s2\n",jolted[0],jolted[1],jolted[2]);
    check(trips==breedCount*6,"some outings were missed");
    check(bad==0,"a leg ran out of reach");
    check(std::max({jolted[0],jolted[1],jolted[2]})<jolt,"the head or the trunk jolted on the walk");
}

static std::vector<Scene> recorded() {
    std::vector<Scene> scenes;
    for(bool right:{false,true}) {
        Workbench cat;
        cat.setLive(true);
        cat.taskbar(Visit::usual,right);
        for(int n=0;n<1500;n++) {
            if(n==30) cat.beckon({});
            if(n==900) cat.retreat();
            scenes.push_back(cat.advance(1./60));
        }
    }
    for(int b=1;b<int(Behavior::Count);b++) for(int n=0;n<=60;n++) {
        Scene s=posed();
        behaviorPose(s,Behavior(b),n/60.f);
        scenes.push_back(s);
    }
    return scenes;
}

int main(int argc,char** argv) {
    if(argc>1 && !std::strcmp(argv[1],"workbench")) {
        rates();
        anchored();
        reach();
        return 0;
    }
    stances();
    few();
    lifting();
    jumpsAndSeat();
    realSupport(recorded());
    joins();
    untouched();
    springs();
    violent();
    neck();
    balance();
    muscles();
    gait();
    variation();
    layered();
}
