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

static void path() {
    Scene last;
    Vec previous[4]{};
    float slip=0;
    for(int t=0;t<=Route::end*240;t++) {
        Scene scene;
        Route::sample(scene,t/240.f);
        auto& p=scene.pose;
        for(int i=0;i<4;i++) {
            LegIK leg(p,i);
            check(!leg.limited,"unreachable step");
            Vec toe=scene.root.world(leg.sole+leg.frame.z*14);
            if(t && clearance(p,i)==0 && clearance(last.pose,i)==0)
                slip=std::max(slip,distance(toe,previous[i]));
            previous[i]=toe;
        }
        if(scene.root.origin.z>=65 && scene.root.origin.z<=140)
            check(scene.root.origin.x<-150,"route crosses keyboard");
        last=scene;
    }
    std::printf("maximum planted toe drift %.6f\n",slip);
    check(slip<.001f,"sliding support");
}

static void interrupts(int hz) {
    Workbench cat;
    cat.beckon({.5,-.4});
    Scene s;
    for(int i=0;i<5*hz;i++) {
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
    for(int i=0;i<5*hz;i++) s=cat.advance(1./hz);
    check(s.depart==0,"stuck on return");
}
int main() {
    Stage stage;
    for(auto i:stage.batch.indices) check(i<stage.batch.vertices.size(),"invalid index");
    path();
    replay(stage);
    for(int hz:{30,60,120,144,165,240}) interrupts(hz);
}
