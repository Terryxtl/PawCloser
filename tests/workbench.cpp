#include "../src/npr/stage.hpp"
#include "../tools/reel.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;
static void check(bool ok,const char* msg) {
    if(!ok) throw std::runtime_error(msg);
}
static float distance(Vec a,Vec b) {
    auto d=a-b;
    return std::sqrt(dot(d,d));
}
static void same(Vec a,Vec b,const char* msg) {check(distance(a,b)<.001f,msg);}

static void props(const Scene& s,const Surface& surface) {
    // Check the actual mesh, including the space around the pressed cap.
    for(size_t v=0;v<surface.size();v++) {
        auto q=s.root.world(surface[v].p);
        check(std::isfinite(dot(q,q)) && q.y>=-.001f,"nonfinite or below floor");
        if(q.z>447 && q.z<479 && std::abs(q.x)<119)
            check(q.y>=31.999f,"edge penetration");
        if(std::abs(q.x-s.bench.mouse.x)<15 && std::abs(q.z-s.bench.mouse.z)<23)
            check(q.y>=18.999f,"mouse penetration");
        if(std::abs(q.x+5)>82 || std::abs(q.z-106)>29) continue;
        check(q.y>=7,"case penetration");
        if(std::abs(q.x+5)>79 || std::abs(q.z-106)>26) continue;
        float height=Bench::keyHeight;
        for(auto press:s.bench.press) if(press.drop>0) {
            Vec d=q-Bench::key(press.key);
            if(std::abs(d.x)<5 && std::abs(d.z)<5) height-=press.drop;
        }
        check(q.y>=height-.001f,"key penetration");
    }
}

static void replay(const Stage& stage) {
    paw::Performance<Workbench> reel;
    Surface surface;
    Skeleton rig;
    Vec tips[4]{};
    bool keyed[8]{};
    int keys=0,grips=0,holds=0;
    float yawMin=1,yawMax=-1;
    Vec firstMouse{};
    float travel=0;
    for(int frame=0;frame<reel.frames;frame++) {
        Scene s=reel.next();
        const auto& p=s.pose;
        deform(stage.cat,p,surface,rig);
        for(int i=0;i<4;i++) {
            LegIK leg(p,i);
            check(!leg.limited,"reel hit an IK limit");
            same(leg.sole,rig.joint[bones::leg(i)+6],"skin anchor");
            Vec sole=s.root.world(leg.sole);
            if(i>=2) continue;
            auto press=s.bench.press[i];
            if(press.drop>0) {
                auto cap=Bench::key(press.key);
                cap.y-=s.bench.drop(press.key);
                same(sole,cap,"key contact");
                for(int j=0;j<8;j++) {
                    auto k=paw::Phrase::keys[j];
                    if(k.row==press.key.row && k.col==press.key.col && press.drop>2.39f)
                        keyed[j]=true;
                }
                // All four toe tips must travel the same distance as the
                // cap, even though the outer pad rests on adjacent keys.
                for(int j=0;j<4;j++) {
                    Vec tip=rig.joint[bones::toe(i,j)]-cap;
                    if(!keys) tips[j]=tip;
                    else same(tip,tips[j],"toe travel");
                }
                ++keys;
            }
            if(s.grip==1 && i==1) {
                same(sole,s.bench.mouse,"mouse slip");
                if(!grips++) firstMouse=sole;
                travel=std::max(travel,distance(firstMouse,sole));
            }
            if(s.close==1) {
                same(sole,Bench::ledge(i),"edge slip");
                yawMin=std::min(yawMin,p.yaw);
                yawMax=std::max(yawMax,p.yaw);
                ++holds;
            }
        }
        // The walking chest stays above the forelegs even during weight shifts.
        if(s.depart==1 && s.close==0) {
            float left=0,right=0;
            for(size_t v=0;v<surface.size();v++) {
                if(stage.cat.bindings[v].part!=Part::Torso) continue;
                Vec point=surface[v].p;
                if(point.z<25 || point.z>55) continue;
                left=std::min(left,point.x);
                right=std::max(right,point.x);
            }
            check(right-left>80 && right-left<86,"walking chest width");
        }
        props(s,surface);
        if(frame%30==0) {
            auto view=Stage::camera(pi/2,s);
            stage.compose(view,s,surface);
            check(stage.batch.vertices.size()==surface.size(),"prop stream size");
            for(auto v:surface) check(std::abs(dot(v.n,v.n)-1)<.001f,"invalid normal");
            for(size_t i=0;i<stage.cat.vertices.size();i++) {
                Vec q=view.project(surface[i].p);
                check(q.x>=0 && q.x<=400 && q.y>=0 && q.y<=340,"cat cropped in profile");
            }
        }
    }
    for(bool hit:keyed) check(hit,"missing key stroke");
    check(travel>8 && grips>30,"no mouse motion");
    check(holds>180 && yawMax-yawMin>.4f,"missing head turn");
    std::printf("%d frames, %d pressed, %d mouse, %d double contacts, yaw span %.3f\n",
                reel.frames,keys,grips,holds/2,yawMax-yawMin);
}

