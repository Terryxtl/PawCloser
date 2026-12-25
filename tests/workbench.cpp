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
    // The desk ends where the leap begins. tests/visit.cpp checks the taskbar,
    // which lies far below all of these props.
    if(s.perched) return;
    const bool floor=s.root.origin.y>=0;
    // Check the actual mesh, including the space around the pressed cap.
    for(size_t v=0;v<surface.size();v++) {
        auto q=s.root.world(surface[v].p);
        check(std::isfinite(dot(q,q)) && (!floor || q.y>=-.001f),"nonfinite or below floor");
        if(q.y<-.001f) continue; // a jump passes the desk from below
        check(MouseShape::over(s.bench,q)>=-.001f,"mouse penetration");
        if(std::abs(q.x-paw::Board::centerX)>82 || std::abs(q.z-106)>29) continue;
        check(q.y>=7,"case penetration");
        if(std::abs(q.x-paw::Board::centerX)>79 || std::abs(q.z-106)>26) continue;
        float height=Bench::keyHeight;
        for(auto press:s.bench.press) if(press.drop>0) {
            Vec d=q-Bench::key(press.key);
            if(std::abs(d.x)<5 && std::abs(d.z)<5) height-=press.drop;
        }
        check(q.y>=height-.001f,"key penetration");
    }
}

// The torso and folded thighs used to cut through the middle of the
// seated arms. Check the forward arc of every ring, not just the joints.
// Compare neighbours at the same height. The toes of a hind paw may reach
// further forward than an elbow far above them.
static void armClearance(const Mesh& mesh,const Surface& skin) {
    std::vector<Vec> arm;
    float low=1000,high=-1000;
    for(size_t i=0;i<skin.size();++i) {
        auto b=mesh.bindings[i];
        if(b.part!=Part::Arm || b.ring<wrist || b.ring>bones::legRows[1] || b.forward<=.9f) continue;
        arm.push_back(skin[i].p);
        low=std::min(low,skin[i].p.y);high=std::max(high,skin[i].p.y);
    }
    for(size_t i=0;i<skin.size();++i) {
        auto part=mesh.bindings[i].part;
        if(part!=Part::Torso && part!=Part::Thigh) continue;
        Vec body=skin[i].p;
        if(body.y<low-9 || body.y>high+9) continue;
        for(Vec v:arm) if(std::abs(v.x-body.x)<9 && std::abs(v.y-body.y)<9)
            check(v.z>body.z,"seated arm buried in body or thigh");
    }
}

static void highFive(const Stage& stage) {
    Workbench desk;
    Surface skin;
    for(bool close:{false,true}) {
        if(close) {
            desk.beckon({});
            for(int i=0;i<65;i++) desk.advance(.1);
        }
        check(desk.gesture({paw::Gesture::Five,{close?1.:-1.,0}}),"high five");
        for(int i=0;i<480;i++) {
            auto s=desk.advance(1./240);
            deform(stage.cat,s.pose,skin);
            props(s,skin);
        }
    }
}

static void restingPaws(const Stage& stage) {
    Workbench cat;
    cat.setLive(true);
    Surface skin;
    auto advance=[&](int ticks) {
        Scene s;
        for(int j=0;j<ticks;j++) {
            s=cat.advance(1./240);
            deform(stage.cat,s.pose,skin);
            props(s,skin);
            armClearance(stage.cat,skin);
        }
        return s;
    };
    auto rest=advance(120);
    Vec anchor[2];
    for(int i=0;i<2;i++) {
        anchor[i]=LegIK(rest.pose,i).sole;
        check(anchor[i].y==0 && anchor[i].z<77,"idle paw not on floor behind keyboard");
    }
    auto planted=[&](const Scene& s,int i) {
        same(LegIK(s.pose,i).sole,anchor[i],"idle paw moved");
    };
    auto still=advance(24);
    for(int i=0;i<2;i++) planted(still,i);
    for(auto key:{paw::Key{0,13},paw::Key{4,0}}) {
        cat.tap({key,L"test"});
        auto hit=advance(36);
        check(hit.bench.drop(key)>2,"first strike from floor missed");
        auto idle=advance(84);
        for(int i=0;i<2;i++) planted(idle,i);
    }
    cat.mouse({0,0,1});
    auto mouse=advance(120);
    check(mouse.grip==1,"mouse reach from floor failed");
    planted(mouse,1-Bench::mouseHand);
    cat.mouse({0,0,0,1});
    auto idle=advance(420);
    for(int i=0;i<2;i++) planted(idle,i);
}

