// Offline reference, for art review on a machine without D3D. Render a
// fixed view or stream a full revolution or a posture cycle as RGB24.
#include "frame.hpp"
#include "reel.hpp"
#include "bench_views.hpp"
#include "../src/npr/sill.hpp"
#include <map>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

using namespace paw::npr;

// Arguments that are left out take the fallback. Angles are typed in degrees.
static int intAt(int argc,char** argv,int i,int fallback) {return argc>i?std::atoi(argv[i]):fallback;}
static float angleAt(int argc,char** argv,int i,float fallback) {return (argc>i?float(std::atof(argv[i])):fallback)*pi/180;}
static bool validScale(int scale) {return scale>=10 && scale<=300 && !(scale%10);}
static bool validBackground(int bg) {return bg>=0 && bg<=2;}
static bool validBreed(int cat) {return cat>=0 && cat<breedCount;}
// The pixel width of one cell of a still sheet.
static bool validWidth(int width) {return width>=100 && width<=800 && !(width%20);}

// The <scale> <bg> <view> that most animations start with.
struct Take {
    int scale,bg;
    float angle;
    bool ok() const {return validScale(scale) && validBackground(bg) && std::isfinite(angle);}
};
static Take takeFrom(int argc,char** argv) {
    return {intAt(argc,argv,2,100),intAt(argc,argv,3,0),angleAt(argc,argv,4,0)};
}
// Paper and cat for a composed scene, then out as one frame.
static bool develop(Frame& frame,const Stage& stage,const Surface& skin,const View& view,const Scene& scene,
                    const Shadows& shadows,int bg,int width,int samples,int dx=0,int dy=0) {
    frame.background(bg);
    frame.picture(stage,skin,view,dx,width,scene,shadows,dy);
    return frame.write(samples);
}
// The pads that are down light up over their unlit pigment, kept in `base`.
static void lightPads(Stage& stage,const Scene& scene,std::map<size_t,Vec>& base) {
    for(size_t k=0;k<stage.batch.vertices.size();k++) {
        auto& v=stage.batch.vertices[k];
        if(v.paint!=Prop || v.v==0) continue;
        if(!base.count(k)) base[k]=v.p;
        v.p=base[k];
        for(auto hit:scene.deck.hit) if(v.u==float(Console::litBase+hit.pad)) v.p=v.p*1.35f+Vec{.12f,.12f,.12f};
    }
}
// Playing along to a steady beat, 60 fps:
// --music <scale> <bg> <view> <cat> <bpm> <seconds> [step]
static int filmMusic(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    int who=std::atoi(argv[5]);
    double bpm=std::atof(argv[6]),seconds=std::atof(argv[7]);
    int step=intAt(argc,argv,8,1);
    if(!take.ok() || step<1 || !validBreed(who) || !(bpm>=60 && bpm<=180) || !(seconds>0 && seconds<=600)) return 2;
    constexpr int aa=2;
    Frame frame(take.scale*4*aa,take.scale*34/10*aa);
    Stage stage;
    std::map<size_t,Vec> base; // unlit pigment of the pads
    Surface skin;
    Workbench desk;
    desk.setLive(true);
    desk.seatNow(who);
    desk.setMusic(true);
    for(int i=0;i<seconds*60;i++) {
        double beat=i*bpm/3600;
        paw::Music m;
        m.playing=true;m.confidence=1;m.period=60/bpm;m.phase=beat-std::floor(beat);
        m.level=.7f+.3f*float(std::sin(beat*.2));
        m.bass=.6f+.4f*float(std::sin(beat*.13));m.treble=.6f-.4f*float(std::sin(beat*.13));m.mid=.5f;
        if(i>45) desk.hear(m);
        auto scene=desk.advance(1./60);
        if(i%step) continue;
        auto view=Stage::camera(take.angle,scene);
        auto shadows=stage.compose(view,scene,skin);
        lightPads(stage,scene,base);
        if(!develop(frame,stage,skin,view,scene,shadows,take.bg,take.scale*4*aa,aa)) return 1;
    }
    return 0;
}
// All nine keyboards. Rows are ANSI, ISO and JIS, columns the three
// sizes: --boards <scale> [view]
static int drawBoards(int argc,char** argv) {
    int scale=std::atoi(argv[2]);
    float angle=angleAt(argc,argv,3,0);
    if(!validScale(scale) || !std::isfinite(angle)) return 2;
    constexpr int aa=2;
    const int cell=scale*4*aa,tall=scale*34/10*aa;
    Frame frame(cell*3,tall*3);
    frame.background(0);
    for(int k=0;k<9;k++) {
        auto& board=paw::Board::of(paw::Standard(k/3),paw::BoardSize(k%3));
        Stage stage(board);
        Surface skin;
        Workbench desk;
        desk.setBoard(board);
        desk.setLive(true);
        for(int i=0;i<30;i++) desk.advance(1./60);
        desk.tap(board.find(0x1c,false));
        for(int i=0;i<8;i++) desk.advance(1./60);
        auto scene=desk.advance(0);
        auto view=Stage::camera(angle,scene);
        auto shadows=stage.compose(view,scene,skin);
        frame.picture(stage,skin,view,cell*(k%3),cell,scene,shadows,tall*(k/3-1));
    }
    return frame.write(aa)?0:1;
}
// A shift change on an idle desk, 60 fps:
// --handoff <scale> <bg> <view> <resident> <newcomer> [step]
static int filmHandoff(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    int from=std::atoi(argv[5]),to=std::atoi(argv[6]);
    int step=intAt(argc,argv,7,1);
    if(!take.ok() || step<1 || !validBreed(from) || !validBreed(to) || from==to) return 2;
    constexpr int aa=2;
    const int width=take.scale*4*aa;
    Frame frame(width,take.scale*34/10*aa);
    Stage stage;
    Surface skin,second;
    Workbench desk;
    desk.setLive(true);
    desk.seatNow(from);
    for(int i=0;i<30;i++) desk.advance(1./60);
    desk.relieve(to);
    for(int i=0,rest=0;rest<45;i++) {
        auto scene=desk.advance(1./60);
        if(!desk.changing()) ++rest;
        if(i%step) continue;
        auto view=Stage::camera(take.angle,scene);
        Shadows floor(view,{});
        auto shadows=stage.compose(view,scene,skin,&second,&floor);
        frame.background(take.bg);
        // The guest's shadow goes under both cats, as in the live renderer.
        if(scene.guest.cat>=0) frame.shade(0,width,floor);
        frame.picture(stage,skin,view,0,width,scene,shadows);
        if(scene.guest.cat>=0)
            frame.overlay(stage.cat,second,view,0,width,scene.guest.pose,scene.guest.cat);
        if(!frame.write(aa)) return 1;
    }
    return 0;
}
// A strip with a few icons stands in for the taskbar.
static void mockTaskbar(Frame& frame,int w,int h,int edge,float zoom) {
    frame.box(0,edge,w,h-edge,{.93f,.95f,.98f});
    for(int k=0;k<9;k++) frame.box(w/2+int((k*40-176)*zoom),edge+int(12*zoom),int(24*zoom),int(24*zoom),
                                   Vec{.35f+.06f*k,.70f-.04f*k,.86f-.05f*k});
}
// A visit on a mock desktop of 1000 x 640 logical pixels, 60 fps, with the
// two layers of the live windows: --desktop <scale> <desk x> <desk y> [cat] [step] [stay]
static int filmVisit(int argc,char** argv) {
    int scale=std::atoi(argv[2]),who=intAt(argc,argv,5,0),step=intAt(argc,argv,6,1);
    float stay=argc>7?float(std::atof(argv[7])):1.5f;
    if(!validScale(scale) || step<1 || !validBreed(who)) return 2;
    constexpr int aa=2;
    const int w=10*scale*aa,h=64*scale/10*aa;
    const float zoom=scale*aa/100.f;
    const int left=int(std::atoi(argv[3])*zoom),top=int(std::atoi(argv[4])*zoom);
    const paw::Area window{left,top,left+4*scale*aa,top+scale*34/10*aa};
    const int edge=h-int(48*zoom);
    const Sill sill(window,{0,0,w,h},edge);
    Frame frame(w,h);
    Stage stage;
    Surface skin;
    Workbench desk;
    desk.setLive(true);
    desk.seatNow(who);
    desk.taskbar(sill.drop(),sill.byRight());
    for(int i=0;i<30;i++) desk.advance(1./60);
    desk.beckon({});
    for(int i=0,rest=0,rim=0;rest<30 && i<3600;i++) {
        auto scene=desk.advance(1./60);
        if(desk.atRim() && ++rim==int(stay*60)) desk.retreat();
        if(rim && !desk.away()) ++rest;
        if(i%step) continue;
        frame.background(2);
        mockTaskbar(frame,w,h,edge,zoom);
        auto layer=[&](const Shot& shot,int x,int y,int cut) {
            auto view=Stage::camera(0,scene,shot);
            auto shadows=stage.compose(view,scene,skin,nullptr,nullptr,nullptr,nullptr,shot);
            frame.layer(stage,skin,view,x,window.width(),scene.pose,shadows,y-(h-window.height())/2,scene.cat,shot,scene.perched,cut);
        };
        Shot still;
        still.layer=Shot::Desk;
        still.empty=desk.away();
        layer(still,window.left,window.top,h);
        if(still.empty) {
            auto place=sill.at(scene,desk);
            layer(place.shot,place.x,place.y,place.cut?edge:h);
        }
        if(!frame.write(aa)) return 1;
    }
    return 0;
}
// One autonomous sequence or gesture response on an idle desk, with its real
// entry and exit: --play <scale> <bg> <view> <behavior> [skip seconds]
// and --respond <scale> <bg> <view> <gesture> <rim> <side>. 60 fps.
// Runs until `active` has been true and then false for 45 ticks.
template<class Active> static int followThrough(const Take& take,Workbench& cat,Active active) {
    constexpr int aa=2;
    Frame frame(take.scale*4*aa,take.scale*34/10*aa);
    Stage stage;
    Surface skin;
    bool started=false;
    for(int i=0,rest=0;i<60*60 && rest<45;i++) {
        auto scene=cat.advance(1./60);
        const bool busy=active(i);
        started|=busy;
        if(started && !busy) ++rest;
        auto view=Stage::camera(take.angle,scene);
        auto shadows=stage.compose(view,scene,skin);
        if(!develop(frame,stage,skin,view,scene,shadows,take.bg,take.scale*4*aa,aa)) return 1;
    }
    return 0;
}
static int filmPlay(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    int id=std::atoi(argv[5]);
    if(!take.ok()) return 2;
    Workbench cat;
    cat.setLive(true);
    cat.configure({true});
    int lead=argc>6?std::atoi(argv[6])*60:60;
    // The last tick of the lead is the first one that is filmed.
    for(int i=0;i<lead && i!=lead-1;i++) cat.advance(1./60);
    if(!cat.rehearse(paw::Behavior(id))) return 2;
    auto previous=paw::Behavior::None;
    return followThrough(take,cat,[&](int i) {
        if(previous!=cat.behavior())
            std::fprintf(stderr,"%d,%d\n",i,int(cat.behavior()));
        previous=cat.behavior();
        return cat.behavior()!=paw::Behavior::None;
    });
}
static int filmResponse(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    int id=std::atoi(argv[5]);
    if(!take.ok()) return 2;
    Workbench cat;
    cat.setLive(true);
    cat.configure({false});
    const bool rim=std::atoi(argv[6]);
    if(rim) cat.beckon({});
    const int lead=rim?384:60;
    for(int i=0;i<lead;i++) cat.advance(1./60);
    if(!cat.gesture({paw::Gesture(id),{std::atoi(argv[7])?.6:-.6,-.25}})) return 2;
    return followThrough(take,cat,[&](int) {return cat.reacting()!=paw::Gesture::None;});
}
using Reel=paw::Performance<Workbench>;
// The studies of one performance. `next` advances tick i and returns the scene,
// or nothing for a tick that is not exported.
template<class Next> static int filmReel(const Take& take,Reel& reel,int frames,Next next) {
    constexpr int aa=2;
    Frame frame(take.scale*4*aa,take.scale*34/10*aa);
    Stage stage;
    Surface skin;
    for(int i=0;i<frames;i++) {
        const std::optional<Scene> scene=next(i);
        if(!scene) continue;
        auto view=Stage::camera(take.angle,*scene);
        auto shadows=stage.compose(view,*scene,skin);
        int dx=int(std::round(reel.window.x*take.scale*aa/100));
        int dy=int(std::round(reel.window.y*take.scale*aa/100));
        if(!develop(frame,stage,skin,view,*scene,shadows,take.bg,take.scale*4*aa,aa,dx,dy)) return 1;
    }
    return 0;
}
static int filmBench(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    if(!take.ok()) return 2;
    Reel reel;
    return filmReel(take,reel,reel.frames,[&](int) {return reel.next();});
}
static int filmReturn(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    if(!take.ok()) return 2;
    Reel reel;
    // Start the return study at the ledge. Use only desktop inputs and
    // the normal simulation clock, including the first key after sitting.
    reel.cat.beckon({0,0});
    for(int i=0;i<6*reel.fps;i++) reel.cat.advance(1./reel.fps);
    return filmReel(take,reel,9*reel.fps,[&](int i) {
        if(i==reel.fps) reel.cat.retreat();
        return reel.cat.advance(1./reel.fps);
    });
}
static int filmGestures(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    if(!take.ok()) return 2;
    Reel reel;
    return filmReel(take,reel,19*reel.fps,[&](int i) {
        using paw::Gesture;
        if(i==60) reel.cat.gesture({Gesture::Beckon,{.3,-.7}});
        if(i>=420 && i<510 && i%4==0)
            reel.cat.gesture({Gesture::Track,{1.6*paw::ramp(i,420,510)-.8,-.4}});
        if(i==510) reel.cat.gesture({Gesture::Five,{.65,0}});
        if(i==615) reel.cat.gesture({Gesture::Pet,{0,-.7}});
        if(i==690) reel.cat.gesture({Gesture::Push});
        return reel.cat.advance(1./reel.fps);
    });
}
static int filmExtended(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    if(!take.ok()) return 2;
    Reel reel;
    return filmReel(take,reel,15*reel.fps,[&](int i) {
        if(i%120==30) {
            int id=int(paw::Gesture::Wave)+i/120;
            if(id<int(paw::Gesture::Count))
                reel.cat.gesture({paw::Gesture(id),{i/120%2?-.6:.6,-.25}});
        }
        return reel.cat.advance(1./reel.fps);
    });
}
// An uninterrupted 30-minute session without any scripted cues.
// Advance at 60 Hz, export every other sample at 30 fps.
static int filmAutonomy(int argc,char** argv) {
    const Take take=takeFrom(argc,argv);
    if(!take.ok()) return 2;
    Reel reel;
    int first=intAt(argc,argv,5,0),last=intAt(argc,argv,6,1800);
    if(first<0 || first>=last || last>1800) return 2;
    // As on the desktop, nobody pretends to type.
    reel.cat.show(Demo::Rest);
    reel.cat.configure({});
    auto previous=paw::Behavior::None;
    return filmReel(take,reel,last*reel.fps,[&](int i) -> std::optional<Scene> {
        auto scene=reel.cat.advance(1./reel.fps);
        auto action=reel.cat.behavior();
        if(i>=first*reel.fps && previous!=action) {
            std::fprintf(stderr,"%d,%d\n",i,int(action));
        }
        previous=action;
        if(i<first*reel.fps || i%2) return std::nullopt;
        return scene;
    });
}
// The bench performance at its sample ticks, each at three window sizes.
static int drawBenchScales() {
    constexpr int aa=2;
    Frame row(1200*aa,476*aa);
    Study study;
    Stage stage;
    Surface surface;
    int tick=0,bg=0;
    std::printf("P6\n1200 %d\n255\n",476*int(std::size(views)));
    for(auto shot:views) {
        Scene scene;
        while(tick<shot.frame) {scene=study.advance(1./60); ++tick;}
        auto view=Stage::camera(shot.angle,scene);
        auto shadows=stage.compose(view,scene,surface);
        row.background(bg++%3);
        int x=20;
        for(int width:{160,400,560}) {
            row.picture(stage,surface,view,x*aa,width*aa,scene,shadows);
            x+=width+20;
        }
        if(!row.write(aa)) return 1;
    }
    return 0;
}
// The front view at three sizes on each paper.
static int drawScales() {
    const Mesh mesh=Sculpt{}.build();
    constexpr int aa=4;
    Frame row(1260*aa,476*aa);
    std::printf("P6\n1260 1428\n255\n");
    for(int b=0;b<3;b++){
        row.background(b);
        row.render(mesh,View(0),50*aa,160*aa);
        row.render(mesh,View(0),280*aa,400*aa);
        row.render(mesh,View(0),700*aa,560*aa);
        if(!row.write(aa)) return 1;
    }
    return 0;
}
// Every breed on one sheet. Rows: front, three-quarter, side and back.
static int drawCats(int argc,char** argv) {
    const Mesh mesh=Sculpt{}.build();
    constexpr int aa=2;
    int width=intAt(argc,argv,2,300),only=intAt(argc,argv,3,-1);
    if(!validWidth(width) || only>=breedCount) return 2;
    int columns=only<0?breedCount:1;
    std::printf("P6\n%d %d\n255\n",width*columns,width*34/40*4);
    for(float angle:{0.f,pi/4,pi/2,pi}) {
        Frame row(width*columns*aa,width*34/40*aa);
        row.background(0);
        for(int i=0;i<columns;i++)
            row.render(mesh,View(angle),i*width*aa,width*aa,{},only<0?i:only);
        if(!row.write(aa)) return 1;
    }
    return 0;
}
// A row of front views of one cat, one for each pose: [width] [cat]
static int drawFaces(int argc,char** argv,const std::vector<Posture>& poses) {
    const Mesh mesh=Sculpt{}.build();
    constexpr int aa=2;
    const int columns=int(poses.size());
    int width=intAt(argc,argv,2,400),cat=intAt(argc,argv,3,0);
    if(!validWidth(width) || !validBreed(cat)) return 2;
    std::printf("P6\n%d %d\n255\n",width*columns,width*34/40);
    Frame row(width*columns*aa,width*34/40*aa);
    row.background(0);
    for(int i=0;i<columns;i++) row.render(mesh,View(0),i*width*aa,width*aa,poses[i],cat);
    return row.write(aa)?0:1;
}
// One cat with its pupils from a slit to wide open.
static int drawPupils(int argc,char** argv) {
    std::vector<Posture> poses(5);
    for(int i=0;i<int(poses.size());i++) poses[i].pupil=i*.25f;
    return drawFaces(argc,argv,poses);
}
// The expressions the eyes are made of: plain, wide, lowered, smiling with
// open and shut eyes, asleep, winking, cross-eyed and sparkling.
static int drawEyes(int argc,char** argv) {
    struct Look {float blink,pupil;EyeShape eyes;};
    constexpr Look looks[]={{0,.7f,{}},{0,.95f,{1,0,0,0,0}},{0,.45f,{-.5f,0,0,0,0}},{0,.7f,{0,.6f,0,0,0}},
                            {1,.7f,{0,1,0,0,0}},{1,.7f,{}},{0,.8f,{.3f,.4f,1,0,.6f}},{0,.8f,{.3f,0,0,1,0}},
                            {0,1,{.6f,0,0,0,1}},{.3f,.7f,{0,.6f,0,0,.3f}}};
    std::vector<Posture> poses;
    for(auto& look:looks) {
        Posture pose;
        pose.blink=look.blink;pose.pupil=look.pupil;pose.eyes=look.eyes;
        poses.push_back(pose);
    }
    return drawFaces(argc,argv,poses);
}
// One frame of the cat alone, as the default picture and the loops show it.
static bool shoot(Frame& frame,const Mesh& mesh,int bg,float angle,int width,const Posture& pose,int samples) {
    frame.background(bg);
    frame.render(mesh,View(angle),0,width,pose);
    return frame.write(samples);
}
// A still with a P6 header: <view> <scale> <bg>. Also where an unknown mode or
// one with too few arguments ends up.
static int drawStill(int argc,char** argv) {
    const Mesh mesh=Sculpt{}.build();
    int scale=intAt(argc,argv,2,100),bg=intAt(argc,argv,3,0);
    if(!validScale(scale) || !validBackground(bg)) return 2;
    int w=scale*4,h=scale*34/10,aa=4;
    Frame frame(w*aa,h*aa);
    std::printf("P6\n%d %d\n255\n",w,h);
    // The angle is checked only after the header has gone out.
    float angle=angleAt(argc,argv,1,0);
    if(!std::isfinite(angle)) return 2;
    return shoot(frame,mesh,bg,angle,w*aa,Posture{},aa)?0:1;
}
// A full revolution of the resting cat: --reel [scale] [bg]
static int filmTurn(int argc,char** argv) {
    const Mesh mesh=Sculpt{}.build();
    int scale=intAt(argc,argv,2,100),bg=intAt(argc,argv,3,0);
    if(!validScale(scale) || !validBackground(bg)) return 2;
    constexpr int aa=2;
    Frame frame(scale*4*aa,scale*34/10*aa);
    for(int i=0;i<480;i++)
        if(!shoot(frame,mesh,bg,i*2*pi/480,scale*4*aa,Posture{},aa)) return 1;
    return 0;
}
// 720 ticks of postures from one side: [scale] [bg] [view]
template<class Step> static int filmPostures(int argc,char** argv,const Mesh& mesh,Step step) {
    int scale=intAt(argc,argv,2,100),bg=intAt(argc,argv,3,0);
    if(!validScale(scale) || !validBackground(bg)) return 2;
    constexpr int aa=2;
    Frame frame(scale*4*aa,scale*34/10*aa);
    float angle=angleAt(argc,argv,4,60.f);
    if(!std::isfinite(angle)) return 2;
    for(int i=0;i<720;i++)
        if(!shoot(frame,mesh,bg,angle,scale*4*aa,step(i),aa)) return 1;
    return 0;
}
static int filmActions(int argc,char** argv) {
    const Mesh mesh=Sculpt{}.build();
    Animator animator;
    // Prime the trailing joints so the exported loop also crosses its seam
    // with the previous cycle's velocity. The desktop keeps running normally.
    for(int i=0;i<720;i++) animator.advance(1./60);
    return filmPostures(argc,argv,mesh,[&](int) {return animator.advance(1./60);});
}
// Request a rise mid-descent, replace two pending poses, then
// ask to sit during a stride. Keep frame numbers zero-based.
static void interrupt(Animator& animator,int i) {
    switch(i) {
    case 0: animator.select(Action::Sit); break;
    case 30: animator.select(Action::Lie); break;
    case 55: animator.select(Action::Stand); break;
    case 130: animator.select(Action::Sit); break;
    case 146: animator.select(Action::Lie); break;
    case 157: animator.select(Action::Crawl); break;
    case 355: animator.select(Action::Sit); break;
    case 510: animator.cycle(); break;
    }
}
static int filmInterrupts(int argc,char** argv) {
    const Mesh mesh=Sculpt{}.build();
    Animator animator;
    return filmPostures(argc,argv,mesh,[&](int i) {
        interrupt(animator,i);
        auto pose=animator.advance(1./60);
        const char* names[]={"sit","lie","crawl","stand"};
        const char* phases[]={"hold","transition","stride","brake"};
        std::fprintf(stderr,"%d,%s,%s,%s\n",i,names[int(animator.target())],
                     names[int(animator.playing())],phases[int(animator.currentSegment())]);
        return pose;
    });
}