static void path(const Stage& stage,bool returning,int node=-1) {
    bool pivot=node>=0;
    int cycles=pivot?Route::turnSteps(node):returning?Route::count:Route::end;
    Surface skin;
    Scene last;
    Vec previous[4]{},tips[4][4]{};
    float slip=0,span[2]{};
    int samples=0,lifts=0,lands=0;
    constexpr int order[]={2,0,3,1};
    for(int t=0;t<=cycles*240;t++) {
        Scene scene;
        if(pivot) Route::pivot(scene,node,t/240.f,returning);
        else Route::sample(scene,(returning?1:0)+t/240.f,returning);
        if(pivot && (t==0 || t==cycles*240)) {
            // Compare the actual world-space pad frames on both sides of the join.
            Scene leg;
            bool home=(t!=0)==returning;
            Route::sample(leg,1.f+(home?Route::count-node:node),home);
            same(leg.root.origin,scene.root.origin,"pivot position jump");
            same(turn({0,0,1},leg.root.heading),turn({0,0,1},scene.root.heading),"pivot yaw jump");
            check(std::abs(leg.pose.yaw-scene.pose.yaw)<.001f,"head lead jump");
            for(int i=0;i<4;i++) {
                LegIK before(leg.pose,i),after(scene.pose,i);
                same(before.sole,after.sole,"pivot sole jump");
                same(before.frame.z,after.frame.z,"pivot pad twisted");
            }
        }
        if(!pivot && returning && t) {
            Vec heading=turn({0,0,1},scene.root.heading);
            check(dot(scene.root.origin-last.root.origin,heading)>=-.0001f,"backpedalling");
        }
        if((pivot || returning) && t%20==0) {
            deform(stage.cat,scene.pose,skin);
            props(scene,skin);
        }
        auto& p=scene.pose;
        Skeleton rig;
        for(int i=0;i<4;i++) {
            PosedLimb limb(p,i,rig);
            const auto& leg=limb.ik;
            check(!leg.limited,"unreachable step");
            if(t && (returning || pivot)) {
                bool off=clearance(p,i)>0,wasOff=clearance(last.pose,i)>0;
                if(off && !wasOff) check(i==order[lifts++%4],"return lift order");
                if(!off && wasOff) check(i==order[lands++%4],"return contact order");
            }
            // Resizing a loaded pad can slide the toes even with a fixed sole.
            for(int j=0;j<4;j++) {
                Vec tip=scene.root.world(rig.joint[bones::toe(i,j)]);
                if(t && clearance(p,i)==0 && clearance(last.pose,i)==0)
                    check(distance(tip,tips[i][j])<.001f,"planted toe slid");
                tips[i][j]=tip;
            }
            Vec toe=scene.root.world(leg.sole+leg.frame.z*14);
            if(t && clearance(p,i)==0 && clearance(last.pose,i)==0)
                slip=std::max(slip,distance(toe,previous[i]));
            previous[i]=toe;
        }
        if(scene.depart==1 && scene.close==0) {
            ++samples;
            for(int i:{0,2}) {
                auto left=rig.joint+bones::leg(i),right=rig.joint+bones::leg(i+1);
                Vec gap=right[6]-left[6];
                span[i/2]+=gap.x;
                check(left[6].x<0 && right[6].x>0 && gap.x<61,"splayed or crossed paws");
                // Pads are longer than they are wide. Staggering lets
                // them pass closer together on the inside of a bend.
                check(std::hypot(gap.x,.67f*gap.z)>28,"overlapping pad footprints");
                check(right[2].x-left[2].x<55,"bowed elbows or stifles");
            }
        }
        if(!pivot && scene.root.origin.z>=65 && scene.root.origin.z<=140)
            check(scene.root.origin.x<-150,"route crosses keyboard");
        last=scene;
    }
    if(pivot || returning) check(lands==4*cycles && lifts==lands,"missing return step");
    for(float width:span) check(width<41*samples,"wide average track");
    if(!pivot) std::printf("mean track width %.2f fore, %.2f hind\n",span[0]/samples,span[1]/samples);
    if(!pivot) std::printf("maximum planted toe drift %.6f\n",slip);
    check(slip<.001f,"sliding support");
}

