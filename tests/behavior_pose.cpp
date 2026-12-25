#include "npr/behavior_pose.hpp"
#include "npr/stage.hpp"
#include <cstdio>
#include <cstdlib>

using namespace paw::npr;
using B=paw::Behavior;
static float distance(Vec a,Vec b) {return std::sqrt(dot(a-b,a-b));}
static Scene sample(B action,float t,bool rim,paw::Style style={}) {
    Scene s{};
    if(rim) Visit::rim(s);else Route::sample(s,0);
    behaviorPose(s,action,t,style);
    return s;
}
// The extremes the scheduler can draw.
constexpr paw::Style styles[]={{},{1.14f,.24f,true},{.84f,-.24f,false}};
static void replay(B action,bool rim=false,paw::Style style={}) {
    int tick=0;
    auto check=[&](bool ok,const char* why) {
        if(!ok) {
            std::fprintf(stderr,"behavior %d tick %d: %s\n",int(action),tick,why);
            std::exit(1);
        }
    };
    bool prone=action>=B::Loaf && action<=B::Roll;
    auto rest=sample(B::Lie,1,false);
    auto desk=sample(B::None,0,rim);
    Scene prev{};
    float change=0;
    static const Stage stage;
    auto& mesh=stage.cat;
    Surface out;
    int contacts=0;
    for(;tick<=480;tick++) {
        auto s=sample(action,tick/480.f,rim,style);
        auto& p=s.pose;
        auto& base=(prone || (action==B::Lie && tick==480) ||
                     (action==B::Wake && tick==0))?rest:desk;
        auto delta=[&](const Scene& other) {
            auto& q=other.pose;
            float d=distance(s.root.origin,other.root.origin);
            for(int i=0;i<4;i++) d+=distance(p.paw[i],q.paw[i]);
            for(float x:{p.hip-q.hip,p.shoulder-q.shoulder,p.chest-q.chest,p.nod-q.nod,
                p.tilt-q.tilt,p.yaw-q.yaw,p.ears[0]-q.ears[0],p.ears[1]-q.ears[1],
                p.blink-q.blink,p.breath-q.breath,p.tail[0].sweep-q.tail[0].sweep,
                p.tail[0].curl-q.tail[0].curl,p.bodyRoll-q.bodyRoll,p.jaw-q.jaw,p.fluff-q.fluff,
                p.slouch-q.slouch,p.twist-q.twist,p.bend-q.bend,p.arch-q.arch,p.squash-q.squash,
                p.gather-q.gather,p.coil-q.coil,p.tongue-q.tongue,p.lick-q.lick,p.gazeX-q.gazeX,p.gazeY-q.gazeY})
                d+=20*std::abs(x);
            return d+std::abs(p.lean-q.lean)+std::abs(p.balance-q.balance)+distance(p.neck,q.neck);
        };
        if(!tick || tick==480) check(delta(base)<.001f,"endpoint");
        if(tick) check(delta(prev)<15,"discontinuity");
        change=std::max(change,delta(base));
        int supports=0;
        for(int i=0;i<4;i++) {
            LegIK leg(p,i);
            Vec sole=s.root.world(leg.sole);
            check(!leg.limited,"IK limit");
            if(rim) {
                // The ledge carries the cat. The hind legs are out of sight.
                if(i<2) check(distance(sole,Bench::ledge(i))<.001f,"rim");
                ++supports;
                continue;
            }
            check(sole.y>=-.001f,"floor");
            if(sole.y<.001f) ++supports;
            // A rolled or curled trunk carries its paws. Its own ground check is below.
            if(tick && sole.y<.0001f && !Settle::active(p) && !Settle::active(prev.pose)) {
                auto last=prev.root.world(LegIK(prev.pose,i).sole);
                if(last.y<.0001f) check(distance(last,sole)<.001f,"sliding contact");
            }
            if(i>=2) continue;
            auto press=s.bench.press[i];
            if(press.drop>0) {
                check(distance(sole,Bench::key(press.key)-Vec{0,press.drop,0})<.001f,"cap");
                contacts|=1<<i;
            }
            if(i && s.grip==1) {
                check(distance(sole,s.bench.mouse)<.001f,"mouse");
                if(distance(sole,Bench::mouseRest)>3) contacts|=2;
            }
        }
        check(supports>0,"all paws airborne");
        // Turning into the lying pose steps one or two paws at a time.
        if(action==B::Lie || action==B::Wake) check(supports>=2,"hop while settling");
        prev=s;
        if(tick%30==0) for(float angle:{0.f,pi/4,pi/2,pi,1.5f*pi}) {
            auto view=Stage::camera(angle,s);
            stage.compose(view,s,out);
            for(size_t i=0;i<mesh.vertices.size();i++) {
                auto v=view.project(out[i].p);
                if(rim && v.y>Stage::edge) continue;
                check(std::min({v.x,400-v.x,v.y,340-v.y,v.z,View::depth-v.z})>12,"framing");
            }
        }
        if(tick%8==0 && !rim) {
            deform(mesh,p,out);
            float low=1e6f;
            for(auto v:out) {
                Vec q=s.root.world(v.p);
                low=std::min(low,q.y);
                check(std::isfinite(dot(q,q)) && q.y>=-.001f,"floor penetration");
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
            if(Settle::active(p)) check(std::abs(low)<.001f,"floating body");
        }
    }
    check(change>1,"static");
    check(contacts==(action==B::Type?3:action==B::KeyPlay?1:action==B::MousePlay?2:0),"contacts");
}
// Variation has to be visible, and each expression has to reach its peak.
static void variety() {
    auto check=[](bool ok,const char* why) {
        if(!ok) {std::fprintf(stderr,"%s\n",why);std::exit(1);}
    };
    int mirrored=0;
    for(int i=1;i<int(B::Count);i++) if(symmetric(B(i))) {
        float side=0,vigor=0;
        for(int tick=0;tick<=48;tick++) {
            float t=tick/48.f;
            auto a=sample(B(i),t,false).pose,b=sample(B(i),t,false,{1,0,true}).pose;
            auto c=sample(B(i),t,false,{1.14f,0,false}).pose;
            side=std::max(side,std::abs(a.yaw-b.yaw)+std::abs(a.tilt-b.tilt)+std::abs(a.twist-b.twist)+
                               distance(a.paw[0],b.paw[0])/40);
            vigor=std::max(vigor,std::abs(a.nod-c.nod)+std::abs(a.tilt-c.tilt)+std::abs(a.yaw-c.yaw)+
                                 std::abs(a.lean-c.lean)/40);
        }
        mirrored+=side>.05f;
        // A grooming paw always travels its full reach.
        if(exact(B(i))) check(vigor<.0001f,"contact scaled by vigor");
    }
    std::printf("%d mirrored leaves\n",mirrored);
    check(mirrored>=12,"too few mirrored leaves");
    float jaw=0,closed=0;
    for(int tick=0;tick<=240;tick++) {
        auto p=sample(B::Yawn,tick/240.f,false).pose;
        jaw=std::max(jaw,p.jaw);
        if(p.jaw>.9f) closed=std::max(closed,p.blink);
    }
    check(jaw>.9f && closed>.9f,"half-hearted yawn");
    auto curled=sample(B::Curl,.5f,false).pose;
    check(curled.coil>.99f && curled.blink>.99f,"open curl");
}
static bool within(const Mesh& mesh,const Surface& skin,Vec p) {
    // Count crossings of the closed skull along a skewed ray.
    int hits=0;
    for(size_t j=0;j<mesh.indices.size();j+=3) {
        if(mesh.vertices[mesh.indices[j]].paint!=Head) continue;
        auto local=[&](size_t k) {
            Vec v=skin[mesh.indices[j+k]].p-p;
            return Vec{v.x-.0137f*v.y,v.y,v.z-.0071f*v.y};
        };
        Vec a=local(0),b=local(1),c=local(2);
        if(a.y<0 && b.y<0 && c.y<0) continue;
        float u=cross(b,c).y,v=cross(c,a).y,w=cross(a,b).y;
        if((u<0 || v<0 || w<0) && (u>0 || v>0 || w>0)) continue;
        if(u+v+w!=0 && (u*a.y+v*b.y+w*c.y)/(u+v+w)>0) ++hits;
    }
    return hits%2!=0;
}
// A lick needs a tongue that reaches the fur, and the arm that brings the paw
// has to come from below the cheek rather than through it.
static void grooming(const Mesh& mesh) {
    auto check=[](bool ok,B action,int tick,const char* why) {
        if(!ok) {std::fprintf(stderr,"behavior %d tick %d: %s\n",int(action),tick,why);std::exit(1);}
    };
    Surface skin;
    for(B action:{B::None,B::LickPaw,B::WashFace,B::Groom,B::Scratch}) {
        float reach=0,nearest=1e6f;
        int laps=0;
        bool out=false;
        for(int tick=0;tick<=240;tick++) {
            auto p=sample(action,tick/240.f,false).pose;
            deform(mesh,p,skin);
            bool now=p.tongue>.6f;
            laps+=now && !out;out=now;
            reach=std::max(reach,p.tongue);
            Vec low{1e6f,1e6f,1e6f},high{-1e6f,-1e6f,-1e6f};
            for(size_t i=0;i<skin.size();i++) if(mesh.vertices[i].paint==Head) {
                Vec q=skin[i].p;
                low={std::min(low.x,q.x),std::min(low.y,q.y),std::min(low.z,q.z)};
                high={std::max(high.x,q.x),std::max(high.y,q.y),std::max(high.z,q.z)};
            }
            auto near=[&](Vec q) {
                return q.x>low.x && q.y>low.y && q.z>low.z && q.x<high.x && q.y<high.y && q.z<high.z;
            };
            if(p.tongue>.2f) check(p.jaw>.08f,action,tick,"licked through closed lips");
            for(size_t i=0;i<skin.size();i++) {
                auto& b=mesh.bindings[i];
                if(mesh.vertices[i].paint==Tongue) {
                    if(!p.tongue) {
                        if(tick%30==0) check(within(mesh,skin,skin[i].p),action,tick,"tongue left out");
                    } else if(b.ring==TongueShape::rows) {
                        for(size_t k=0;k<skin.size();k++) {
                            auto part=mesh.bindings[k].part;
                            bool fur=action==B::Groom?part==Part::Torso || part==Part::Arm:
                                     part==Part::Arm && mesh.bindings[k].ring<=wrist;
                            if(fur) nearest=std::min(nearest,distance(skin[i].p,skin[k].p));
                        }
                    }
                }
                // The pad may press into the fur. The forearm stays outside.
                if(tick%6==0 && b.part==Part::Arm && b.ring>=wrist && b.ring<=bones::legRows[2] && near(skin[i].p))
                    check(!within(mesh,skin,skin[i].p),action,tick,"forearm through the face");
            }
        }
        bool licks=action==B::LickPaw || action==B::WashFace || action==B::Groom;
        check(licks==(reach>.6f),action,0,"missing or stray tongue");
        if(!licks) continue;
        check(laps>=2 && nearest<9,action,laps,"tongue never met the fur");
        std::printf("leaf %d: %d laps, tongue to fur %.1f\n",int(action),laps,nearest);
    }
}
// An argument picks one style, so the three can run side by side.
int main(int argc,char** argv) {
    int only=argc>1?std::atoi(argv[1]):-1;
    if(only<=0) {variety();grooming(Sculpt{}.build());}
    for(int i=1;i<int(B::Count);i++) {
        B b=B(i);
        if(b==B::Approach || b==B::Return) {
            for(int tick=0;tick<=480;tick++) {
                Scene s{};
                float t=tick/480.f;
                Route::sample(s,1+Route::count*t,b==B::Return);
                auto before=s.pose;
                behaviorPose(s,b,t,styles[tick%3]);
                for(int foot=0;foot<4;foot++)
                    if(LegIK(s.pose,foot).limited || distance(before.paw[foot],s.pose.paw[foot])>0)
                        return 3;
            }
        } else for(int k=0;k<int(std::size(styles));k++)
            if(only<0 || only==k) replay(b,b==B::Rub || b==B::WaitPet,styles[k]);
    }
    replay(B::SlowBlink,true);
    for(float sign:{-1.f,1.f}) {
        auto s=sample(B::None,0,false);
        s.pointer={sign,-sign};
        behaviorPose(s,B::TrackMouse,.5f);
        if(s.pose.gazeX!=sign || s.pose.gazeY!=-sign ||
           s.pose.yaw*sign<.5f || s.pose.nod*sign>-.2f) return 2;
    }
}