int main(int argc,char** argv) {
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)==-1) return 1;
#endif
    const std::string mode=argc>1?argv[1]:"";
    if(mode=="--music" && argc>7) return filmMusic(argc,argv);
    if(mode=="--boards" && argc>2) return drawBoards(argc,argv);
    if(mode=="--handoff" && argc>6) return filmHandoff(argc,argv);
    if(mode=="--desktop" && argc>4) return filmVisit(argc,argv);
    if(mode=="--play" && argc>5) return filmPlay(argc,argv);
    if(mode=="--respond" && argc>7) return filmResponse(argc,argv);
    if(mode=="--bench") return filmBench(argc,argv);
    if(mode=="--return") return filmReturn(argc,argv);
    if(mode=="--gestures") return filmGestures(argc,argv);
    if(mode=="--extended") return filmExtended(argc,argv);
    if(mode=="--autonomy") return filmAutonomy(argc,argv);
    if(mode=="--bench-scales" && argc==2) return drawBenchScales();
    if(mode=="--scales" && argc==2) return drawScales();
    if(mode=="--cats") return drawCats(argc,argv);
    if(mode=="--pupils") return drawPupils(argc,argv);
    if(mode=="--eyes") return drawEyes(argc,argv);
    if(mode=="--interrupts") return filmInterrupts(argc,argv);
    if(mode=="--actions") return filmActions(argc,argv);
    if(mode=="--reel") return filmTurn(argc,argv);
    return drawStill(argc,argv);
}