// Drag to every corner of the pad with a button going up and down.
static void drags(const Stage& stage) {
    Workbench cat;
    cat.setLive(true);
    for(int i=0;i<60;i++) cat.advance(1./60);
    Surface surface;
    Skeleton rig;
    float left=0,right=0,bent=1000;
    int grips=0;
    for(int i=0;i<600;i++) {
        const int leg=i/50%4;
        cat.mouse({leg==0 || leg==3?-14:14,leg<2?-9:9,i%30==10?1u:0u,i%30==20?1u:0u});
        auto s=cat.advance(1./60);
        for(int k=0;k<4;k++) check(!LegIK(s.pose,k).limited,"drag hit an IK limit");
        deform(stage.cat,s.pose,surface,rig);
        props(s,surface);
        if(s.grip<1) continue;
        ++grips;
        LegIK arm(s.pose,Bench::mouseHand);
        same(arm.sole,MouseShape::contact(s.bench),"drag slip");
        bent=std::min(bent,135-distance(arm.wrist,arm.root));
        left=std::min(left,s.bench.mouse.x-Bench::mouseRest.x);
        right=std::max(right,s.bench.mouse.x-Bench::mouseRest.x);
        // The case of the keyboard starts at 82 from its centre.
        for(int k=0;k<48;k++) {
            Vec rim=s.bench.mouse+turn(MouseShape::outline(k*2*pi/48),s.bench.mouseYaw);
            check(rim.x<paw::Board::centerX-82,"mouse in the keyboard");
        }
    }
    check(grips>500 && left<-8 && right>4,"drag went nowhere");
    check(bent>4,"working arm locked straight");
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
        if(s.depart==0) armClearance(stage.cat,surface);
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
            if(s.grip==1 && i==Bench::mouseHand) {
                same(sole,MouseShape::contact(s.bench),"mouse slip");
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
        if(s.depart==1 && !s.perched && s.root.origin.y==0 && !reel.cat.aloft()) {
            // Measure across the ribs, which yaw ahead of the hips.
            float left=1000,right=-1000,girdle=Spine(p).yaw(15);
            for(size_t v=0;v<surface.size();v++) {
                if(stage.cat.bindings[v].part!=Part::Torso) continue;
                Vec point=turn(surface[v].p-Vec{0,0,Spine::hinge},-girdle)+Vec{0,0,Spine::hinge};
                if(point.z<25 || point.z>55) continue;
                left=std::min(left,point.x);
                right=std::max(right,point.x);
            }
            // The skin over a loaded shoulder swells by up to five units.
            check(right-left>122 && right-left<136,"walking chest width");
        }
        props(s,surface);
        // The side view follows the walk but not the jump out of it.
        if(frame%30==0 && !reel.cat.aloft()) {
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
                // Each pair is measured across the girdle that carries it. The
                // chest turns ahead of the hips.
                float girdle=i==0?Spine(p).yaw(15):0;
                Vec left[7],right[7];
                for(int j=0;j<7;j++) {
                    left[j]=turn(rig.joint[bones::leg(i)+j]-Vec{0,0,Spine::hinge},-girdle);
                    right[j]=turn(rig.joint[bones::leg(i+1)+j]-Vec{0,0,Spine::hinge},-girdle);
                }
                Vec gap=right[6]-left[6];
                span[i/2]+=gap.x;
                // The inside forepaw of a turn trails up to the midline
                // before it lifts, and the outside one lands well ahead.
                float inner=i==0?-5.f:0.f;
                check(left[6].x<-inner && right[6].x>inner && gap.x<65,"splayed or crossed paws");
                // Pads are longer than they are wide. Staggering lets
                // them pass closer together on the inside of a bend.
                check(std::hypot(gap.x,.67f*gap.z)>(pivot?24.5f:28.f),"overlapping pad footprints");
                // Open enough for the thighs and elbows to pass each other.
                check(right[2].x-left[2].x<60,"bowed elbows or stifles");
            }
        }
        if(!pivot && scene.root.origin.z>=65 && scene.root.origin.z<=140)
            check(scene.root.origin.x<-150,"route crosses keyboard");
        // A desk on the left of the screen sends the cat round the mouse instead.
        if(t%20==0 && scene.depart==1) {
            if(!returning && !pivot) deform(stage.cat,scene.pose,skin);
            for(auto& v:skin) {
                Vec q=scene.root.world(v.p);
                if(std::abs(-q.x-Bench::mouseRest.x)<15 && std::abs(q.z-Bench::mouseRest.z)<23)
                    check(q.y>=18.999f,"mirrored route crosses mouse");
                if(std::abs(-q.x-paw::Board::centerX)<79 && std::abs(q.z-106)<26) check(q.y>=Bench::keyHeight-.001f,"mirrored route crosses keys");
            }
        }
        last=scene;
    }
    if(pivot || returning) check(lands==4*cycles && lifts==lands,"missing return step");
    // A turn to the right sets the inside forepaw down a little wider.
    for(float width:span) check(width<(pivot?43:41)*samples,"wide average track");
    if(!pivot) std::printf("mean track width %.2f fore, %.2f hind\n",span[0]/samples,span[1]/samples);
    if(!pivot) std::printf("maximum planted toe drift %.6f\n",slip);
    check(slip<.001f,"sliding support");
}