static void cadence() {
    Workbench cat;
    cat.beckon({0,0});
    Scene prev;
    // One 160-tick stride. Check actual ground crossings after the
    // route clock and easing, including the overlap on each side.
    constexpr int order[]={2,0,3,1};
    int lifts=0,lands=0,lastLift=0,off[4]{};
    Vec print[4]{};
    float travel=0;
    for(int tick=1;tick<=7*240;tick++) {
        Scene s=cat.advance(1./240);
        if(s.depart==1 && s.close==0 && prev.depart==1) {
            bool planted[4]{};
            for(int i=0;i<4;i++) {
                float lift=clearance(s.pose,i);
                planted[i]=lift==0;
                check(lift<=12.001f,"excessive paw lift");
                bool down=clearance(prev.pose,i)==0;
                if(down && !planted[i]) {
                    check(i==order[lifts%4],"unexpected lift order");
                    int interval=i<2?35:45;
                    if(lifts) check(std::abs(tick-lastLift-interval)<=1,"uneven footfalls");
                    if(i<2) check(clearance(prev.pose,i+2)>0,"hind landed before fore lift");
                    print[i]=prev.root.world(prev.pose.paw[i]);
                    off[i]=lastLift=tick;
                    ++lifts;
                } else if(!down && planted[i]) {
                    check(i==order[lands%4],"unexpected landing order");
                    int duration=i<2?43:49;
                    check(std::abs(tick-off[i]-duration)<=1,"incorrect swing duration");
                    travel+=distance(print[i],s.root.world(s.pose.paw[i]));
                    ++lands;
                }
            }
            check((planted[0] || planted[1]) && (planted[2] || planted[3]),"lost support");
        }
        prev=s;
    }
    check(lifts==4*Route::count && lands==lifts && prev.close==1,"incomplete walk");
    // Mean distance between successive prints of the same paw, including turns.
    std::printf("%d landings, mean stride %.2f\n",lands,travel/lands);
    check(travel/lands>79 && travel/lands<82,"unexpected stride length");
}

static void finishStride() {
    Workbench walking,returning;
    walking.beckon({0,0});
    returning.beckon({0,0});
    bool requested=false,grounded=false;
    for(int tick=0;tick<3*240;tick++) {
        auto a=walking.advance(1./240),b=returning.advance(1./240);
        if(!requested && b.depart==1 && clearance(b.pose,2)>5) {
            returning.retreat();
            requested=true;
        }
        if(!requested) continue;
        if(distance(a.root.origin,b.root.origin)>.001f) {
            // The previous tick must have closed the whole stride.
            check(grounded,"reversed with an airborne paw");
            check(b.root.origin.x>a.root.origin.x,"wrong direction on return");
            return;
        }
        grounded=true;
        for(int i=0;i<4;i++) {
            same(a.pose.paw[i],b.pose.paw[i],"step cut short");
            if(clearance(b.pose,i)>0) grounded=false;
        }
    }
    check(false,"did not reverse after stride");
}

