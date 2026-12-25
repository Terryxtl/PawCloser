#include "npr/stage.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace paw::npr;
static int tick=0,pairA=0,pairB=0;
static void check(bool ok,const char* why) {
    if(ok) return;
    std::fprintf(stderr,"cats %d -> %d, tick %d: %s\n",pairA,pairB,tick,why);
    std::exit(1);
}
static float distance(Vec a,Vec b) {return std::sqrt(dot(a-b,a-b));}
static Scene sample(int at) {
    Scene s;
    s.cat=pairA;
    Handoff::sample(s,at,pairB);
    return s;
}
struct Body {
    const Mesh& mesh;
    Surface skin;
    Vec low{},high{};
    void pose(const Posture& p,const Placement& root,int cat) {
        Skeleton rig;
        deform(mesh,p,skin,rig,breeds[cat].shape);
        low={1e6f,1e6f,1e6f};high=low*-1;
        for(auto& v:skin) {
            v.p=root.world(v.p);
            low={std::min(low.x,v.p.x),std::min(low.y,v.p.y),std::min(low.z,v.p.z)};
            high={std::max(high.x,v.p.x),std::max(high.y,v.p.y),std::max(high.z,v.p.z)};
        }
    }
    // Winding along +Z. Parts overlap, so count signed crossings.
    bool contains(Vec q) const {
        if(q.x<low.x || q.y<low.y || q.z<low.z || q.x>high.x || q.y>high.y || q.z>high.z) return false;
        int winding=0;
        for(size_t i=0;i<mesh.indices.size();i+=3) {
            if(mesh.vertices[mesh.indices[i]].paint==Whisker) continue;
            Vec a=skin[mesh.indices[i]].p-q,b=skin[mesh.indices[i+1]].p-q,c=skin[mesh.indices[i+2]].p-q;
            float u=b.x*c.y-b.y*c.x,v=c.x*a.y-c.y*a.x,w=a.x*b.y-a.y*b.x;
            if(!((u>0 && v>0 && w>0) || (u<0 && v<0 && w<0))) continue;
            if((u*a.z+v*b.z+w*c.z)/(u+v+w)>0) winding+=u>0?1:-1;
        }
        return winding!=0;
    }
};
static void props(const Body& s) {
    for(size_t i=0;i<s.skin.size();i++) {
        Vec q=s.skin[i].p;
        check(std::isfinite(dot(q,q)) && q.y>=-.001f,"below floor");
        if(std::abs(q.x-Bench::mouseRest.x)<15 && std::abs(q.z-Bench::mouseRest.z)<23)
            check(q.y>=18.999f,"mouse penetration");
        if(std::abs(q.x-paw::Board::centerX)<79 && std::abs(q.z-106)<26) check(q.y>=Bench::keyHeight-.001f,"key penetration");
    }
}
static void contacts(const Posture& p,const Placement& root,const Posture& q,const Placement& last,float speed=1.8f) {
    for(int i=0;i<4;i++) {
        LegIK leg(p,i),before(q,i);
        check(!leg.limited,"IK limit");
        // A jump lifts the whole body, so look for the floor of the desk.
        if(leg.sole.y<.0001f && before.sole.y<.0001f && root.origin.y==0 && last.origin.y==0)
            check(distance(root.world(leg.sole),last.world(before.sole))<.002f,"sliding paw");
        check(distance(root.world(leg.sole),last.world(before.sole))<7.2f+speed,"paw jump");
    }
    check(distance(root.origin,last.origin)<speed,"root jump");
}
static void geometry(const Mesh& mesh,int step) {
    Body a{mesh,{},{},{}},b{mesh,{},{},{}};
    float nearest=1e6f;
    Scene last=sample(1);
    for(tick=1;tick<=Handoff::length;tick++) {
        auto s=sample(tick);
        contacts(s.pose,s.root,last.pose,last.root);
        contacts(s.guest.pose,s.guest.root,last.guest.pose,last.guest.root);
        last=s;
        bool touch=tick>=Handoff::Touch-30 && tick<=Handoff::Part;
        if(tick%step && !(touch && tick%10==0)) continue;
        a.pose(s.pose,s.root,pairA);
        b.pose(s.guest.pose,s.guest.root,pairB);
        props(a);props(b);
        int hits=0,newer=0;float where=0;
        for(auto* pair:{&a,&b}) {
            auto& other=pair==&a?b:a;
            for(size_t i=0;i<pair->skin.size();i+=2) {
                if(mesh.vertices[i].paint==Whisker || !other.contains(pair->skin[i].p)) continue;
                Vec q=pair->skin[i].p;
                if(std::getenv("TUNE")) {++hits;where=mesh.vertices[i].paint;if(pair==&b) ++newer;continue;}
                std::fprintf(stderr,"%s part %d paint %.0f at %.1f %.1f %.1f\n",pair==&a?"resident":"newcomer",
                             int(mesh.bindings[i].part),mesh.vertices[i].paint,q.x,q.y,q.z);
                check(false,"cats overlap");
            }
        }
        if(hits) std::printf("tick %d: %d (%d newcomer) paint %.0f\n",tick,hits,newer,where);
        if(touch) {
            for(size_t i=0;i<a.skin.size();i+=3) if(mesh.vertices[i].paint==Head)
                for(size_t j=0;j<b.skin.size();j+=3) if(mesh.vertices[j].paint==Head)
                    nearest=std::min(nearest,distance(a.skin[i].p,b.skin[j].p));
        }
    }
    if(std::getenv("TUNE") || nearest>10) std::fprintf(stderr,"gap %.2f\n",nearest);
    check(nearest<10,"foreheads never met");
}
// The resident turns while it gets up and keeps moving until it is gone.
static void leaving() {
    auto rump=[](const Scene& s) {return s.root.world({0,0,-33-45*s.pose.chest});};
    pairB=1;
    float middle=0;
    Scene last=sample(Handoff::Part-1);
    for(tick=Handoff::Part;tick<=Handoff::length;tick++) {
        auto s=sample(tick);
        bool planted[4];
        for(int i=0;i<4;i++) planted[i]=LegIK(s.pose,i).sole.y<.0001f;
        check((planted[0] || planted[1]) && (planted[2] || planted[3]),"lost support while leaving");
        if(!middle && s.pose.chest>.5f) middle=s.root.heading+2*pi;
        const float moved=distance(s.root.origin,last.root.origin);
        if(tick>Handoff::Part+48) check(moved>.15f,"stopped on the way out");
        check(rump(s).x>rump(last).x-.05f,"stepped back on the way out");
        last=s;
    }
    check(middle>.4f && middle<1.2f,"rose first and turned afterwards");
}
// The change starts and ends on the ordinary desk pose, at every rate.
static void schedule() {
    double finish=0;
    for(int hz:{30,60,120,144,165,240}) {
        Workbench desk;
        desk.setLive(true);
        desk.advance(.1);
        check(desk.relieve(3) && desk.changing() && desk.resident()==0 && desk.expected()==3,"request");
        check(!desk.listening() && !desk.calm(),"input during change");
        int frames=0;
        Scene last=desk.advance(0),s;
        while(desk.changing()) {
            s=desk.advance(1./hz);
            check(++frames<30*hz,"never finished");
            if(s.guest.cat>=0) check(!desk.relieve(5),"replaced a running change");
            if(hz==240 && last.guest.cat>=0 && s.guest.cat<0) {
                // Compare the newcomer's last pose with the desk it takes over.
                for(int i=0;i<4;i++) check(distance(s.pose.paw[i],last.guest.pose.paw[i])<.01f,"seat paw");
                check(std::abs(s.pose.yaw-last.guest.pose.yaw)<.01f &&
                      std::abs(s.pose.nod-last.guest.pose.nod)<.01f &&
                      std::abs(s.pose.blink-last.guest.pose.blink)<.08f &&
                      std::abs(s.pose.tail[5].sweep-last.guest.pose.tail[5].sweep)<.01f &&
                      std::abs(s.pose.tail[5].curl-last.guest.pose.tail[5].curl)<.02f &&
                      last.wide==0 && last.pan==0,"seat jump");
            }
            last=s;
        }
        double seconds=double(frames)/hz;
        if(!finish) finish=seconds;
        check(std::abs(seconds-finish)<.05 && desk.resident()==3 && desk.listening(),"finish");
    }
}
static void requests() {
    // A later choice replaces one still waiting for the current action.
    Workbench desk;
    for(int i=0;i<30;i++) desk.advance(1./60); // demo typing
    check(desk.relieve(4) && desk.relieve(7) && desk.expected()==7,"replace pending");
    check(desk.relieve(0) && !desk.changing(),"cancel pending");
    check(!desk.relieve(-1) && !desk.relieve(breedCount),"bounds");
    // Finish the visit, the return and the seat before the change begins.
    desk.beckon({});
    for(int i=0;i<300;i++) desk.advance(1./60);
    desk.relieve(7);
    bool walked=false;
    int guard=0;
    while(desk.changing()) {
        auto s=desk.advance(1./60);
        walked|=s.guest.cat<0 && s.depart>0;
        check(++guard<60*60,"stuck behind visit");
    }
    check(walked && desk.resident()==7,"visit cut short");
    // Call the newcomer while the change is still running.
    desk.relieve(2);
    for(int i=0;i<200;i++) desk.advance(1./60);
    check(desk.advance(0).guest.cat==2,"change not running");
    desk.beckon({});
    bool arrived=false;
    for(int i=0;i<60*30 && !arrived;i++) arrived=desk.advance(1./60).close==1;
    check(arrived && desk.resident()==2,"call lost during change");
    // Lock or suspend mid-change. Come back with the newcomer in the seat.
    desk.recover();
    desk.relieve(9);
    for(int i=0;i<300;i++) desk.advance(1./60);
    desk.recover();
    check(desk.resident()==9 && !desk.changing() && desk.advance(0).guest.cat<0,"recovery");
    // Without the animation the swap still waits for the paws to land.
    desk.setTyping(true);
    for(int i=0;i<20;i++) desk.advance(1./60);
    desk.relieve(1,false);
    for(int i=0;i<240 && desk.changing();i++) check(desk.advance(1./60).guest.cat<0,"walk-in shown");
    check(desk.resident()==1 && desk.takeVoice()==CatCall::Arrive && desk.takeVoice()==CatCall::None,"instant");
}
// Every cat must answer a call, walk both ways and settle down again.
static void journeys(const Stage& stage) {
    Surface skin;
    Skeleton rig;
    for(int cat=0;cat<breedCount;cat++) {
        pairA=pairB=cat;
        Workbench desk;
        desk.seatNow(cat);
        desk.setLive(true);
        for(int i=0;i<30;i++) desk.advance(1./60);
        desk.beckon({});
        double arrive=0,home=0;
        Scene last=desk.advance(0);
        for(tick=1;tick<=40*240 && !home;tick++) {
            auto s=desk.advance(1./240);
            // The picture changes while the cat is out of sight behind the taskbar.
            if(s.perched==last.perched)
                contacts(s.pose,s.root,last.pose,last.root,desk.aloft()?8.6f:1.8f);
            last=s;
            if(s.close==1 && !arrive) arrive=tick/240.;
            if(arrive && s.depart==0) home=tick/240.;
            if(tick%40 || s.perched) continue;
            const bool floor=s.root.origin.y>=0;
            deform(stage.cat,s.pose,skin,rig,breeds[cat].shape);
            for(auto& v:skin) {
                Vec q=s.root.world(v.p);
                check(std::isfinite(dot(q,q)) && (!floor || q.y>=-.001f),"journey floor");
                if(q.y<-.001f) continue;
                if(std::abs(q.x-paw::Board::centerX)<79 && std::abs(q.z-106)<26) check(q.y>=Bench::keyHeight-.001f,"journey keys");
                check(std::abs(dot(v.n,v.n)-1)<.001f,"normal");
            }
        }
        check(arrive>0 && home>0,"journey incomplete");
        std::printf("cat %d: rim %.2f s, home %.2f s\n",cat,arrive,home);
    }
}
int main(int argc,char** argv) {
    Stage stage;
    // Independent parts, so CTest can run them side by side.
    const char* part=argc>1?argv[1]:"";
    if(!std::strcmp(part,"schedule")) {leaving();schedule();requests();return 0;}
    if(!std::strcmp(part,"journeys")) {journeys(stage);return 0;}
    if(!std::strcmp(part,"geometry")) {
        int from=argc>2?std::atoi(argv[2]):0,to=argc>3?std::atoi(argv[3]):breedCount;
        // Around the ring every cat plays both roles.
        for(pairA=from;pairA<to;pairA++) {pairB=(pairA+1)%breedCount;geometry(stage.cat,24);}
        return 0;
    }
    return 2;
}