// The head starts a turn, the chest follows and the hips come last. Neither
// the walk before it nor the one after it may stop dead at the join.
static void follow() {
    for(int node=1;node<Route::count;node++) for(bool home:{false,true}) {
        const int steps=Route::turnSteps(node),ticks=steps*Route::pivotTicks;
        auto at=[&](float tick) {
            Scene s;
            Route::pivot(s,node,tick/Route::pivotTicks,home);
            return s;
        };
        float first=at(0).root.heading,last=at(float(ticks)).root.heading;
        // Ticks at which each part has covered half of the turn.
        float half[3]{};
        for(int tick=0;tick<=ticks;tick++) {
            auto s=at(float(tick));
            float hips=s.root.heading,parts[]={hips+s.pose.yaw,hips+Spine(s.pose).yaw(15),hips};
            for(int j=0;j<3;j++)
                if(!half[j] && (parts[j]-first)/(last-first)>=.5f) half[j]=float(tick);
        }
        check(half[0]+8<half[1] && half[1]+12<half[2],"turned in one piece");
        bool returning=!home;
        int from=returning?node+1:node-1;
        Scene before;
        Route::sample(before,1+(returning?Route::count-node:node)-1.f/Route::strideTicks(from,returning),returning);
        float arrive=distance(before.root.origin,at(0).root.origin);
        float carried=distance(at(1).root.origin,at(0).root.origin);
        check(arrive>.2f && carried>.7f*arrive,"stopped dead before turning");
    }
}