// Interrupt every turn and return stride at its start, midpoint and end.
// The new intent can change gaze but must not cut the active motion short.
static void redirects() {
    constexpr double dt=1./240;
    Workbench rim;
    rim.beckon({0,0});
    for(int i=0;i<6*240;i++) rim.advance(dt);
    check(rim.advance(0).close==1,"missing ledge start");
    rim.retreat();
    for(int i=0;i<90;i++) rim.advance(dt);
    int trials=0,slowest=0;
    auto exercise=[&](Workbench& cat,int ticks,bool call) {
        for(int at:{1,ticks/2,ticks-1}) {
            Workbench test=cat,reference=cat;
            for(int t=0;t<ticks;t++) {
                if(t==at) {
                    if(call) test.beckon({0,0});
                    else test.retreat();
                }
                Scene a=reference.advance(dt),b=test.advance(dt);
                same(a.root.origin,b.root.origin,"interrupted route");
                check(std::abs(a.root.heading-b.root.heading)<.001f,"interrupted turn");
                for(int i=0;i<4;i++) {
                    same(a.pose.paw[i],b.pose.paw[i],"interrupted paw");
                    if(t==ticks-1) check(clearance(b.pose,i)==0,"incomplete landing");
                }
            }
            int wait=0;
            while(wait<10*240) {
                Scene s=test.advance(dt);
                ++wait;
                if(call?s.close==1:s.depart==0) break;
            }
            check(wait<10*240,"pending intent lost");
            slowest=std::max(slowest,ticks-at);
            ++trials;
        }
        for(int i=0;i<ticks;i++) cat.advance(dt);
    };
    Workbench out;
    out.beckon({0,0});
    while(out.advance(1./240).depart<1) check(out.approaching(),"missed rise");
    for(int node=1;node<=Route::count;node++) {
        Workbench early=out;
        early.advance(.1);
        early.retreat();
        for(int i=24;i<160;i++) early.advance(dt);
        exercise(early,Route::turnSteps(node)*72,true);
        for(int i=0;i<160;i++) out.advance(dt);
    }
    exercise(rim,Route::turnSteps(Route::count)*72,true);
    for(int node=Route::count-1;node>=0;node--) {
        Workbench again=rim;
        exercise(rim,116,true);
        again.advance(.1);
        again.beckon({0,0});
        for(int i=24;i<116;i++) again.advance(dt);
        exercise(again,Route::turnSteps(node)*72,false);
    }
    // The final turn faces the keyboard, then normal work resumes.
    bool pressed=false;
    for(int i=0;i<240*3;i++) {
        auto s=rim.advance(dt);
        for(auto key:s.bench.press) pressed|=key.drop>0;
    }
    check(pressed,"typing did not resume");
    Scene seated=rim.advance(0);
    check(seated.depart==0 && seated.root.heading==0,"did not sit facing keyboard");
    std::printf("%d redirects, longest remaining motion %d ticks\n",trials,slowest);
}

static void interrupts(int hz) {
    Workbench cat;
    cat.beckon({.5,-.4});
    Scene s;
    for(int i=0;i<7*hz;i++) {
        s=cat.advance(1./hz);
        if(i<hz/6) check(s.depart==0,"abandoned key");
        if(s.depart>0) check(s.bench.press[0].drop==0,"abandoned rebound");
    }
    check(s.close==1,"never reached edge");
    cat.retreat();
    cat.advance(.1);
    cat.beckon({-.2,.3});
    // A render interval may straddle the one-tick contact boundary.
    // Split at the remaining 66 physics ticks of the 90-tick reach.
    double elapsed=0;
    for(int i=1;double(i)/hz<66./240;i++) {
        cat.advance(1./hz);
        elapsed=double(i)/hz;
    }
    s=cat.advance(66./240-elapsed);
    check(s.close==0 && s.root.origin.z==360,"reversed before completing step");
    for(int i=0;i<hz/2;i++) s=cat.advance(1./hz);
    check(s.close==1,"lost second beckon");
    cat.retreat();
    for(int i=0;i<7*hz;i++) s=cat.advance(1./hz);
    check(s.depart==0,"stuck on return");
    // Automatic timeout must use the same turn as an explicit retreat.
    cat.beckon({0,0});
    bool facedAway=false;
    for(int i=0;i<16*hz;i++) {
        s=cat.advance(1./hz);
        if(s.root.origin.z>100 && std::cos(s.root.heading)<-.8f) facedAway=true;
    }
    check(facedAway && s.depart==0,"automatic return failed");
}
int main() {
    Stage stage;
    for(auto i:stage.batch.indices) check(i<stage.batch.vertices.size(),"invalid index");
    path(stage,false);
    path(stage,true);
    for(int node=0;node<=Route::count;node++) {
        path(stage,true,node);
        path(stage,false,node);
    }
    redirects();
    cadence();
    finishStride();
    replay(stage);
    for(int hz:{30,60,120,144,165,240}) interrupts(hz);
}
