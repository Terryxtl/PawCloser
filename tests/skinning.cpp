#include "../src/npr/contact.hpp"
#include "../src/npr/rig.hpp"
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
static void binding(const Mesh& mesh) {
    int used[bones::count]{};
    for(size_t i=0;i<mesh.vertices.size();i++) {
        auto skin=bones::weights(mesh.bindings[i],Paint(int(mesh.vertices[i].paint)));
        float sum=0;
        for(int j=0;j<4;j++) {
            check(skin.id[j]>=0 && skin.id[j]<bones::count,"invalid joint");
            check(skin.w[j]>=0 && skin.w[j]<=1,"invalid weight");
            sum+=skin.w[j];
            if(skin.w[j]>0) ++used[skin.id[j]];
        }
        check(std::abs(1-sum)<.00001f,"unnormalized weights");
    }
    for(int i=0;i<bones::count;i++) {
        check(used[i]>0,"unused control");
        int j=i;
        for(int k=0;k<bones::count && j!=bones::pelvis;k++) {
            j=bones::parent(j);
            check(j>=0 && j<bones::count,"invalid parent");
        }
        check(j==bones::pelvis && bones::parent(j)==-1,"cycle in skeleton");
    }
    // Move one forearm control. Its neighbours must share the displacement
    // while the pad, wrist and shoulder remain pinned.
    Skeleton rig;
    auto rest=Limb::bind(true,-1),posed=rest;
    rig.capture(bones::leg(0),bones::legRows,rest.rows);
    rig.joint[bones::leg(0)+2].x+=8;
    rig.skin(bones::leg(0),bones::legRows,posed.rows,rest.rows);
    for(int i:{0,wrist,13,21,limbRows})
        check(distance(rest.rows[i].center,posed.rows[i].center)==0,"local change moved anchor");
    for(int i=14;i<=20;i++)
        check(std::abs(posed.rows[i].center.x-rest.rows[i].center.x-(8-2*std::abs(i-17)))<.001f,
              "wrong bend falloff");
}

static void contacts(const Mesh& mesh) {
    Animator sim;
    Skeleton rig;
    Surface skin;
    Vec previous[bones::count]{};
    Posture last;
    bool tucked[4]{};
    for(int frame=0;frame<720;frame++) {
        auto pose=sim.advance(1./60);
        deform(mesh,pose,skin,rig);
        View view(frame*pi/120);
        Shadows shadows(view,pose);
        for(int j=0;j<bones::count;j++) {
            auto p=rig.joint[j];
            check(std::isfinite(dot(p,p)),"nonfinite joint");
            if(frame) check(distance(p,previous[j])<20,"joint discontinuity");
            if(frame && j>=bones::toe(0) && j<bones::tail) {
                int foot=(j-bones::toe(0))/4;
                if(!clearance(pose,foot) && !clearance(last,foot)) {
                    Vec travel{0,0,float(pose.distance-last.distance)};
                    check(distance(p+travel,previous[j])<.001f,"planted toe slid");
                }
            }
            previous[j]=p;
        }
        last=pose;
        for(int i=0;i<4;i++) {
            const auto& a=pose.articulation[i];
            if(a.toe[1].curl>.1f && std::abs(a.yaw)>.05f && std::abs(a.roll)>.05f &&
               std::abs(a.pitch)>.04f && (i<2 || a.hock>.08f)) tucked[i]=true;
            Vec sole=rig.joint[bones::leg(i)+bones::legCount-1];
            check(distance(sole,pose.paw[i]-Vec{0,i<2?12.f:11.f,0})<.001f,"detached pad");
            Vec center=view.project({sole.x,0,sole.z});
            auto s=shadows.spot[i];
            check(std::abs(s.x-center.x)<.001f && std::abs(s.y-center.y)<.001f,"floating shadow");
            if(sole.y>10) check(s.opacity<.2f && s.radius>30,"swing shadow too dark");
            if(sole.y==0) check(s.opacity>.3f && s.radius==26,"lost contact shadow");
        }
    }
    for(bool active:tucked) check(active,"gait did not articulate every paw");
    Posture lifted;
    lifted.paw[0].y+=8;
    Surface up,down;
    deform(mesh,lifted,up);
    deform(mesh,Posture{},down);
    float range=0;
    for(size_t i=0;i<up.size();i++) {
        auto b=mesh.bindings[i];
        if(b.part==Part::Arm && b.side==0 && b.ring==4)
            range=std::max(range,std::abs(up[i].p.x-down[i].p.x));
    }
    // 7% of a half width of 20.
    check(range>1 && range<1.5f,"pad compression missing or excessive");
}

static void response(const Mesh& mesh) {
    Surface base,after;
    int worst=0;
    for(int hz:{30,60,120,144,165,240}) {
        Animator sim;
        sim.select(Action::Sit);
        for(int i=0;i<hz;i++) sim.advance(1./hz);
        check(!sim.active(),"cue did not settle");
        sim.select(Action::Lie);
        for(int i=0;i<hz*3/5;i++) sim.advance(1./hz);
        Animator control=sim;
        sim.select(Action::Stand);
        int first=0;
        for(int i=1;i<=hz/2;i++) {
            auto p=sim.advance(1./hz),q=control.advance(1./hz);
            check(sim.playing()==Action::Lie,"cue cut short a transition");
            deform(mesh,q,base);
            deform(mesh,p,after);
            float tip=0;
            for(size_t j=0;j<base.size();j++) {
                float d=distance(base[j].p,after[j].p);
                if(mesh.vertices[j].paint==Ear) tip=std::max(tip,d);
                else check(d==0,"cue moved body");
            }
            if(!first && tip>=1 && p.attention>.1f) first=i;
            if(i==hz/10) check(p.ears[0]>p.ears[1] && p.ears[1]>.35f,"ears not staggered");
        }
        check(first && first*1000<=hz*50,"late eye/ear response");
        worst=std::max(worst,(first*1000000+hz-1)/hz);
    }
    // A stationary manual selection still has to finish its acknowledgement.
    Animator idle;
    idle.select(Action::Sit);
    check(idle.active(),"lost wakeup");
    for(int i=0;i<240 && idle.active();i++) idle.advance(1./240);
    auto end=idle.advance(0);
    check(!idle.active() && !end.attention && !end.ears[0] && !end.ears[1],"feedback kept host awake");
    std::printf("Slowest sampled ear displacement >=1 and eye response >0.1: %d us\n",worst);
}

int main() {
    Mesh mesh=Sculpt{}.build();
    binding(mesh);
    contacts(mesh);
    response(mesh);
    std::printf("%d controls, %zu weighted vertices, 720 contact frames passed\n",
                bones::count,mesh.vertices.size());
}