// The quarter turn at the desk runs into the seat, like a real cat's.
static void seating() {
    Scene last;
    float middle=0;
    for(int t=0;t<=Route::settleTicks;t++) {
        Scene s;
        Route::settle(s,t/240.f);
        if(t==0 || t==Route::settleTicks) {
            // Join the end of the walk and the ordinary seat.
            Scene other;
            if(t) Route::sample(other,0);
            else Route::sample(other,1+Route::count,true);
            same(other.root.origin,s.root.origin,"seat position jump");
            same(turn({0,0,1},other.root.heading),turn({0,0,1},s.root.heading),"seat yaw jump");
            check(std::abs(other.pose.chest-s.pose.chest)<.001f && std::abs(other.pose.hip-s.pose.hip)<.001f &&
                  std::abs(other.pose.yaw-s.pose.yaw)<.001f && std::abs(other.pose.nod-s.pose.nod)<.001f,"seat pose jump");
            for(int i=0;i<4;i++) same(LegIK(other.pose,i).sole,LegIK(s.pose,i).sole,"seat sole jump");
        }
        bool planted[4];
        for(int i=0;i<4;i++) {
            LegIK leg(s.pose,i);
            check(!leg.limited,"unreachable seat step");
            planted[i]=clearance(s.pose,i)==0;
            if(t && planted[i] && clearance(last.pose,i)==0)
                same(s.root.world(leg.sole),last.root.world(LegIK(last.pose,i).sole),"sliding into the seat");
        }
        check((planted[0] || planted[1]) && (planted[2] || planted[3]),"lost support while sitting");
        if(!middle && s.pose.hip<.41f) middle=std::abs(s.root.heading+2*pi);
        last=s;
    }
    check(middle>.12f,"turned first and sat down afterwards");
    // Nor may it stand still between the walk and the turn.
    auto rump=[](int tick) {
        Scene s;
        const int stride=Route::strideTicks(1,true);
        if(tick<0) Route::sample(s,1+Route::count+float(tick)/stride,true);
        else Route::settle(s,tick/240.f);
        return std::pair{s.root.world({0,0,-33-45*s.pose.chest}),s.root.heading+s.pose.yaw};
    };
    for(int tick=-60;tick<60;tick++) {
        auto a=rump(tick),b=rump(tick+1);
        check(distance(a.first,b.first)>.25f,"stopped before turning into the seat");
        check(tick<-30 || b.second<a.second,"the head waited for the turn");
    }
}

