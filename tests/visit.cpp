#include "npr/sill.hpp"
#include <cstdio>
#include <cstdlib>

using namespace paw;
using namespace paw::npr;
static const char* scope="";
static int tick=0;
static void check(bool ok,const char* why) {
    if(ok) return;
    std::fprintf(stderr,"%s, tick %d: %s\n",scope,tick,why);
    std::exit(1);
}
static float distance(Vec a,Vec b) {return std::sqrt(dot(a-b,a-b));}
constexpr double dt=1./240;

// Each jump on its own: reachable paws, firm contacts and no hole in the desk.
static void jumps(const Stage& stage) {
    Surface skin;
    for(float drop:{Visit::shortest,60.f,Visit::usual,1200.f,Visit::longest}) for(bool up:{false,true}) {
        scope=up?"jump up":"jump down";
        const int length=up?Visit::boundTicks(drop):Visit::leapTicks(drop);
        Scene last;
        float fastest=0;
        for(tick=0;tick<=length;tick++) {
            Scene s;
            if(up) Visit::bound(s,float(tick),drop);else Visit::leap(s,float(tick),drop);
            Scene join;
            if(tick==(up?length:0)) {
                // The walk continues from the very same contacts.
                Route::sample(join,up?1.f:1.f+Route::count,up);
                check(distance(join.root.origin,s.root.origin)<.001f &&
                      std::abs(join.root.heading-s.root.heading)<.001f,"jump does not meet the walk");
                for(int i=0;i<4;i++)
                    check(distance(LegIK(join.pose,i).sole,LegIK(s.pose,i).sole)<.001f,"paw does not meet the walk");
            }
            if(tick==(up?0:length)) check(Visit::unseen(s,drop),"still in sight behind the taskbar");
            for(int i=0;i<4;i++) {
                LegIK leg(s.pose,i);
                check(!leg.limited,"paw out of reach");
                if(!tick) continue;
                LegIK was(last.pose,i);
                Vec now=s.root.world(leg.sole),before=last.root.world(was.sole);
                if(std::abs(now.y)<.0001f && std::abs(before.y)<.0001f && s.root.origin.y>=0)
                    check(distance(now,before)<.002f,"sliding paw");
                check(distance(leg.sole,was.sole)<6,"paw jumped under the body");
            }
            if(tick) {
                float speed=distance(s.root.origin,last.root.origin);
                // Gravity is the only thing that changes the speed in the air.
                if(std::abs(s.root.origin.y)>1 && std::abs(last.root.origin.y)>1 && !Visit::unseen(s,drop) && fastest)
                    check(std::abs(speed-fastest)<.25f,"uneven flight");
                fastest=speed;
            }
            if(tick%6==0 && s.root.origin.y>=0) {
                deform(stage.cat,s.pose,skin);
                for(auto& v:skin) check(s.root.world(v.p).y>=-.001f,"through the desk");
            }
            last=s;
        }
    }
}

