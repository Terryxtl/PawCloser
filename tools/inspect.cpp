// Review tool for posture, gait, contact and cost. It plays the same clips as
// the desktop, from any side, with the rig drawn on top.
//   inspect sheet <clip> <columns> <views> <width> [debug] [from] [to]   P6 image
//   inspect video <clip> <views> <width> [debug]                       raw RGB24, 60 fps
// debug adds up 1 for the rig, proxies, foot trails, pressed skin (magenta) and
// the CPU time of the last 90 frames with a line per millisecond, 2 for tinted
// and 4 for plain clay. Append @<n> to a clip for another cat.
//   inspect clear <clip,...>                                           deepest overlap per pair
//   inspect trace <clip>                                               per frame CSV
//   inspect metrics <clip,...>                                         motion faults and smoothness
//   inspect cost                                                       CPU time per frame
// Views are degrees round the cat, or "top". Clips are listed by "inspect clips".
#include "frame.hpp"
#include "clearance.hpp"
#include "clips.hpp"
#include "../src/npr/motion_metrics.hpp"
#include <atomic>
#include <chrono>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <thread>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

using namespace paw::npr;
template<class F> static void parallel(size_t n,F f) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    size_t workers=std::max(1u,std::min(std::thread::hardware_concurrency(),16u));
    for(size_t w=0;w<std::min(n,workers);w++) pool.emplace_back([&]{for(size_t i;(i=next++)<n;) f(i);});
    for(auto& t:pool) t.join();
}
static View viewOf(const std::string& v,const Scene& s) {
    if(v=="top" && !s.perched) return View(0,1.45f);
    return Stage::camera(float(std::atof(v.c_str()))*pi/180,s);
}
// A cell of a sheet: one view of one frame, supersampled twice per axis.
struct Cell {
    int w,h;
    std::vector<unsigned char> rgb;
};
// Carries world points into a rendered cell, framed from two vertices of the
// posed cat.
struct Lens {
    View view;
    Placement root;
    Vec from,to; // a vertex in the world and on the stage
    float zoom;
    int width,aa;
    Vec place(Vec world) const {
        auto q=view.project(to+(world-from)*zoom);
        float k=width*aa/400.f;
        return {q.x*k,q.y*k,q.z};
    }
    // A point of the cat's own space.
    Vec at(Vec p) const {return place(root.world(p));}
};
static void drawRig(Frame& frame,const Lens& lens,const Posture& pose,const Skeleton& rig) {
    for(int j=0;j<bones::count;j++) {
        int up=bones::parent(j);
        if(up<0) continue;
        Vec tint=j<bones::head?Vec{.95f,.25f,.25f}:j<bones::leg(0)?Vec{.9f,.5f,.9f}:j<bones::leg(2)?Vec{.1f,.75f,.95f}:
                 j<bones::toe(0)?Vec{.25f,.85f,.35f}:j<bones::tail?Vec{.95f,.85f,.2f}:Vec{.95f,.6f,.2f};
        frame.line(lens.at(rig.joint[up]),lens.at(rig.joint[j]),tint,1.6f);
        frame.dot(lens.at(rig.joint[j]),tint,2.6f);
    }
    for(auto& c:Proxies::of(pose,rig).part) {
        frame.ring(lens.at(c.a),c.ra*lens.zoom*lens.width*lens.aa/400,{1,1,1});
        frame.ring(lens.at(c.b),c.rb*lens.zoom*lens.width*lens.aa/400,{1,1,1});
    }
}
// Skin that gives way to whatever touches it.
static void drawPressed(Frame& frame,const Lens& lens,const Stage& stage,const Scene& s,const Surface& authored,Flesh* loose) {
    Surface soft;
    Skeleton posed;
    stage.dress(s.cat,s.pose,s.root,s.clock,soft,posed,loose,s.give);
    for(size_t i=0;i<soft.size();i++) {
        const Vec d=soft[i].p-authored[i].p;
        if(!std::getenv("PAW_RAW") && dot(d,d)>2.25f)
            frame.dot(lens.at(soft[i].p),blend(Vec{1,.7f,.9f},Vec{.85f,0,.6f},std::min(1.f,std::sqrt(dot(d,d))/10)),1.6f);
    }
}
// CPU time of the last 90 frames over a line per millisecond.
static void drawTimes(Frame& frame,const std::vector<Skin>& skins,int index,float w,float h) {
    const float ms=.05f*h;
    for(int line=0;line<4;line++) frame.line({.03f*w,.22f*h-line*ms,0},{.33f*w,.22f*h-line*ms,0},{.6f,.6f,.6f},1);
    for(int k=std::max(1,index-89);k<=index;k++) {
        auto spot=[&](int j) {return Vec{(.33f-.30f*(index-j)/90)*w,.22f*h-skins[j].ms*ms,0};};
        frame.line(spot(k-1),spot(k),{.1f,.35f,.9f},2);
    }
}
// Where the four paws have been, with a red dot where one is down.
static void drawTrails(Frame& frame,const Lens& lens,const Clip& trail,int index) {
    for(int i=0;i<4;i++) {
        Vec tint=i<2?Vec{.1f,.75f,.95f}:Vec{.25f,.85f,.35f};
        for(int k=std::max(1,index-90);k<=index;k++) {
            auto& m=trail[k-1];
            auto& n=trail[k];
            Vec p=m.root.world(LegIK(m.pose,i).sole),q=n.root.world(LegIK(n.pose,i).sole);
            frame.line(lens.place(p),lens.place(q),tint,1);
            if(!clearance(n.pose,i)) frame.dot(lens.place(q),{1,.2f,.1f},2.2f);
        }
    }
}
static Cell render(const Stage& stage,const Scene& s,const std::string& v,int width,int debug,const std::vector<Skin>& skins,const Clip& trail,int index) {
    constexpr int aa=2;
    int height=width*34/40;
    Frame frame(width*aa,height*aa);
    frame.background(0);
    frame.clay=debug&4?Frame::Plain:debug&2?Frame::Tinted:Frame::Coat;
    auto view=viewOf(v,s);
    Surface skin,second;
    Shadows floor(view,{});
    Skin loose=skins[index];
    auto shadows=stage.compose(view,s,skin,&second,&floor,loose.own(),loose.other());
    if(s.guest.cat>=0) frame.overlay(stage.cat,second,view,0,width*aa,s.guest.pose,s.guest.cat);
    if(v=="top") for(auto& spot:shadows.spot) spot.opacity=0;
    frame.picture(stage,skin,view,0,width*aa,s,shadows);
    if(debug&1) {
        // Recover the framing from two vertices of the posed cat.
        Surface local;
        Skeleton rig;
        deform(stage.cat,s.pose,local,rig,breeds[s.cat].shape);
        Vec a=s.root.world(local[0].p),b=s.root.world(local[local.size()/2].p);
        Vec d=b-a,e=skin[local.size()/2].p-skin[0].p;
        float zoom=std::sqrt(dot(e,e)/dot(d,d));
        const Lens lens{view,s.root,a,skin[0].p,zoom,width,aa};
        drawRig(frame,lens,s.pose,rig);
        drawPressed(frame,lens,stage,s,local,loose.own());
        drawTimes(frame,skins,index,float(width*aa),float(height*aa));
        drawTrails(frame,lens,trail,index);
    }
    return {width,height,frame.pixels(aa)};
}
static void paste(std::vector<unsigned char>& sheet,int stride,const Cell& c,int x,int y) {
    for(int r=0;r<c.h;r++) std::memcpy(&sheet[size_t((y+r)*stride+x)*3],&c.rgb[size_t(r*c.w)*3],size_t(c.w)*3);
}
static int drawSheet(const Stage& stage,int argc,char** argv) {
    auto clip=record(argv[2]);
    int columns=std::atoi(argv[3]),width=std::atoi(argv[5]),height=width*34/40;
    auto views=split(argv[4]);
    int debug=argc>6?std::atoi(argv[6]):0;
    auto skins=soften(stage,clip);
    float from=argc>7?float(std::atof(argv[7])):0,to=argc>8?float(std::atof(argv[8])):1;
    int W=columns*width,H=int(views.size())*height;
    std::vector<unsigned char> sheet(size_t(W*H)*3);
    parallel(size_t(columns)*views.size(),[&](size_t i) {
        int c=int(i%columns),r=int(i/columns);
        float t=columns==1?from:from+(to-from)*c/(columns-1);
        int index=std::clamp(int(t*(clip.size()-1)+.5f),0,int(clip.size())-1);
        paste(sheet,W,render(stage,clip[index],views[r],width,debug,skins,clip,index),c*width,r*height);
    });
    std::printf("P6\n%d %d\n255\n",W,H);
    std::fwrite(sheet.data(),1,sheet.size(),stdout);
    return 0;
}
static int writeVideo(const Stage& stage,int argc,char** argv) {
    Clip clip;
    for(auto& name:split(argv[2])) {auto more=record(name);clip.insert(clip.end(),more.begin(),more.end());}
    auto views=split(argv[3]);
    int width=std::atoi(argv[4]),height=width*34/40;
    int debug=argc>5?std::atoi(argv[5]):0;
    int n=int(views.size()),columns=n>3?(n+1)/2:n,rows=(n+columns-1)/columns;
    int W=columns*width,H=rows*height;
    auto skins=soften(stage,clip);
    constexpr size_t batch=64;
    for(size_t start=0;start<clip.size();start+=batch) {
        size_t count=std::min(batch,clip.size()-start);
        std::vector<std::vector<unsigned char>> out(count,std::vector<unsigned char>(size_t(W*H)*3));
        parallel(count*n,[&](size_t i) {
            size_t f=i/n;int v=int(i%n);
            paste(out[f],W,render(stage,clip[start+f],views[v],width,debug,skins,clip,int(start+f)),v%columns*width,v/columns*height);
        });
        for(auto& o:out) std::fwrite(o.data(),1,o.size(),stdout);
    }
    std::fprintf(stderr,"%dx%d %zu frames\n",W,H,clip.size());
    return 0;
}
static int reportClearance(const Stage& stage,int argc,char** argv) {
    auto names=argc>2 && std::strcmp(argv[2],"all")?split(argv[2]):library();
    Clearance meter(stage.cat);
    std::puts("clip,pair,deepest,ring,frame,frames_over_2,frames");
    for(auto& name:names) {
        auto clip=record(name);
        std::vector<Clearance::Table> tables(clip.size());
        auto skins=soften(stage,clip);
        parallel(clip.size(),[&](size_t i) {
            Surface skin;
            Skeleton rig;
            auto& s=clip[i];
            if(std::getenv("PAW_RAW")) deform(stage.cat,s.pose,skin);
            else stage.dress(s.cat,s.pose,s.root,s.clock,skin,rig,skins[i].own());
            tables[i]=meter.measure(skin);
        });
        for(int a=0;a<solidCount;a++) for(int b=0;b<solidCount;b++) {
            Overlap worst;
            size_t when=0,over=0;
            for(size_t i=0;i<clip.size();i++) {
                auto& o=tables[i][a][b];
                over+=o.depth>2;
                if(o.depth>worst.depth) {worst=o;when=i;}
            }
            if(worst.depth>1) std::printf("%s,%s>%s,%.1f,%d,%zu,%zu,%zu\n",name.c_str(),solidNames[a],solidNames[b],
                                          worst.depth,worst.ring,when,over,clip.size());
        }
    }
    return 0;
}
static int printTrace(const Stage& stage,const std::string& name) {
    // Head, chest and hip travel with the paws, in world space.
    auto clip=record(name);
    std::puts("frame,rootx,rootz,heading,chestx,chesty,chestz,hipx,hipy,hipz,headx,heady,headz,"
              "p0,p1,p2,p3,x0,z0,x1,z1,x2,z2,x3,z3");
    for(size_t i=0;i<clip.size();i++) {
        auto& s=clip[i];
        Surface skin;
        Skeleton rig;
        deform(stage.cat,s.pose,skin,rig);
        auto w=[&](int j) {return s.root.world(rig.joint[j]);};
        Vec c=w(bones::shoulder),h=w(bones::pelvis),k=w(bones::head);
        std::printf("%zu,%.3f,%.3f,%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f",i,s.root.origin.x,s.root.origin.z,
                    s.root.heading,c.x,c.y,c.z,h.x,h.y,h.z,k.x,k.y,k.z);
        for(int f=0;f<4;f++) std::printf(",%.3f",clearance(s.pose,f));
        for(int f=0;f<4;f++) {Vec p=s.root.world(LegIK(s.pose,f).sole);std::printf(",%.3f,%.3f",p.x,p.z);}
        std::puts("");
    }
    return 0;
}
static int reportMetrics(int argc,char** argv) {
    auto names=argc>2 && std::strcmp(argv[2],"all")?split(argv[2]):library();
    std::vector<MotionMetrics> seen(names.size());
    parallel(names.size(),[&](size_t i) {for(auto& s:record(names[i])) seen[i].add(s);});
    std::printf("clip,frames");
    for(auto* fault:MotionMetrics::names) std::printf(",%s,first",fault);
    std::puts(",slide,joint_speed,tip,trunk_rms,head_rms");
    bool clean=true;
    for(size_t i=0;i<names.size();i++) {
        const auto& r=seen[i].report();
        std::printf("%s,%d",names[i].c_str(),r.frames);
        for(int f=0;f<MotionMetrics::count;f++) std::printf(",%d,%d",r.faults[f],r.first[f]);
        std::printf(",%.4f,%.0f,%.1f,%.0f,%.0f\n",r.slide,r.speed,r.tip,r.trunk(),r.head());
        clean=clean && r.clean();
    }
    return clean?0:1;
}
static int reportCost(const Stage& stage,int argc,char** argv) {
    auto names=argc>2 && std::strcmp(argv[2],"all")?split(argv[2]):split("typing,call,home,lickpaw,curl,loaf,actions");
    std::puts("clip,frames,p50_us,p95_us,p99_us,max_us");
    for(auto& name:names) {
        auto clip=record(name);
        Surface skin;
        Flesh loose(stage.cat);
        std::vector<double> us;
        for(int round=0;round<3;round++) for(auto& s:clip) {
            auto view=Stage::camera(0,s);
            auto a=std::chrono::steady_clock::now();
            stage.compose(view,s,skin,nullptr,nullptr,&loose);
            auto b=std::chrono::steady_clock::now();
            if(round) us.push_back(std::chrono::duration<double,std::micro>(b-a).count());
        }
        std::sort(us.begin(),us.end());
        auto q=[&](double p) {return us[size_t(p*(us.size()-1))];};
        std::printf("%s,%zu,%.0f,%.0f,%.0f,%.0f\n",name.c_str(),us.size(),q(.5),q(.95),q(.99),us.back());
    }
    return 0;
}
int main(int argc,char** argv) {
    std::string mode=argc>1?argv[1]:"";
#ifdef _WIN32
    if(mode=="sheet" || mode=="video") _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(mode=="clips") {
        for(auto& n:library()) std::puts(n.c_str());
        return 0;
    }
    static const Stage stage;
    if(mode=="sheet" && argc>5) return drawSheet(stage,argc,argv);
    if(mode=="video" && argc>4) return writeVideo(stage,argc,argv);
    if(mode=="clear") return reportClearance(stage,argc,argv);
    if(mode=="trace" && argc>2) return printTrace(stage,argv[2]);
    if(mode=="metrics") return reportMetrics(argc,argv);
    if(mode=="cost") return reportCost(stage,argc,argv);
    std::fputs("inspect sheet|video|clear|trace|metrics|cost|clips ...\n",stderr);
    return 2;
}