static void cadence() {
    Workbench cat;
    cat.beckon({0,0});
    Scene prev;
    // Measure actual ground crossings against each stride's four beats.
    constexpr int order[]={2,0,3,1};
    int lifts=0,lands=0,start=0,cycle=0,off[4]{};
    float peak[4]{};
    int apex[4]{};
    Vec print[4]{};
    float travel=0;
    for(int tick=1;tick<=7*240;tick++) {
        Scene s=cat.advance(1./240);
        if(s.depart==1 && !cat.aloft() && prev.depart==1) {
            bool planted[4]{};
            for(int i=0;i<4;i++) {
                float lift=clearance(s.pose,i);
                planted[i]=lift==0;
                check(lift<=14.001f,"excessive paw lift");
                bool down=clearance(prev.pose,i)==0;
                if(down && !planted[i]) {
                    check(i==order[lifts%4],"unexpected lift order");
                    if(i==2) {
                        if(lifts) check(tick-start==cycle,"wrong stride length");
                        start=tick;
                        cycle=Route::strideTicks(lifts/4,false);
                    }
                    float beat=(i%2)*.5f+(i<2?.22f:0);
                    check(std::abs(tick-start-beat*cycle)<=1,"uneven footfalls");
                    if(i<2) check(clearance(prev.pose,i+2)>0,"hind landed before fore lift");
                    print[i]=prev.root.world(prev.pose.paw[i]);
                    off[i]=tick;
                    peak[i]=0;
                    ++lifts;
                } else if(!down && planted[i]) {
                    check(i==order[lands%4],"unexpected landing order");
                    float duration=cycle*(i<2?.27f:.31f);
                    check(std::abs(tick-off[i]-duration)<=1,"incorrect swing duration");
                    check(apex[i]-off[i]<.46f*duration,"paw should fold before mid-swing");
                    travel+=distance(print[i],s.root.world(s.pose.paw[i]));
                    ++lands;
                }
                if(lift>peak[i]) {peak[i]=lift;apex[i]=tick;}
            }
            check((planted[0] || planted[1]) && (planted[2] || planted[3]),"lost support");
        }
        prev=s;
    }
    check(lifts==4*Route::count && lands==lifts && prev.close==1,"incomplete walk");
    // Mean distance between successive prints of the same paw, including turns.
    std::printf("%d landings, mean stride %.2f\n",lands,travel/lands);
    // About one leg length. Seven strides of 80 units looked hurried.
    check(travel/lands>90 && travel/lands<100,"unexpected stride length");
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

// Interrupt every jump, turn and return stride at its start, midpoint and end.
// The new intent can change gaze but must not cut the active motion short.
static void redirects() {
    constexpr double dt=1./240;
    Workbench rim;
    rim.beckon({0,0});
    for(int i=0;i<6*240;i++) rim.advance(dt);
    check(rim.advance(0).close==1,"missing ledge start");
    rim.retreat();
    int trials=0,slowest=0;
    auto exercise=[&](Workbench& cat,int ticks,bool call,bool lands=true) {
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
                    if(t==ticks-1 && lands) check(clearance(b.pose,i)==0,"incomplete landing");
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
        int ticks=Route::strideTicks(node-1,false);
        for(int i=24;i<ticks;i++) early.advance(dt);
        exercise(early,Route::turnSteps(node)*Route::pivotTicks,true);
        for(int i=0;i<ticks;i++) out.advance(dt);
    }
    // Down to the taskbar and over it, with the paws off the desk.
    exercise(out,Visit::leapTicks(Visit::usual),false,false);
    exercise(out,Visit::climbTicks,false,false);
    exercise(rim,Visit::dropTicks,true,false);
    Workbench landing=rim;
    exercise(rim,Visit::boundTicks(Visit::usual),true);
    landing.advance(.1);
    landing.beckon({0,0});
    for(int i=24;i<Visit::boundTicks(Visit::usual);i++) landing.advance(dt);
    exercise(landing,Route::turnSteps(Route::count)*Route::pivotTicks,false);
    for(int node=Route::count-1;node>=0;node--) {
        Workbench again=rim;
        int ticks=Route::strideTicks(node+1,true);
        exercise(rim,ticks,true);
        again.advance(.1);
        again.beckon({0,0});
        for(int i=24;i<ticks;i++) again.advance(dt);
        exercise(again,Route::turnSteps(node)*Route::pivotTicks,false);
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
    // The paws have already let go, so the cat sinks before it comes back up.
    // A render interval may straddle the tick between the two motions.
    // Split at the remaining 132 physics ticks of the way down.
    constexpr double sink=(Visit::dropTicks-24)/240.;
    double elapsed=0;
    for(int i=1;double(i)/hz<sink;i++) {
        cat.advance(1./hz);
        elapsed=double(i)/hz;
    }
    s=cat.advance(sink-elapsed);
    check(s.close==0 && s.perched && cat.unseen(s),"reversed before sinking");
    for(int i=0;i<Visit::climbTicks*hz/240+2;i++) s=cat.advance(1./hz);
    check(s.close==1,"lost second beckon");
    cat.retreat();
    for(int i=0;i<9*hz;i++) s=cat.advance(1./hz);
    check(s.depart==0,"stuck on return");
    // Automatic timeout must use the same turn as an explicit retreat.
    cat.beckon({0,0});
    bool facedAway=false;
    for(int i=0;i<36*hz;i++) {
        s=cat.advance(1./hz);
        if(s.depart==1 && !cat.aloft() && std::cos(s.root.heading)<-.8f) facedAway=true;
    }
    check(facedAway && s.depart==0,"automatic return failed");
}
int main() {
    Stage stage;
    for(auto i:stage.batch.indices) check(i<stage.batch.vertices.size(),"invalid index");
    path(stage,false);
    path(stage,true);
    for(int node=0;node<=Route::count;node++) {
        if(node) path(stage,true,node);
        path(stage,false,node);
    }
    follow();
    seating();
    redirects();
    cadence();
    finishStride();
    highFive(stage);
    restingPaws(stage);
    drags(stage);
    replay(stage);
    for(int hz:{30,60,120,144,165,240}) interrupts(hz);
}