// Only the paws and the head pass the edge, and the paws keep hold of it.
static void ledge(const Stage& stage) {
    Surface skin;
    for(int phase=0;phase<2;phase++) {
        scope=phase?"duck":"climb";
        const int length=phase?Visit::dropTicks:Visit::climbTicks;
        int first[2]{},hold[2]{};
        bool seen=false,eyes=false;
        Scene last;
        for(tick=0;tick<=length;tick++) {
            Scene s;
            if(phase) Visit::drop(s,float(tick));else Visit::climb(s,float(tick));
            check(s.perched,"left the taskbar");
            if(tick==(phase?length:0)) check(Visit::unseen(s,Visit::usual),"still in sight");
            for(int i=0;i<2;i++) {
                LegIK leg(s.pose,i);
                check(!leg.limited,"paw out of reach");
                Vec sole=s.root.world(leg.sole)-Bench::ledge(i);
                // Over the edge and not through it.
                if(sole.z>-20) check(sole.y>-.001f,"paw through the edge");
                if(sole.y>0 && !first[i]) first[i]=tick;
                hold[i]+=std::sqrt(dot(sole,sole))<.001f;
                if(tick) check(distance(s.root.world(leg.sole),last.root.world(LegIK(last.pose,i).sole))<6,"paw jumped");
            }
            if(tick) {
                check(distance(s.root.origin,last.root.origin)<4 && std::abs(s.pose.nod-last.pose.nod)<.02f &&
                      std::abs(s.pose.yaw-last.pose.yaw)<.03f && std::abs(s.pose.neck.y-last.pose.neck.y)<1.8f,"jerk");
            }
            last=s;
            if(tick%6) continue;
            deform(stage.cat,s.pose,skin);
            for(size_t i=0;i<skin.size();i++) {
                auto& b=stage.cat.bindings[i];
                Vec q=s.root.world(skin[i].p)-Bench::rim;
                const bool paw=b.part==Part::Arm && b.ring<=wrist+3;
                // The wrist lies on the edge for a moment before the toes hook in.
                if(q.y<-1 && !paw) check(q.z<(b.part==Part::Arm?6:0),"body in front of the taskbar");
                if(q.y<=1) continue;
                check(b.part!=Part::Thigh && b.part!=Part::Curl,"hind legs or tail in sight");
                if(b.part==Part::Torso) check(q.y<24,"shoulders in sight");
                if(b.part==Part::Skull && !phase) {
                    seen=true;
                    eyes|=stage.cat.vertices[i].paint==Eye && q.y>12;
                }
            }
            if(!phase && tick<90) check(!eyes,"eyes before the paws");
        }
        if(!phase) check(first[0] && first[1]>first[0]+20 && seen && eyes,"paws should arrive one by one, then the head");
        check(hold[0]>(phase?40:200) && hold[1]>(phase?40:200),"loose grip");
    }
    scope="peek";
    Scene s;
    Visit::rim(s);
    check(s.close==1,"not at the edge");
    for(int i=0;i<2;i++) check(distance(s.root.world(LegIK(s.pose,i).sole),Bench::ledge(i))<.001f,"paw off the edge");
    // The coat inks skin that turns away from the viewer. The fold above a
    // hooked wrist faces the viewer and must not look like an outline.
    for(float t:{60.f,90.f,float(Visit::climbTicks)}) {
        Visit::climb(s=Scene{},t);
        deform(stage.cat,s.pose,skin);
        float seen=0,inked=0;
        const auto& ids=stage.cat.indices;
        for(size_t j=0;j<ids.size();j+=3) {
            const auto& b=stage.cat.bindings[ids[j]];
            if(b.part!=Part::Arm || b.ring<wrist || b.ring>wrist+1) continue;
            const auto &p=skin[ids[j]],&q=skin[ids[j+1]],&r=skin[ids[j+2]];
            const float area=cross(q.p-p.p,r.p-p.p).z;
            if(area<=0) continue;
            seen+=area;
            if(p.n.z+q.n.z+r.n.z<.6f) inked+=area;
        }
        check(inked<.12f*seen,"dark fold on a hooked wrist");
    }
}

struct Layout {
    const char* name;
    Area desk,screen;
    int bar;
};
constexpr Layout layouts[]={
    {"lower right",{1520,706,1920,1046},{0,0,1920,1080},1048},
    {"lower left",{0,700,400,1040},{0,0,1920,1080},1040},
    {"upper middle",{900,20,1300,360},{0,0,1920,1080},1040},
    {"behind the bar",{700,760,1100,1100},{0,0,1920,1080},1040},
    {"left monitor at 175%",{-3000,900,-2300,1495},{-3840,-200,0,1960},1876},
    {"narrow portrait",{60,300,460,640},{0,0,480,1920},1880},
};

// Follow whole trips on the desktop, including calls and refusals half way.
// The head may never jump, and no part of the cat may leave its own picture.
static void trips(const Stage& stage,const Layout& place,double change,int cat) {
    Surface skin;
    Sill sill(place.desk,place.screen,place.bar);
    const float scale=place.desk.width()/float(Sill::width);
    Workbench desk;
    desk.seatNow(cat);
    desk.setLive(true);
    for(int i=0;i<60;i++) desk.advance(dt);
    desk.taskbar(sill.drop(),sill.byRight());
    check(sill.byRight()==(place.desk.left+place.desk.right<place.screen.left+place.screen.right),"wrong side");
    desk.beckon({});
    Point last{};
    bool had=false,left=false,moved=false,arrived=false,flipped=false,perched=false,back=false;
    int since=0,hidden=0;
    for(tick=1;tick<45*240;tick++) {
        auto s=desk.advance(dt);
        if(change && tick==int(change*240)) desk.retreat();
        if(s.close==1 && !arrived) {arrived=true;since=tick;}
        if(arrived && tick==since+48) desk.retreat();
        // Change the mind once more on the way down.
        if(arrived && !back && cat%2 && tick==since+110) {desk.beckon({});back=true;arrived=false;}
        if(!desk.away()) {
            // Home again, or called off before it got up.
            if(left || (change && tick>change*240+480)) break;
            continue;
        }
        left=true;
        auto p=sill.at(s,desk);
        bool unseen=desk.unseen(s);
        check(p.shot.empty==unseen,"empty picture");
        if(s.perched!=perched) {
            check(unseen,"picture moved to the taskbar in full view");
            flipped=moved=true;perched=s.perched;
        }
        // The way between the two pictures takes a few frames on any screen.
        if(!unseen && moved) check(hidden>=40,"too short to change pictures");
        hidden=unseen?hidden+1:0;
        moved=unseen && moved;
        if(unseen) {had=false;continue;}
        if(s.perched) check(p.x+200*scale>place.screen.left && p.x+200*scale<place.screen.right &&
                            p.y==place.bar-int(std::lround(Stage::edge*scale)),"peeks off the taskbar");
        if(p.cut) check(!s.perched,"cut through the paws");
        // The head stands for the whole cat. A frame on a fast screen is two ticks.
        if(tick%2) continue;
        auto view=Stage::camera(0,s,p.shot);
        const bool full=tick%16==0;
        stage.compose(view,s,skin,nullptr,nullptr,nullptr,nullptr,p.shot);
        Vec head{};
        int n=0;
        for(size_t i=0;i<stage.cat.vertices.size();i++) {
            float paint=stage.cat.vertices[i].paint;
            if(paint==Head) {head=head+skin[i].p;++n;}
            if(!full) continue;
            Vec q=view.project(skin[i].p);
            if(p.y+q.y*scale>place.bar) continue;
            check(q.x>(paint==Whisker?6:12) && q.x<(paint==Whisker?394:388) && q.y>12 && q.y<Sill::height &&
                  q.z>4 && q.z<View::depth-4,"cat cropped by its picture");
        }
        Vec q=view.project(head*(1.f/n));
        Point now{(p.x+q.x*scale)/scale,(p.y+q.y*scale)/scale};
        // A long fall is fast. Everything else moves gently.
        float reach=s.root.origin.y<0 && !s.perched?1.2f+1.05f*std::sqrt(.125f*(sill.drop()+300)):desk.aloft()?5.f:2.6f;
        float d=float(std::hypot(now.x-last.x,now.y-last.y));
        if(had) check(d<2*reach,"jump on the screen");
        last=now;had=true;
    }
    check(tick<45*240,"never came home");
    check(flipped || change,"never reached the taskbar");
}

