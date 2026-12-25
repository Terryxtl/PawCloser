#include "../src/npr/rig.hpp"
#include "../src/npr/workbench.hpp"
#include "../src/npr/contact.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;

static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static float distance(Vec a,Vec b) {
    Vec d=a-b;
    return std::sqrt(dot(d,d));
}
static void lengths(const LegIK& k,int foot) {
    bool fore=foot<2;
    auto l=fore?forelimb:hindlimb;
    check(std::abs(distance(k.root,k.bend)-l.upper)<.001f,"upper link stretched");
    check(std::abs(distance(k.bend,fore?k.wrist:k.lower)-l.lower)<.001f,"lower link stretched");
    if(!fore) check(std::abs(distance(k.lower,k.wrist)-l.distal)<.001f,"metatarsus stretched");
    check(k.bend.y>0 && k.lower.y>0 && k.sole.y>=0,"underground joint");
    check(k.sole.x*(foot%2?1:-1)>=18,"crossed midline");
    Vec axis=unit(k.wrist-k.root);
    Vec pole{(foot%2?1.f:-1.f)*(fore?.07f:.18f),0,fore?-1.f:1.f};
    Vec plane=pole-axis*dot(axis,pole);
    check(dot(k.bend-k.root,plane)>0,"reversed elbow or stifle");
    if(!fore) check(dot(k.lower-k.wrist,plane)<0,"reversed hock");
    check(distance(cross(k.frame.x,k.frame.y),k.frame.z)<.0001f,"paw frame flipped");
}
// Count intersections with the actual deformed triangles of this limb only.
// A torso or another paw can hide a misplaced joint in a whole-body test.
struct LimbVolumes {
    std::vector<size_t> triangles[4];

    explicit LimbVolumes(const Mesh& mesh) {
        for(size_t t=0;t<mesh.indices.size();t+=3) {
            auto b=mesh.bindings[mesh.indices[t]];
            if(b.part==Part::Arm || b.part==Part::Thigh)
                triangles[b.side+(b.part==Part::Arm?0:2)].push_back(t);
        }
    }
    bool inside(const Mesh& mesh,const Surface& skin,int foot,Vec joint) const {
        // Shear an oblique ray onto +X to avoid the regular ring seams.
        auto local=[&](size_t index) {
            Vec v=skin[mesh.indices[index]].p-joint;
            return Vec{v.x,v.y-.317f*v.x,v.z+.523f*v.x};
        };
        int hits=0;
        for(size_t t:triangles[foot]) {
            Vec a=local(t),b=local(t+1),c=local(t+2);
            if((a.y>0 && b.y>0 && c.y>0)||(a.y<0 && b.y<0 && c.y<0)) continue;
            float u=cross(b,c).x,v=cross(c,a).x,w=cross(a,b).x;
            if((u<0 || v<0 || w<0) && (u>0 || v>0 || w>0)) continue;
            if(u+v+w!=0 && (u*a.x+v*b.x+w*c.x)/(u+v+w)>0) ++hits;
        }
        return hits%2!=0;
    }
    // With every paw channel at its limit a joint may come close to the skin.
    void verify(const Mesh& mesh,const Surface& skin,const Skeleton& rig,float slack=0) const {
        // Exclude the cap, sole and toe tips which belong on the surface.
        for(int foot=0;foot<4;foot++) for(int k=1;k<=4;k++) {
            const Vec* joint=rig.joint+bones::leg(foot)+k;
            Vec core=blend(joint[-1],joint[1],.5f)-*joint;
            float reach=std::sqrt(dot(core,core));
            if(!inside(mesh,skin,foot,*joint+core*(slack/std::max(slack,reach+.001f)))) {
                std::fprintf(stderr,"foot %d, control %d\n",foot,k);
                throw std::runtime_error("joint outside its limb");
            }
        }
    }
};

static void highFive(const Mesh& mesh,const LimbVolumes& volumes) {
    Surface skin;
    Skeleton rig;
    for(bool rim:{false,true}) for(int side:{-1,1}) for(float y:{-1.f,1.f}) {
        Workbench desk;
        desk.setLive(true);
        if(rim) desk.beckon({});
        for(int n=0;n<65;n++) desk.advance(.1);
        int foot=side>0;
        check(desk.gesture({paw::Gesture::Five,{side*(y<0?.05:1.),y}}),"high five refused");
        for(int tick=1;tick<=384;tick++) {
            auto p=desk.advance(1./240).pose;
            LegIK k(p,foot);
            check(!k.limited && std::abs(distance(k.root,k.bend)-forelimb.upper)<.001f &&
                  std::abs(distance(k.bend,k.wrist)-forelimb.lower)<.001f,"high five reach");
            if(tick%4) continue;
            deform(mesh,p,skin,rig);
            for(int j=1;j<=4;j++)
                check(volumes.inside(mesh,skin,foot,rig.joint[bones::leg(foot)+j]),"raised joint outside arm");
        }
    }
}

