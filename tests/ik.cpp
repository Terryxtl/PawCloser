#include "../src/npr/rig.hpp"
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
static void transitions() {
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
static void extremes(const Mesh& mesh) {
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
            deform(mesh,p,skin);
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
            for(size_t j=0;j<mesh.indices.size();j+=3) {
                auto& x=skin[mesh.indices[j]];
                auto& y=skin[mesh.indices[j+1]];
                auto& z=skin[mesh.indices[j+2]];
                check(dot(cross(y.p-x.p,z.p-x.p),x.n+y.n+z.n)>0,"folded mesh");
            }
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
    transitions();
    extremes(mesh);
    articulation(mesh);
    std::puts("4 IK chains, 12 transitions at 240 Hz, 320 limit cases and 16 independent toes passed");
}
