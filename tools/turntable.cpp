// Offline reference, for art review on a machine without D3D. Render a
// fixed view or stream a full revolution or a posture cycle as RGB24.
#include "frame.hpp"
#include "reel.hpp"
#include "bench_views.hpp"
#include "../src/npr/sill.hpp"
#include <map>
#include <cstdio>
#include <cstdlib>
#include <string>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

int main(int argc,char** argv) {
    using namespace paw::npr;
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)==-1) return 1;
#endif
    // Playing along to a steady beat, 60 fps:
    // --music <scale> <bg> <view> <cat> <bpm> <seconds> [step]
    if(argc>7 && std::string(argv[1])=="--music") {
        int scale=std::atoi(argv[2]),bg=std::atoi(argv[3]),who=std::atoi(argv[5]);
        double bpm=std::atof(argv[6]),seconds=std::atof(argv[7]);
        int step=argc>8?std::atoi(argv[8]):1;
        float angle=float(std::atof(argv[4]))*pi/180;
        if(scale<10 || scale>300 || scale%10 || bg<0 || bg>2 || step<1 || !std::isfinite(angle) ||
           who<0 || who>=breedCount || !(bpm>=60 && bpm<=180) || !(seconds>0 && seconds<=600)) return 2;
        constexpr int aa=2;
        Frame frame(scale*4*aa,scale*34/10*aa);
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
            auto view=Stage::camera(angle,scene);
            auto shadows=stage.compose(view,scene,skin);
            for(size_t k=0;k<stage.batch.vertices.size();k++) {
                auto& v=stage.batch.vertices[k];
                if(v.paint!=Prop || v.v==0) continue;
                if(!base.count(k)) base[k]=v.p;
                v.p=base[k];
                for(auto hit:scene.deck.hit) if(v.u==float(Console::litBase+hit.pad)) v.p=v.p*1.35f+Vec{.12f,.12f,.12f};
            }
            frame.background(bg);
            frame.draw(stage.batch,skin,view,0,scale*4*aa,scene.pose,shadows,0,scene.cat);
            if(!frame.write(aa)) return 1;
        }
        return 0;
    }
    // All nine keyboards. Rows are ANSI, ISO and JIS, columns the three
    // sizes: --boards <scale> [view]
    if(argc>2 && std::string(argv[1])=="--boards") {
        int scale=std::atoi(argv[2]);
        float angle=(argc>3?float(std::atof(argv[3])):0)*pi/180;
        if(scale<10 || scale>300 || scale%10 || !std::isfinite(angle)) return 2;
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
            frame.draw(stage.batch,skin,view,cell*(k%3),cell,scene.pose,shadows,tall*(k/3-1));
        }
        return frame.write(aa)?0:1;
    }
    // A shift change on an idle desk, 60 fps:
    // --handoff <scale> <bg> <view> <resident> <newcomer> [step]
    if(argc>6 && std::string(argv[1])=="--handoff") {
        int scale=std::atoi(argv[2]),bg=std::atoi(argv[3]),from=std::atoi(argv[5]),to=std::atoi(argv[6]);
        int step=argc>7?std::atoi(argv[7]):1;
        float angle=float(std::atof(argv[4]))*pi/180;
        if(scale<10 || scale>300 || scale%10 || bg<0 || bg>2 || step<1 || !std::isfinite(angle) ||
           from<0 || from>=breedCount || to<0 || to>=breedCount || from==to) return 2;
        constexpr int aa=2;
        Frame frame(scale*4*aa,scale*34/10*aa);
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
            auto view=Stage::camera(angle,scene);
            Shadows floor(view,{});
            auto shadows=stage.compose(view,scene,skin,&second,&floor);
            frame.background(bg);
            // The guest's shadow goes under both cats, as in the live renderer.
            if(scene.guest.cat>=0) frame.shade(0,scale*4*aa,floor);
            frame.draw(stage.batch,skin,view,0,scale*4*aa,scene.pose,shadows,0,scene.cat);
            if(scene.guest.cat>=0)
                frame.overlay(stage.cat,second,view,0,scale*4*aa,scene.guest.pose,scene.guest.cat);
            if(!frame.write(aa)) return 1;
        }
        return 0;
    }
    // A visit on a mock desktop of 1000 x 640 logical pixels, 60 fps, with the
    // two layers of the live windows: --desktop <scale> <desk x> <desk y> [cat] [step] [stay]
    if(argc>4 && std::string(argv[1])=="--desktop") {
        int scale=std::atoi(argv[2]),who=argc>5?std::atoi(argv[5]):0,step=argc>6?std::atoi(argv[6]):1;
        float stay=argc>7?float(std::atof(argv[7])):1.5f;
        if(scale<10 || scale>300 || scale%10 || step<1 || who<0 || who>=breedCount) return 2;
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
            // A strip with a few icons stands in for the taskbar.
            frame.box(0,edge,w,h-edge,{.93f,.95f,.98f});
            for(int k=0;k<9;k++) frame.box(w/2+int((k*40-176)*zoom),edge+int(12*zoom),int(24*zoom),int(24*zoom),
                                           Vec{.35f+.06f*k,.70f-.04f*k,.86f-.05f*k});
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
    // A visit to the taskbar in one picture, 60 fps:
    // --visit <scale> <bg> <view> [cat] [step] [right] [stay seconds]
    if(argc>4 && std::string(argv[1])=="--visit") {
        int scale=std::atoi(argv[2]),bg=std::atoi(argv[3]),who=argc>5?std::atoi(argv[5]):0;
        int step=argc>6?std::atoi(argv[6]):1;
        float angle=float(std::atof(argv[4]))*pi/180,stay=argc>8?float(std::atof(argv[8])):1;
        if(scale<10 || scale>300 || scale%10 || bg<0 || bg>2 || step<1 || !std::isfinite(angle) ||
           who<0 || who>=breedCount) return 2;
        constexpr int aa=2;
        Frame frame(scale*4*aa,scale*34/10*aa);
        Stage stage;
        Surface skin;
        Workbench desk;
        desk.setLive(true);
        desk.seatNow(who);
        desk.taskbar(Visit::usual,argc>7 && std::atoi(argv[7]));
        for(int i=0;i<30;i++) desk.advance(1./60);
        desk.beckon({});
        for(int i=0,rest=0,rim=0;rest<30 && i<3600;i++) {
            auto scene=desk.advance(1./60);
            if(desk.atRim() && ++rim==int(stay*60)) desk.retreat();
            if(rim && !desk.away()) ++rest;
            if(i%step) continue;
            auto view=Stage::camera(angle,scene);
            auto shadows=stage.compose(view,scene,skin);
            frame.background(bg);
            frame.draw(stage.batch,skin,view,0,scale*4*aa,scene.pose,shadows,0,scene.cat);
            if(!frame.write(aa)) return 1;
        }
        return 0;
    }
    bool home=argc>1 && std::string(argv[1])=="--return";
    bool gestures=argc>1 && std::string(argv[1])=="--gestures";
    bool extended=argc>1 && std::string(argv[1])=="--extended";
    bool observe=argc>1 && std::string(argv[1])=="--autonomy";
    // One autonomous sequence or gesture response on an idle desk, with its real
    // entry and exit: --play <scale> <bg> <view> <behavior> [skip seconds]
    // and --respond <scale> <bg> <view> <gesture> <rim> <side>. 60 fps.
    bool play=argc>5 && std::string(argv[1])=="--play";
    bool respond=argc>7 && std::string(argv[1])=="--respond";
    if(play || respond) {
        int scale=std::atoi(argv[2]),bg=std::atoi(argv[3]),id=std::atoi(argv[5]);
        float angle=float(std::atof(argv[4]))*pi/180;
        if(scale<10 || scale>300 || scale%10 || bg<0 || bg>2 || !std::isfinite(angle)) return 2;
        constexpr int aa=2;
        Frame frame(scale*4*aa,scale*34/10*aa);
        Stage stage;
        Surface skin;
        Workbench cat;
        cat.setLive(true);
        cat.configure({play});
        bool rim=respond && std::atoi(argv[6]);
        if(rim) cat.beckon({});
        int lead=rim?384:play && argc>6?std::atoi(argv[6])*60:60;
        for(int i=0;i<lead && !(play && i==lead-1);i++) cat.advance(1./60);
        if(play && !cat.rehearse(paw::Behavior(id))) return 2;
        if(respond && !cat.gesture({paw::Gesture(id),{std::atoi(argv[7])?.6:-.6,-.25}})) return 2;
        bool started=false;
        auto previous=paw::Behavior::None;
        for(int i=0,rest=0;i<60*60 && rest<45;i++) {
            auto scene=cat.advance(1./60);
            bool active=play?cat.behavior()!=paw::Behavior::None:cat.reacting()!=paw::Gesture::None;
            started|=active;
            if(started && !active) ++rest;
            if(play && previous!=cat.behavior())
                std::fprintf(stderr,"%d,%d\n",i,int(cat.behavior()));
            previous=cat.behavior();
            auto view=Stage::camera(angle,scene);
            auto shadows=stage.compose(view,scene,skin);
            frame.background(bg);
            frame.draw(stage.batch,skin,view,0,scale*4*aa,scene.pose,shadows);
            if(!frame.write(aa)) return 1;
        }
        return 0;
    }
    if(home || gestures || extended || observe || (argc>1 && std::string(argv[1])=="--bench")) {
        int scale=argc>2?std::atoi(argv[2]):100;
        int bg=argc>3?std::atoi(argv[3]):0;
        float angle=(argc>4?float(std::atof(argv[4])):0)*pi/180;
        if(scale<10 || scale>300 || scale%10 || bg<0 || bg>2 || !std::isfinite(angle)) return 2;
        constexpr int aa=2;
        Frame frame(scale*4*aa,scale*34/10*aa);
        Stage stage;
        Surface skin;
        paw::Performance<Workbench> reel;
        // Start the return study at the ledge. Use only desktop inputs and
        // the normal simulation clock, including the first key after sitting.
        if(home) {
            reel.cat.beckon({0,0});
            for(int i=0;i<6*reel.fps;i++) reel.cat.advance(1./reel.fps);
        }
        // An uninterrupted 30-minute session without any scripted cues.
        // Advance at 60 Hz, export every other sample at 30 fps.
        int first=0,last=1800;
        if(observe) {
            if(argc>5) first=std::atoi(argv[5]);
            if(argc>6) last=std::atoi(argv[6]);
            if(first<0 || first>=last || last>1800) return 2;
            // As on the desktop, nobody pretends to type.
            reel.cat.show(Demo::Rest);
            reel.cat.configure({});
        }
        auto previous=paw::Behavior::None;
        int frames=observe?last*reel.fps:extended?15*reel.fps:home?9*reel.fps:gestures?19*reel.fps:reel.frames;
        for(int i=0;i<frames;i++) {
            if(extended && i%120==30) {
                int id=int(paw::Gesture::Wave)+i/120;
                if(id<int(paw::Gesture::Count))
                    reel.cat.gesture({paw::Gesture(id),{i/120%2?-.6:.6,-.25}});
            }
            if(home && i==reel.fps) reel.cat.retreat();
            if(gestures) {
                using paw::Gesture;
                if(i==60) reel.cat.gesture({Gesture::Beckon,{.3,-.7}});
                if(i>=420 && i<510 && i%4==0)
                    reel.cat.gesture({Gesture::Track,{1.6*paw::ramp(i,420,510)-.8,-.4}});
                if(i==510) reel.cat.gesture({Gesture::Five,{.65,0}});
                if(i==615) reel.cat.gesture({Gesture::Pet,{0,-.7}});
                if(i==690) reel.cat.gesture({Gesture::Push});
            }
            auto scene=home || gestures || extended || observe?reel.cat.advance(1./reel.fps):reel.next();
            if(observe) {
                auto action=reel.cat.behavior();
                if(i>=first*reel.fps && previous!=action) {
                    std::fprintf(stderr,"%d,%d\n",i,int(action));
                }
                previous=action;
                if(i<first*reel.fps || i%2) continue;
            }
            auto view=Stage::camera(angle,scene);
            auto shadows=stage.compose(view,scene,skin);
            frame.background(bg);
            int dx=int(std::round(reel.window.x*scale*aa/100));
            int dy=int(std::round(reel.window.y*scale*aa/100));
            frame.draw(stage.batch,skin,view,dx,scale*4*aa,scene.pose,shadows,dy);
            if(!frame.write(aa)) return 1;
        }
        return 0;
    }
    if(argc==2 && std::string(argv[1])=="--bench-scales") {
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
                row.draw(stage.batch,surface,view,x*aa,width*aa,scene.pose,shadows);
                x+=width+20;
            }
            if(!row.write(aa)) return 1;
        }
        return 0;
    }
    Mesh mesh=Sculpt{}.build();
    if(argc==2 && std::string(argv[1])=="--scales"){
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
    if(argc>1 && std::string(argv[1])=="--cats") {
        constexpr int aa=2;
        int width=argc>2?std::atoi(argv[2]):300,only=argc>3?std::atoi(argv[3]):-1;
        if(width<100 || width>800 || width%20 || only>=breedCount) return 2;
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
    // One cat with its pupils from a slit to wide open.
    if(argc>1 && std::string(argv[1])=="--pupils") {
        constexpr int aa=2,columns=5;
        int width=argc>2?std::atoi(argv[2]):400,cat=argc>3?std::atoi(argv[3]):0;
        if(width<100 || width>800 || width%20 || cat<0 || cat>=breedCount) return 2;
        std::printf("P6\n%d %d\n255\n",width*columns,width*34/40);
        Frame row(width*columns*aa,width*34/40*aa);
        row.background(0);
        for(int i=0;i<columns;i++) {
            Posture pose;
            pose.pupil=i*.25f;
            row.render(mesh,View(0),i*width*aa,width*aa,pose,cat);
        }
        return row.write(aa)?0:1;
    }
    bool interrupts=argc>1 && std::string(argv[1])=="--interrupts";
    bool actions=interrupts || (argc>1 && std::string(argv[1])=="--actions");
    Animator animator;
    // Prime the trailing joints so the exported loop also crosses its seam
    // with the previous cycle's velocity. The desktop keeps running normally.
    if(actions && !interrupts) for(int i=0;i<720;i++) animator.advance(1./60);
    bool reel=actions || (argc>1 && std::string(argv[1])=="--reel");
    int scale=argc>2?std::atoi(argv[2]):100;
    int bg=argc>3?std::atoi(argv[3]):0;
    if(scale<10||scale>300||scale%10||bg<0||bg>2) return 2;
    int w=scale*4,h=scale*34/10,aa=reel?2:4;
    Frame frame(w*aa,h*aa);
    if(!reel) std::printf("P6\n%d %d\n255\n",w,h);
    for(int i=0;i<(actions?720:reel?480:1);i++){
        float angle=reel?i*2*pi/480:(argc>1?float(std::atof(argv[1])):0)*pi/180;
        if(actions) angle=(argc>4?float(std::atof(argv[4])):60.f)*pi/180;
        if(!std::isfinite(angle)) return 2;
        frame.background(bg);
        if(interrupts) {
            // Request a rise mid-descent, replace two pending poses, then
            // ask to sit during a stride. Keep frame numbers zero-based.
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
        auto pose=actions?animator.advance(1./60):Posture{};
        if(interrupts) {
            const char* names[]={"sit","lie","crawl","stand"};
            const char* phases[]={"hold","transition","stride","brake"};
            std::fprintf(stderr,"%d,%s,%s,%s\n",i,names[int(animator.target())],
                         names[int(animator.playing())],phases[int(animator.currentSegment())]);
        }
        frame.render(mesh,View(angle),0,w*aa,pose);
        if(!frame.write(aa)) return 1;
    }
    return 0;
}