static void transitions(const Mesh& mesh,const LimbVolumes& volumes) {
    Surface skin;
    Skeleton rig;
    Animator demo;
    for(int j=0;j<720;j++) {
        deform(mesh,demo.advance(1./60),skin,rig);
        volumes.verify(mesh,skin,rig);
    }
    constexpr Action choices[]={Action::Sit,Action::Lie,Action::Crawl,Action::Stand};
    for(Action from:choices) for(Action to:choices) {
        if(from==to) continue;
        Animator sim;
        sim.select(from);
        for(int j=0;j<720;j++) sim.advance(1./240);
        sim.select(to);
        Vec bend[4]{},lower[4]{};
        for(int j=0;j<720;j++) {
            Posture p=sim.advance(1./240);
            if(j%4==3) {
                deform(mesh,p,skin,rig);
                volumes.verify(mesh,skin,rig);
            }
            for(int i=0;i<4;i++) {
                LegIK k(p,i);
                lengths(k,i);
                check(!k.limited,"unreachable gait target");
                if(j) check(distance(k.bend,bend[i])<6 && distance(k.lower,lower[i])<6,"joint jumped");
                bend[i]=k.bend;
                lower[i]=k.lower;
            }
        }
    }
}
static void extremes(const Mesh& mesh,const LimbVolumes& volumes) {
    Skeleton rig;
    Surface skin;
    for(Action a:{Action::Sit,Action::Lie,Action::Stand,Action::Crawl}) {
        Animator sim;
        sim.select(a);
        for(int j=0;j<180;j++) sim.advance(1./60);
        for(int mask=0;mask<16;mask++) for(int goal=0;goal<5;goal++) {
            auto p=sim.advance(0);
            for(int i=0;i<4;i++) {
                auto& q=p.articulation[i];
                q.pitch=mask&1?1.f:-1.f;
                q.roll=mask&2?1.f:-1.f;
                q.yaw=mask&4?1.f:-1.f;
                q.hock=mask&8?1.f:-1.f;
                for(int j=0;j<4;j++) q.toe[j]={j%2?q.hock:-q.hock,j%2?q.roll:-q.roll};
                if(goal==0) p.paw[i].y=-20;
                if(goal==1) p.paw[i].z+=500;
                if(goal==2) p.paw[i].z-=500;
                if(goal==3) p.paw[i]={0,300,i<2?55.f:-60.f};
                if(goal==4) p.paw[i].y+=20;
            }
            deform(mesh,p,skin,rig);
            // No behaviour asks for a paw far overhead without presenting its
            // pad. The clamped leg must keep its joints, not a natural shape.
            const bool shaped=goal!=3;
            if(shaped) volumes.verify(mesh,skin,rig,6);
            View view(.72f);
            Shadows shadow(view,p);
            for(int i=0;i<4;i++) {
                LegIK k(p,i);
                lengths(k,i);
                if(goal<4) check(k.limited,"missed unreachable target");
                Vec q=view.project({k.sole.x,0,k.sole.z});
                check(std::abs(q.x-shadow.spot[i].x)+std::abs(q.y-shadow.spot[i].y)<.001f,
                      "shadow used requested position");
            }
            for(auto& v:skin) check(v.p.y>=-.001f,"pad penetrated floor");
            size_t folded=0;
            for(size_t j=0;j<mesh.indices.size();j+=3) {
                auto& x=skin[mesh.indices[j]];
                auto& y=skin[mesh.indices[j+1]];
                auto& z=skin[mesh.indices[j+2]];
                folded+=dot(cross(y.p-x.p,z.p-x.p),x.n+y.n+z.n)<=0;
            }
            // Every channel at its limit may crease a few hidden triangles.
            check(folded<=8,"folded mesh");
        }
    }
}
static void articulation(const Mesh& mesh) {
    Surface rest,moved;
    Skeleton start,end;
    for(int i=0;i<4;i++) {
        Posture p;
        p.paw[i].y+=20;
        deform(mesh,p,rest,start);
        int base=bones::leg(i);
        for(auto field:{&PawControl::pitch,&PawControl::yaw,&PawControl::roll,&PawControl::hock}) {
            if(i<2 && field==&PawControl::hock) continue;
            auto q=p;
            q.articulation[i].*field=.19f;
            deform(mesh,q,moved,end);
            check(distance(start.joint[base+6],end.joint[base+6])<.001f,"rotation moved sole");
            int joint=field==&PawControl::hock?base+3:bones::toe(i);
            check(distance(start.joint[joint],end.joint[joint])>.4f,"inactive rotation");
            float change=0;
            for(size_t j=0;j<rest.size();j++)
                change=std::max(change,distance(rest[j].p,moved[j].p));
            check(change>.3f,"rotation missing from mesh");
        }
        for(int digit=0;digit<4;digit++) for(auto field:{&ToeControl::curl,&ToeControl::splay}) {
            auto q=p;
            q.articulation[i].toe[digit].*field=.2f;
            deform(mesh,q,moved,end);
            int tip=bones::toe(i,digit);
            for(int j=0;j<bones::count;j++) {
                float d=distance(start.joint[j],end.joint[j]);
                check(j==tip?d>1:d==0,"toe channel not isolated");
            }
            float change=0;
            for(size_t j=0;j<rest.size();j++) {
                float d=distance(rest[j].p,moved[j].p);
                if(!d) continue;
                auto w=bones::weights(mesh.bindings[j],Paint(int(mesh.vertices[j].paint)));
                check((w.id[2]==tip && w.w[2]>0)||(w.id[3]==tip && w.w[3]>0),"unrelated skin moved");
                change=std::max(change,d);
            }
            check(change>1,"toe did not deform mesh");
        }
    }
}
int main() {
    auto mesh=Sculpt{}.build();
    check(std::abs(forelimb.upper/forelimb.lower-99.f/106)<.02f,"upper arm proportion");
    check(std::abs(hindlimb.upper/hindlimb.lower-105.f/112)<.02f,"thigh proportion");
    LimbVolumes volumes(mesh);
    highFive(mesh,volumes);
    transitions(mesh,volumes);
    extremes(mesh,volumes);
    articulation(mesh);
    std::puts("3200 mesh containment checks (16 points each), 4 IK chains, 12 transitions at 240 Hz, 320 limit cases and 16 independent toes passed");
}