static void geometry() {
    scope="geometry";
    Sill low({1520,706,1920,1046},{0,0,1920,1080},1048),high({1520,106,1920,446},{0,0,1920,1080},1048);
    check(low.drop()<high.drop() && !low.byRight(),"drop");
    // Moving the desk up a pixel makes the way down a pixel longer.
    float unit=(high.drop()-low.drop())/600;
    check(std::abs(unit*Stage::deskZoom*std::cos(Stage::deskLift)-1)<.001f,"drop per pixel");
    // The paws rest on the first row of the taskbar.
    Workbench cat;
    cat.taskbar(low.drop(),low.byRight());
    cat.beckon({});
    Scene s;
    for(int i=0;i<7*240;i++) s=cat.advance(dt);
    check(s.close==1,"no visit");
    auto place=low.at(s,cat);
    auto view=Stage::camera(0,s,place.shot);
    // Project the ledge like the renderer does: through the bar that hides the cat.
    static const Stage stage;
    Surface out;
    stage.compose(view,s,out,nullptr,nullptr,nullptr,nullptr,place.shot);
    float top=1000;
    for(size_t i=stage.cat.vertices.size();i<out.size();i++)
        if(stage.batch.vertices[i].v==Stage::Hold) top=std::min(top,view.project(out[i].p).y);
    check(std::abs(place.y+top-1048)<1,"edge off the taskbar");
    // Clicks reach the face, but not the taskbar or the desktop beside it.
    int x=place.x+200;
    check(low.touches(place,x,1048-80) && !low.touches(place,x,1050) && !low.touches(place,x-150,1000) &&
          !low.touches(place,x,1048-230),"touch");
    check(low.beside(place,x+130,1048-80) && low.beside(place,x,1048-200) && !low.beside(place,x,1050) &&
          !low.beside(place,x+300,1000) && !low.beside(place,x,500),"play area");
    // It looks towards the pointer.
    check(low.gaze(x-400,600).x<-.4 && low.gaze(x+300,600).x>.3 && low.gaze(x,100).y<low.gaze(x,1000).y,"gaze");
    // The window covers every picture of the trip and stays on its screen.
    auto whole=low.bounds(false),picture=low.picture(place);
    check(whole.left<=picture.left && whole.right>=picture.right && whole.top<=picture.top &&
          whole.bottom>=picture.bottom && whole.bottom<=1080,"bounds");
    // A desk dragged along the bar does not take a peeking cat with it.
    Sill moved({900,706,1300,1046},{0,0,1920,1080},1048);
    moved.stay(low);
    check(moved.at(s,cat).x==place.x,"slid along the taskbar");
}

int main(int argc,char** argv) {
    static const Stage stage;
    // Parts for CTest to run side by side.
    int part=argc>1?std::atoi(argv[1]):-1;
    if(part<=0) {jumps(stage);ledge(stage);geometry();}
    int n=0;
    for(auto& place:layouts) for(double change:{0.,1.1,1.9,2.6,3.4}) {
        ++n;
        if(part>=0 && n%4!=part) continue;
        scope=place.name;
        trips(stage,place,change,n%2);
    }
}
