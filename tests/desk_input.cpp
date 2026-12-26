#include "../src/npr/workbench.hpp"
#include <cwchar>
#include <cstdio>
#include <stdexcept>

using namespace paw;
using namespace paw::npr;
static void check(bool ok,const char* why) {
    if(!ok) throw std::runtime_error(why);
}
constexpr double dt=1./240;
static KeyCue compactKey(unsigned scan,bool extended) {return Board::compact().find(scan,extended);}
static Workbench idleDesk() {
    Workbench cat;
    cat.setLive(true);
    for(int i=0;i<100;i++) cat.advance(dt);
    return cat;
}
static void contacts(const Scene& s,bool generic=true) {
    for(int i=0;i<2;i++) {
        LegIK leg(s.pose,i);
        check(!leg.limited,"unreachable paw");
        auto press=s.bench.press[i];
        if(press.drop>0 && generic) {
            auto landing=DeskInput::pads[i];
            check(press.key.row==landing.row && press.key.col==landing.col,"non-generic key");
            Vec d=leg.sole-(Bench::key(landing)-Vec{0,press.drop,0});
            check(dot(d,d)<1e-6f,"missed cap");
        }
        if(i==Bench::mouseHand && s.grip==1) {
            Vec d=leg.sole-MouseShape::contact(s.bench);
            check(dot(d,d)<1e-6f,"mouse slipped");
        }
    }
}
static void typing(int hz) {
    auto cat=idleDesk();
    int hits=0,sounds=0;
    bool down[2]{};
    for(int f=0;f<3*hz;f++) {
        if(f<2*hz) {
            for(int j=0;j<100;j++) cat.tap();
            cat.mouse({1,0});
        }
        auto s=cat.advance(1./hz);
        contacts(s);
        if(f==0) check(s.pose.ears[0]>.005f,"late acknowledgement");
        if(cat.takeSound()==DeskSound::Tap) ++sounds;
        for(int i=0;i<2;i++) {
            bool pressed=s.bench.press[i].drop>0;
            if(pressed && !down[i]) {
                check(i==hits%2,"nonalternating strike");
                ++hits;
            }
            down[i]=pressed;
        }
        if(f*2>5*hz) check(!down[0] && !down[1] && s.grip==0,"stale queue");
    }
    check(hits==16 && sounds==hits,"burst cadence or sound");
    auto idle=cat.advance(0);
    for(int i=0;i<2;i++) check(LegIK(idle.pose,i).sole.y==0,"hovering after burst");
}
static void namedKeys() {
    bool covered[5][14]{};
    for(unsigned scan=0;scan<256;scan++) for(bool extended:{false,true}) {
        auto cue=compactKey(scan,extended);
        if(!cue.legend) continue;
        Key key=cue.key;
        check(key.row>=0 && key.row<5 && key.col>=0 && Board::compact().has(key),"bad deck mapping");
        covered[key.row][key.col]=true;
        auto cat=idleDesk();
        cat.tap(cue);
        int taps=0;
        bool pressed=false;
        for(int i=0;i<=DeskInput::length;i++) {
            auto s=cat.advance(dt);
            int hand=Bench::key(key).x>0;
            auto press=s.bench.press[hand];
            check(!s.bench.press[1-hand].legend,"wrong paw");
            check(press.legend==(i<DeskInput::length?cue.legend:nullptr),"stale or missing legend");
            LegIK leg(s.pose,hand);
            check(!leg.limited,"unreachable named key");
            if(press.drop>0) {
                Vec d=leg.sole-(Bench::key(key)-Vec{0,press.drop,0});
                check(dot(d,d)<1e-6f,"wrong named landing");
                pressed|=press.drop>2.39f;
            }
            taps+=cat.takeSound()==DeskSound::Tap;
        }
        check(pressed && taps==1,"missing named contact");
    }
    for(int r=0;r<5;r++) for(int c=0;c<int(Board::compact().row(r).size());c++)
        check(covered[r][c],"unmapped cap");
    for(int i=0;i<12;i++) {
        auto cue=compactKey(i<10?59+i:87+i-10,false);
        check(cue.key.row==0 && cue.key.col==i+1 && cue.legend[0]==L'F',"function key");
    }
    check(!compactKey(0xffff,false).legend && !compactKey(72,true).legend,"unknown key");
    check(!std::wcscmp(compactKey(72,false).legend,L"Num 8"),"number pad");
    auto cat=idleDesk();
    for(int i=0;i<600;i++) {
        if(i%8==0) cat.tap(compactKey((i/8)%2?7:8,false));
        auto s=cat.advance(dt);
        check(s.pose.paw[1].x-s.pose.paw[0].x>=33,"central paw collision");
    }
    cat.suppressTyping();
    for(int i=0;i<100;i++) {
        auto s=cat.advance(dt);
        for(auto press:s.bench.press) check(!press.legend && press.key.row<0,"named stroke survived denial");
        check(cat.takeSound()==DeskSound::Silent,"denied sound");
    }
}
static void pointer() {
    for(unsigned button:{1u,2u,4u,8u,16u}) {
        auto cat=idleDesk();
        cat.mouse({0,0,button});
        cat.mouse({0,0,0,button});
        int clicks=0,wheels=0;
        bool moved=false;
        for(int i=0;i<600;i++) {
            if(i==110) for(int j=0;j<8000;j++) cat.mouse({100000,100000});
            if(i==160) cat.mouse({0,0,0,0,-120});
            auto s=cat.advance(dt);
            contacts(s);
            auto d=s.bench.mouse-Bench::mouseRest;
            check(d.x>=-DeskInput::slideOut-.01 && d.x<=DeskInput::slideIn+.01 && std::abs(d.z)<=9.01,"mouse escaped");
            check(s.bench.mouseYaw*d.x>=0 && std::abs(s.bench.mouseYaw)<.3f,"mouse turned away from its slide");
            if(i>110 && i<160 && d.z>5 && d.x>4) moved=true;
            auto sound=cat.takeSound();
            if(sound!=DeskSound::Silent) check(s.grip==1,"sound before contact");
            if(sound==DeskSound::Click) ++clicks;
            if(sound==DeskSound::Wheel) ++wheels;
            if(i>570) check(s.grip==0,"mouse never released");
        }
        check(clicks==1 && wheels==1 && moved,"lost pointer feedback");
    }
}
static void edges() {
    auto cat=idleDesk();
    for(int i=0;i<2;i++) {
        cat.mouse({0,0,1});
        cat.mouse({0,0,0,1});
    }
    cat.mouse({0,0,0,0,120});
    int clicks=0,wheels=0;
    for(int i=0;i<240;i++) {
        cat.advance(dt);
        auto sound=cat.takeSound();
        clicks+=sound==DeskSound::Click;
        wheels+=sound==DeskSound::Wheel;
    }
    check(clicks==2 && wheels==1,"merged click or wheel edges");
    cat.mouse({0,0,1});
    for(int i=0;i<410;i++) cat.advance(dt);
    check(cat.advance(0).grip==1,"hold expired");
    cat.clearIntent();
    for(int i=0;i<150;i++) cat.advance(dt);
    check(cat.advance(0).grip==0,"held after device removal");
    cat.mouse({0,0,2});
    cat.clearIntent();
    for(int i=0;i<150;i++) {
        check(cat.advance(dt).grip==0,"stale click after pause");
        check(cat.takeSound()==DeskSound::Silent,"stale audio after pause");
    }
}
static void interruptions() {
    for(int at:{1,31,63}) {
        auto cat=idleDesk();
        cat.tap();
        int hits=0;
        bool pressed=false,rising=false;
        for(int i=0;i<240;i++) {
            if(i==at) {cat.tap();cat.beckon({0,0});}
            if(i>=at) cat.tap();
            auto s=cat.advance(dt);
            if(cat.takeSound()==DeskSound::Tap) ++hits;
            pressed|=s.bench.press[0].drop>2;
            if(s.depart>0) {
                check(i>=64 && pressed,"stroke interrupted");
                rising=true;
            }
        }
        check(hits==1 && rising,"pending tap survived call");
    }
    for(int at:{1,31,63}) {
        auto cat=idleDesk();
        cat.tap(compactKey(30,false));
        int hits=0;
        for(int i=0;i<100;i++) {
            if(i==at) {
                cat.tap(compactKey(48,false));
                cat.cancelPending();
                cat.beckon({0,0});
            }
            auto s=cat.advance(dt);
            check(!s.bench.press[0].legend,"stale named request");
            check(bool(s.bench.press[1].legend)==(i<64),"ordinary interruption cut a named stroke");
            hits+=cat.takeSound()==DeskSound::Tap;
        }
        check(hits==1,"named contact interrupted");
    }
    for(int at:{1,50,100}) {
        auto cat=idleDesk();
        cat.mouse({40,20});
        bool gripped=false,struck=false,released=false;
        for(int i=0;i<600;i++) {
            if(i==at) cat.tap();
            auto s=cat.advance(dt);
            contacts(s);
            gripped|=s.grip==1;
            struck|=s.bench.press[1].drop>0;
            check(s.bench.press[0].drop==0,"the paw of the mouse struck a key");
            if(gripped && !released) released=s.grip<1;
            if(released) check(i>300,"a key took the paw off the mouse");
        }
        check(gripped && struck && released,"interrupted mouse reach");
    }
    auto cat=idleDesk();
    cat.tap();
    cat.setLive(false);
    cat.mouse({1,1,1});
    for(int i=0;i<480;i++) {
        check(cat.advance(dt).grip==0,"disabled input");
        check(cat.takeSound()==DeskSound::Silent,"sound after disable");
    }
}
// Both hands of the user are at work, so both paws are.
static void together() {
    // A button held down and the mouse moved while keys come in.
    for(bool named:{false,true}) {
        auto cat=idleDesk();
        cat.mouse({0,0,1});
        for(int i=0;i<140;i++) cat.advance(dt);
        cat.takeSound();
        int taps=0,clicks=0,landings=0;
        bool down=false;
        float low=0,high=0;
        for(int i=0;i<960;i++) {
            if(i%80==0) cat.tap(named?compactKey(17+(i/80)%3,false):KeyCue{});
            if(i%160==40) {cat.mouse({0,0,0,1});cat.mouse({0,0,1});}
            cat.mouse({i%240<120?-20:20,0});
            auto s=cat.advance(dt);
            contacts(s,!named);
            check(s.grip==1,"a key interrupted the mouse");
            check(s.bench.press[0].drop==0,"the paw of the mouse struck a key");
            low=std::min(low,s.bench.mouse.x-Bench::mouseRest.x);
            high=std::max(high,s.bench.mouse.x-Bench::mouseRest.x);
            const bool pressed=s.bench.press[1].drop>0;
            landings+=pressed && !down;
            down=pressed;
            auto sound=cat.takeSound();
            taps+=sound==DeskSound::Tap;
            clicks+=sound==DeskSound::Click;
        }
        check(landings==12 && taps==12 && clicks==6,"lost a key or a click");
        check(low<-8 && high>4,"the mouse stood still during typing");
    }
    // A hand on the mouse is noticed in the middle of typing, a shaken desk is not.
    for(int step:{0,10}) {
        auto cat=idleDesk();
        int grips=0;
        for(int i=0;i<720;i++) {
            if(i%8==0) cat.tap();
            cat.mouse({step?step:i%16==0,0});
            grips+=cat.advance(dt).grip==1;
        }
        check(step?grips>400:!grips,"movement during typing");
    }
    // A key next to the mouse takes the paw off it, which then goes back to a
    // held button. A click in hand comes first.
    auto cat=idleDesk();
    cat.mouse({0,0,1});
    for(int i=0;i<140;i++) cat.advance(dt);
    cat.takeSound();
    cat.mouse({0,0,2});
    cat.tap(compactKey(25,false));
    int clicks=0,taps=0;
    bool pressed=false,back=false;
    for(int i=0;i<600;i++) {
        auto s=cat.advance(dt);
        contacts(s,false);
        auto sound=cat.takeSound();
        if(sound==DeskSound::Click) {check(!taps,"click after the key");++clicks;}
        taps+=sound==DeskSound::Tap;
        if(s.bench.press[0].drop>0) {check(s.grip==0,"struck with the mouse in hand");pressed=true;}
        back=pressed && s.grip==1;
    }
    check(clicks==1 && taps==1 && back,"a far key lost the mouse");
}
int main() {
    for(int hz:{30,60,120,144,165,240}) typing(hz);
    namedKeys();
    pointer();
    edges();
    interruptions();
    together();
    std::puts("6 rates, 5 buttons, wheel, saturation, contacts and interruption checks passed");
}
