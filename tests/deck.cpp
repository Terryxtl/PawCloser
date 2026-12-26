#include "npr/stage.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace paw;
using namespace paw::npr;
static int breed=0,tick=0;
static void check(bool ok,const char* why,double a=0,double b=0) {
    if(ok) return;
    std::fprintf(stderr,"cat %d tick %d: %s (%.4f, %.4f)\n",breed,tick,why,a,b);
    std::exit(1);
}
static float distance(Vec a,Vec b) {return std::sqrt(dot(a-b,a-b));}
static Music song(double seconds,double bpm) {
    double beat=seconds*bpm/60;
    Music m;
    m.playing=true;m.confidence=.9f;m.period=60/bpm;m.phase=beat-std::floor(beat);
    m.level=.7f+.3f*float(std::sin(beat*.21));
    m.bass=.5f+.5f*float(std::sin(beat*.13));m.treble=1-m.bass;m.mid=.5f;
    return m;
}
// Seen from the front, how far the elbow stands out to the side of its arm.
static float bow(const LegIK& arm) {
    const Vec line=arm.wrist-arm.root,elbow=arm.bend-arm.root;
    return std::abs(elbow.y*line.x-elbow.x*line.y)/std::sqrt(line.x*line.x+line.y*line.y);
}
static bool swapped(const Scene& s) {return s.deck.swap==1;}
// Every contact is exact, every stroke lands on a beat, and whatever the paw
// holds moves with it.
static void contacts(const Mesh& mesh,int who,double bpm) {
    breed=who;
    Workbench desk;
    desk.seatNow(who);
    desk.setLive(true);
    desk.setMusic(true);
    Surface skin;
    Skeleton rig;
    Scene last=desk.advance(0);
    int seen[2][5]{};
    double worst=0;
    float widest=0;
    int strikes=0;
    for(tick=1;tick<=240*40;tick++) {
        double now=tick/240.;
        // The analyser reports at the frame rate, a little late and noisy.
        if(tick%4==0) {
            auto m=song(now-.02,bpm);
            m.phase+=.02/m.period+.01*std::sin(tick*.7);
            desk.hear(m);
        }
        auto s=desk.advance(1./240);
        for(int i=0;i<2;i++) {
            auto& h=desk.player().paw(i);
            LegIK leg(s.pose,i),before(last.pose,i);
            // A windup may brush the highest fold. Contacts below are exact.
            check(distance(leg.sole+Vec{0,12,0},s.pose.paw[i])<1,"IK limit",i,int(h.act));
            check(leg.sole.y>=-.001f,"floor");
            check(distance(leg.sole,before.sole)<7,"paw jump",distance(leg.sole,before.sole),int(h.act));
            // Controls move with the clock before this tick, the paw with the one after.
            double t=h.t-1./240;
            if(h.act==DeckPlayer::Act::None || t<1e-6 || h.t>h.hold) continue;
            seen[i][int(h.act)]=1;
            widest=std::max(widest,bow(leg));
            auto o=desk.player().touch(i);
            if(h.act==DeckPlayer::Act::Pad) {
                Vec pad=Console::pad(h.pad);
                check(std::abs(leg.sole.x-pad.x)<.01f && std::abs(leg.sole.z-pad.z)<.01f,"missed pad",leg.sole.x,pad.x);
                check(std::abs(leg.sole.y-(pad.y-o.drop))<.01f,"pad height",leg.sole.y,pad.y-o.drop);
                if(t<1.01/240) {
                    double beat=now*bpm/60;
                    worst=std::max(worst,std::abs(std::remainder(beat,1.))*60/bpm);
                    ++strikes;
                }
                continue;
            }
            check(std::abs(leg.sole.y-Console::height)<.01f,"held height",leg.sole.y,t-h.hold);
            if(t<1.5/240) continue;
            if(h.act==DeckPlayer::Act::Scratch) {
                // Carry last frame's contact point round with the record.
                Vec c=Console::platter(i);
                Vec moved=c+turn(before.sole-c,s.deck.platter[i]-last.deck.platter[i]);
                check(distance(moved,leg.sole)<.02f,"slipping on the record",distance(moved,leg.sole));
            } else if(h.act==DeckPlayer::Act::Slide) {
                check(std::abs(leg.sole.x-Console::slider(s.deck.slider).x)<.01f,"left the slider",leg.sole.x);
            } else {
                float grip=std::atan2(leg.frame.z.x,leg.frame.z.z)-std::atan2(before.frame.z.x,before.frame.z.z);
                check(std::abs(grip-(s.deck.dial-last.deck.dial))<.002f,"slipping on the dial",grip,s.deck.dial-last.deck.dial);
            }
        }
        for(int i=2;i<4;i++) check(distance(LegIK(s.pose,i).sole,LegIK(last.pose,i).sole)<.001f,"hind paw moved");
        check(std::abs(s.pose.nod-last.pose.nod)<.05f && std::abs(s.pose.tilt-last.pose.tilt)<.05f,"head jerk");
        last=s;
        if(tick%24) continue;
        deform(mesh,s.pose,skin,rig,breeds[who].shape);
        for(size_t k=0;k<skin.size();k++) {
            Vec q=skin[k].p;
            check(std::isfinite(dot(q,q)),"finite");
            if(swapped(s) && std::abs(q.x)<80 && std::abs(q.z-105)<26)
                check(q.y>=Console::height-2.41f,"through the console",q.y);
        }
    }
    for(int act=1;act<5;act++) check(seen[0][act] || seen[1][act],"never used a control",act);
    std::printf("cat %d %.0f BPM: %d strikes, worst %.1f ms, bow %.1f\n",who,bpm,strikes,worst*1000,widest);
    check(widest<24,"the arms bow outwards",widest);
    check(strikes>10 && worst<.030,"off the beat",strikes,worst*1000);
}
static void modes() {
    // Same song, same show, at any refresh rate.
    Scene reference;
    for(int hz:{30,60,120,240}) {
        Workbench desk;
        desk.setLive(true);
        desk.setMusic(true);
        Scene s;
        for(int i=0;i<20*hz;i++) {
            if((i*30)%hz==0) desk.hear(song(double(i)/hz,120));
            s=desk.advance(1./hz);
        }
        if(hz==30) reference=s;
        else for(int i=0;i<2;i++)
            check(distance(s.pose.paw[i],reference.pose.paw[i])<.01f &&
                  std::abs(s.deck.platter[i]-reference.deck.platter[i])<.01f,"rate dependent",hz);
    }
    auto run=[](Workbench& desk,double seconds,bool playing) {
        Scene s;
        for(int i=0;i<seconds*60;i++) {if(playing) desk.hear(song(i/60.,120));s=desk.advance(1./60);}
        return s;
    };
    // Glances and shifts of weight come and go, so wait for a quiet moment.
    auto rests=[](Workbench& desk) {
        for(int i=0;i<600;i++) {
            check(!desk.performing(),"performing in silence");
            desk.advance(1./60);
            if(desk.calm()) return true;
        }
        return false;
    };
    // A key already in flight lands before the keyboard goes away.
    Workbench desk;
    desk.setLive(true);
    run(desk,1,false);
    desk.tap();desk.advance(.05);
    desk.setMusic(true);
    check(!desk.listening() && desk.takeSound()==DeskSound::Silent,"still listening");
    desk.tap();
    auto s=run(desk,2,false);
    check(s.deck.swap==1,"never swapped");
    // Silence. The record rests and the cat goes back to idling.
    check(!desk.performing() && s.deck.platter[0]==0 && rests(desk),"idle desk");
    s=run(desk,6,true);
    check(desk.performing() && !desk.calm(),"not performing");
    s=run(desk,3,false);
    float angle=s.deck.platter[0];
    s=run(desk,1,false);
    check(s.deck.platter[0]==angle && rests(desk),"the record never stopped");
    // Weak pulse. Nod along but leave the controls alone.
    for(int i=0;i<600;i++) {
        auto m=song(i/60.,120);m.confidence=.1f;
        desk.hear(m);desk.advance(1./60);
        check(!desk.player().busy(),"played without a pulse");
    }
    // Back to the keyboard in the middle of a scratch.
    for(int i=0;i<3000 && !(desk.player().paw(0).act==DeckPlayer::Act::Scratch && desk.player().paw(0).contact());i++) {
        desk.hear(song(i/60.,120));desk.advance(1./60);
    }
    check(desk.player().paw(0).contact(),"no scratch");
    desk.setMusic(false);
    s=desk.advance(1./60);
    check(s.deck.swap==1 && desk.player().busy(),"scratch cut short");
    s=run(desk,3,false);
    check(s.deck.swap==0 && desk.listening(),"keyboard did not return");
    desk.setMusic(true);desk.advance(.1);desk.setMusic(false);
    s=run(desk,2,false);
    check(s.deck.swap==0,"quick toggle");
    // Switch during a shift change, and change shifts during a song.
    desk.relieve(4);
    run(desk,2,false);
    check(desk.changing(),"shift");
    desk.setMusic(true);
    s=run(desk,16,true);
    check(desk.resident()==4 && s.deck.swap==1 && desk.performing(),"mode change lost in a shift");
    desk.relieve(6);
    bool struck=false;
    for(int i=0;i<16*60;i++) {
        desk.hear(song(i/60.,120));
        s=desk.advance(1./60);
        if(s.guest.cat>=0) struck|=desk.player().busy();
    }
    check(!struck && desk.resident()==6 && desk.player().playing(),"played while changing");
    // A call from the console walks to the rim and comes back to it.
    desk.beckon({});
    bool arrived=false;
    for(int i=0;i<40*60;i++) {
        desk.hear(song(i/60.,120));
        s=desk.advance(1./60);
        arrived|=s.close==1;
        check(s.depart==0 || !desk.player().busy(),"played from the floor");
    }
    check(arrived && s.depart==0 && s.deck.swap==1,"call from console");
    desk.recover();
    s=desk.advance(0);
    check(!desk.musical() && s.deck.swap==0,"recover");
    // Autonomy keeps away from a keyboard that is not there.
    for(unsigned seed=1;seed<9;seed++) {
        Workbench idle(seed);
        idle.configure({true,true,false,2});
        idle.setLive(true);
        idle.setMusic(true);
        std::vector<int> count(size_t(Behavior::Count),0);
        for(int i=0;i<240*60;i++) {
            // One minute of silence, then one of music.
            if(i>120*60) idle.hear(song(i/60.,110));
            idle.advance(1./60);
            auto b=idle.behavior();
            ++count[int(b)];
            check(b!=Behavior::Type && b!=Behavior::KeyPlay && b!=Behavior::MousePlay,"reached for the keyboard");
            if(i>150*60) check(b==Behavior::None && !(i>151*60 && !idle.performing()),"idle routine during a song",int(b));
        }
        check(count[0]<240*60,"never idled");
    }
}
int main(int argc,char** argv) {
    if(argc>1 && !std::strcmp(argv[1],"modes")) {modes();return 0;}
    if(argc>3 && !std::strcmp(argv[1],"contacts")) {
        const Mesh mesh=Sculpt{}.build();
        constexpr double tempo[]={72,96,120,128,140,174};
        for(int i=std::atoi(argv[2]);i<std::atoi(argv[3]);i++) contacts(mesh,i,tempo[i%6]);
        return 0;
    }
    return 2;
}
