#include "../src/npr/stage.hpp"
#include "../src/desk_audio.hpp"
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>

using namespace paw;
using namespace paw::npr;
// Height of a paw that holds the taskbar, seen from the body behind it.
constexpr float held=Bench::rim.y-Visit::stand.y+12;
static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}

enum Shape { Pointing, Curling, Open, Down };
static HandFrame hand(uint64_t ms,Shape shape,int side=1,float x=.4f,float w=.15f) {
    HandFrame f;
    f.ms=ms;f.confidence=.95f*side;f.aspect=1;
    auto place=[&](float a,float b,float z) {
        if(shape==Down) return Vec{x+a*w*side,.32f-z*w,b*w};
        return Vec{x+a*w*side,.50f+b*w,z*w};
    };
    f.joint[0]=place(0,.5f,0);
    for(int i=0;i<4;i++) {
        float lane=.5f-i/3.f;
        bool bent=shape==Curling || (shape==Pointing && i);
        int j=5+4*i;
        f.joint[j]=place(lane,-.5f,0);
        f.joint[j+1]=place(lane,-.92f,0);
        f.joint[j+2]=place(lane,bent?-.86f:-1.18f,bent?-.21f:0);
        f.joint[j+3]=place(lane,bent?-.51f:-1.45f,bent?-.28f:0);
    }
    return f;
}

static Cue call(int side,const VisionOptions& options) {
    Gestures g;
    Cue cue;
    for(int i=0;i<=8;i++) {
        cue=g.sample(hand(10000+75*i,(i/2)%2?Curling:Pointing,side),options,false);
        if(i<8) check(cue.action!=Gesture::Beckon,"early call");
    }
    return cue;
}
// Vary palm scale, cadence and camera position; keep a single recognizer
// alive across trials so latches and cooldowns also have to recover.
static void trials() {
    for(int side:{-1,1}) {
        Gestures g;
        int recalls=0;
        uint64_t t=5000;
        for(int trial=0;trial<20;trial++) {
            for(int i=0;i<=8;i++) {
                t+=55+(trial*7)%54;
                auto f=hand(t,(i/2)%2?Curling:Pointing,side,.25f+.025f*trial,.08f+.007f*trial);
                auto cue=g.sample(f,{},false);
                if(cue.action==Gesture::Beckon) {check(i==8,"premature call");++recalls;}
            }
            t+=1000;
        }
        check(recalls==20,"missed synthetic curl");
    }
    Gestures idle;
    for(int i=0;i<27000;i++) {
        // 30 simulated minutes: absent, all fingers flexing from behind and isolated curls.
        int phase=i%18;
        auto f=hand(1000+i*1000/15,phase%4>=2?Curling:phase<9?Open:Pointing);
        if(phase<9) f.confidence*=-1;
        if(phase==9 || phase>=16) f.confidence=0;
        check(idle.sample(f,{},false).action!=Gesture::Beckon,"false call");
    }
}
static void detect() {
    VisionOptions opt;
    for(int side:{1,-1}) {
        auto cue=call(side,opt);
        check(cue.action==Gesture::Beckon && cue.target.x>0,"two curls");
        auto off=opt;off.enabled[int(Gesture::Beckon)]=false;
        check(call(side,off).action==Gesture::None,"disabled");
        Gestures g;
        for(int t:{100,200,300}) check(g.sample(hand(t,Pointing,side),opt,false).action==Gesture::None,"point too soon");
        auto first=g.sample(hand(400,Pointing,side),opt,false);
        check(first.action==Gesture::Track,"point");
        auto flip=opt;flip.mirror=false;
        check(g.sample(hand(500,Pointing,side),flip,false).target.x==-first.target.x,"mirror");
        check(g.sample(hand(500,Open),opt,false).action==Gesture::None,"duplicate stamp");
        GestureTrace trace;
        for(int i=0;i<30;i++) {
            auto a=g.sample(hand(1000+100*i,Open,side),opt,false,&trace);
            check(a.action==(i==6?Gesture::Five:Gesture::None),"five hold/rearm");
            check(trace.facing && trace.index && trace.others==3 && trace.held==100u*i,"preview hold");
        }
        g.sample(HandFrame{4100},opt,false,&trace);
        check(!trace.width && !trace.held && !trace.facing,"stale preview");
        for(int i=0;i<5;i++) {
            auto a=g.sample(hand(5000+70*i,Open,side,.5f,.15f+.015f*i),opt,true);
            check(a.action==(i==3?Gesture::Push:Gesture::None),"push direction");
        }
        for(bool close:{false,true}) {
            Gestures strokes;
            for(int i=0;i<=6;i++) {
                auto a=strokes.sample(hand(7000+90*i,Down,side,.59f-.05f*std::abs(i-3)),opt,close);
                check(a.action==(close && i==5?Gesture::Pet:Gesture::None),"pet zone and reversal");
            }
        }
    }
    for(int fault=0;fault<6;fault++) {
        Gestures g;
        for(int i=0;i<5;i++) {
            auto f=hand(3000+150*i,i%2?Curling:Pointing);
            if(fault==0 && i==2) f.confidence=.4f;
            if(fault==1 && i>=2) f=hand(f.ms,i%2?Curling:Pointing,-1);
            if(fault==2 && i>=2) f.ms+=300;
            if(fault==3 && i==2) f=hand(f.ms,Open); // fingers opened between curls
            if(fault==4 && i==2) f.joint[5].y=NAN;
            if(fault==5 && i>=2) f=hand(f.ms,i%2?Curling:Pointing,1,.8f);
            check(g.sample(f,opt,false).action!=Gesture::Beckon,"joined unrelated curls");
        }
    }
    Gestures wave;
    int waves=0;
    for(int i=0;i<30;i++) {
        auto a=wave.sample(hand(4000+80*i,Open,1,.3f+.07f*std::abs(i%10-5)),opt,false);
        if(a.action==Gesture::Wave) ++waves;
        else check(a.action==Gesture::None,"wave confused with high five");
    }
    check(waves==2,"wave cooldown");
    for(int side:{-1,1}) {
        for(int id=int(Gesture::Wave);id<int(Gesture::Count);++id) {
            auto action=Gesture(id);
            for(bool enabled:{false,true}) {
                Gestures detector;
                VisionOptions options;
                options.enabled[id]=enabled;
                int hits=0;
                for(int i=0;i<25;i++) {
                    auto shape=action==Gesture::Wave?Open:action==Gesture::Pounce?Pointing:Curling;
                    float x=.5f;
                    if(shape!=Curling) x+=.08f*(2-std::abs(i%4-2));
                    auto f=hand(1000+i*70,shape,side,x);
                    auto& a=f.joint;
                    if(action==Gesture::Peace || action==Gesture::Pinch) {
                        auto open=hand(f.ms,Open,side,x);
                        std::copy(open.joint+5,open.joint+13,a+5);
                        a[8].x+=.05f*side;
                        if(action==Gesture::Pinch) {
                            a[2]=a[8]+Vec{0,.12f,0};
                            a[3]=a[8]+Vec{0,.07f,0};
                            a[4]=a[8]+Vec{0,i%2?.05f:.02f,0};
                        }
                    }
                    if(action==Gesture::ThumbsUp) {
                        a[2]={.6f,.51f,0};a[3]={.6f,.42f,0};a[4]={.6f,.34f,0};
                    }
                    if(action==Gesture::Heart) {
                        auto left=hand(f.ms,Open,side,.5f-.15f*side);
                        auto right=hand(f.ms,Open,-side,.5f+.15f*side);
                        f=left;f.secondConfidence=right.confidence;
                        std::copy(right.joint,right.joint+21,f.secondJoint);
                        a[4]=f.secondJoint[4]={.5f,.5f,0};
                        a[8]=f.secondJoint[8]={.5f,.36f,0};
                    }
                    GestureTrace trace;
                    auto result=detector.sample(f,options,false,&trace);
                    if(result.action==action) {
                        check(trace.candidateMs>0,"missing gesture duration");
                        ++hits;
                    } else check(result.action==Gesture::None ||
                                 (shape==Pointing && result.action==Gesture::Track),"gesture collision");
                }
                check(hits==(enabled?(action==Gesture::Wave?2:1):0),"extension count");
            }
        }
    }
}

// Real hands from still photos, held or animated. See the notes in the data file.
struct RealHand {
    std::string label;
    HandFrame frame;
};
static float knuckles(const HandFrame& f) {
    auto d=f.joint[5]-f.joint[17];
    d.y/=f.aspect;
    return std::sqrt(dot(d,d));
}
static std::vector<RealHand> realHands(const char* path) {
    std::ifstream file(path);
    std::vector<RealHand> hands;
    for(std::string line;std::getline(file,line);) {
        if(line.empty() || line[0]=='#') continue;
        std::istringstream in(line);
        RealHand h;
        h.frame.aspect=4.f/3;
        in>>h.label>>h.frame.confidence;
        for(auto& p:h.frame.joint) {
            in>>p.x>>p.y>>p.z;
            p=p*.001f;
        }
        check(bool(in),"bad hand data");
        hands.push_back(h);
    }
    check(hands.size()>400,"missing hand data");
    return hands;
}
static HandFrame at(HandFrame f,uint64_t ms) {f.ms=ms;return f;}
static HandFrame moved(HandFrame f,uint64_t ms,float dx,float scale=1,float turn=0) {
    f.ms=ms;
    const auto o=turn?f.joint[0]:(f.joint[0]+f.joint[9])*.5f;
    const float c=std::cos(turn),s=std::sin(turn);
    for(auto& p:f.joint) {
        float x=p.x-o.x,y=(p.y-o.y)/f.aspect;
        p={o.x+dx+scale*(c*x-s*y),o.y+f.aspect*scale*(s*x+c*y),p.z*scale};
    }
    return f;
}
// Flex the three index joints toward the palm, in radians.
static HandFrame curled(HandFrame f,uint64_t ms,float knuckle,float middle,float tip) {
    f.ms=ms;
    Vec p[21];
    for(int i=0;i<21;i++) p[i]={f.joint[i].x,f.joint[i].y/f.aspect,f.joint[i].z};
    auto axis=unit(p[17]-p[5]);
    auto inward=cross(p[5]-p[0],p[17]-p[0])*(f.confidence>0?1.f:-1.f);
    auto turn=[&](Vec v,float a) {
        return v*std::cos(a)+cross(axis,v)*std::sin(a)+axis*(dot(axis,v)*(1-std::cos(a)));
    };
    if(dot(turn(p[6]-p[5],.2f)-(p[6]-p[5]),inward)<0) axis=axis*-1.f;
    Vec q[]={p[6]-p[5],p[7]-p[6],p[8]-p[7]};
    p[6]=p[5]+turn(q[0],knuckle);
    p[7]=p[6]+turn(q[1],knuckle+middle);
    p[8]=p[7]+turn(q[2],knuckle+middle+tip);
    for(int i=6;i<9;i++) f.joint[i]={p[i].x,p[i].y*f.aspect,p[i].z};
    return f;
}
using Clip=std::vector<HandFrame>;
static bool answers(const Clip& clip,Gesture wanted) {
    HandGestures g;
    int hits=0;
    for(auto& f:clip) hits+=g.sample(f,{},false).action==wanted;
    return hits>0;
}
// Sample period of the clips. Their lengths are counted in periods of 67 ms.
static int sampleMs=67;
static Clip repeat(int count,const std::function<HandFrame(uint64_t,float)>& pose) {
    Clip clip;
    for(int i=0;i*sampleMs<count*67;i++) clip.push_back(pose(1000+sampleMs*i,.001f*sampleMs*i));
    return clip;
}
static void photographs(const char* path) {
    const auto hands=realHands(path);
    std::string failed;
    auto expect=[&](const char* name,float minimum,float maximum,auto&& select,auto&& hit) {
        int n=0,hits=0;
        for(auto& h:hands) if(select(h)) {++n;hits+=hit(h.frame);}
        const float rate=n?float(hits)/n:-1;
        std::printf("%-34s %3d/%d\n",name,hits,n);
        if(!(rate>=minimum && rate<=maximum)) failed+=std::string(failed.empty()?"":", ")+name;
    };
    auto label=[](const char* text) {return [text](const RealHand& h) {return h.label==text;};};
    auto held=[](Gesture g) {
        return [g](const HandFrame& f) {return answers(repeat(16,[&](uint64_t t,float) {return at(f,t);}),g);};
    };
    // Four fingers with the thumb tucked in are still an open palm.
    expect("photo open palm",.85f,1,[](const RealHand& h) {
        return h.label=="palm" || h.label=="stop" || h.label=="four";
    },held(Gesture::Five));
    expect("photo point",.85f,1,label("one"),held(Gesture::Track));
    expect("photo peace",.80f,1,label("peace"),held(Gesture::Peace));
    expect("photo fist",.60f,1,label("fist"),held(Gesture::Fist));
    expect("photo thumbs up",.65f,1,label("like"),held(Gesture::ThumbsUp));
    expect("photo pinch",.70f,1,label("ok"),held(Gesture::Pinch));
    // Poses outside the set. Following a fingertip is harmless.
    auto other=[](const RealHand& h) {
        for(auto s:{"stop_inverted","peace_inverted","call","mute","rock","three","dislike"})
            if(h.label==s) return true;
        return false;
    };
    expect("photo unrelated poses",0,.03f,other,[](const HandFrame& f) {
        HandGestures g;
        bool any=false;
        for(int i=0;i*sampleMs<16*67;i++) {
            auto a=g.sample(at(f,1000+sampleMs*i),{},false).action;
            any|=a!=Gesture::None && a!=Gesture::Track;
        }
        return any;
    });

    auto pointing=[](const RealHand& h) {return h.label=="one" && knuckles(h.frame)>.04f;};
    struct Curl {
        const char* name;
        float knuckle,middle,tip,period;
        int count;
        bool back;
        int fault; // 1 lost, 2 unsure, 3 wrong label
    };
    constexpr float d=pi/180;
    for(auto c:{Curl{"call: full curl",10*d,90*d,50*d,.7f,2,false,0},
                Curl{"call: shallow",15*d,50*d,25*d,.7f,2,false,0},
                Curl{"call: from the knuckle",60*d,30*d,15*d,.7f,2,false,0},
                Curl{"call: slow",10*d,90*d,50*d,1.2f,2,false,0},
                Curl{"call: back of the hand",10*d,90*d,50*d,.7f,2,true,0},
                Curl{"call: two lost samples",10*d,90*d,50*d,.7f,2,false,1},
                Curl{"call: two unsure samples",10*d,90*d,50*d,.7f,2,false,2},
                Curl{"call: two wrong labels",10*d,90*d,50*d,.7f,2,false,3},
                Curl{"no call: one curl",10*d,90*d,50*d,.7f,1,false,0},
                Curl{"no call: long loss",10*d,90*d,50*d,.7f,2,false,4}}) {
        const bool negative=c.count==1 || c.fault==4;
        expect(c.name,negative?0:.80f,negative?.05f:1.f,pointing,[&](const HandFrame& f) {
            int n=0;
            return answers(repeat(int((c.count*c.period+.8f)/.067f),[&](uint64_t ms,float t) {
                float phase=std::clamp((t-.3f)/c.period,0.f,float(c.count));
                float u=.5f-.5f*std::cos(2*pi*phase);
                auto g=curled(f,ms,c.knuckle*u,c.middle*u,c.tip*u);
                if(c.back) g.confidence*=-1;
                const int i=n++*sampleMs/67;
                if(c.fault && i>=13 && i<(c.fault==4?18:15)) {
                    if(c.fault==1 || c.fault==4) return HandFrame{ms};
                    if(c.fault==2) g.confidence*=.6f;
                    if(c.fault==3) g.confidence*=-1;
                }
                return g;
            }),Gesture::Beckon);
        });
    }
    auto open=[](const RealHand& h) {return (h.label=="palm" || h.label=="stop") && knuckles(h.frame)>.04f;};
    struct Swing {const char* name;float travel,turn,period;};
    for(auto s:{Swing{"wave: gentle",.6f,0,1},Swing{"wave: brisk",1,0,.6f},
                Swing{"wave: fast and wide",1.5f,0,.5f},Swing{"wave: wrist only",0,25*d,.6f},
                Swing{"wave: from the elbow",1,15*d,.7f}})
        expect(s.name,.80f,1,open,[&](const HandFrame& f) {
            const float w=knuckles(f);
            return answers(repeat(30,[&](uint64_t ms,float t) {
                float u=std::sin(2*pi*t/s.period);
                return moved(f,ms,s.travel*w*u,1,s.turn*u);
            }),Gesture::Wave);
        });
    for(float gain:{1.3f,1.5f}) {
        auto push=[&](const HandFrame& f) {
            return repeat(16,[&](uint64_t ms,float t) {
                return moved(f,ms,0,1+(gain-1)*std::clamp((t-.2f)/.5f,0.f,1.f));
            });
        };
        expect(gain<1.4f?"push: gentle":"push: firm",.80f,1,open,[&](const HandFrame& f) {return answers(push(f),Gesture::Push);});
        expect("push taken for a high five",0,.05f,open,[&](const HandFrame& f) {return answers(push(f),Gesture::Five);});
    }
    // Nobody holds perfectly still, starts on cue or moves at one speed.
    auto sway=[&](const HandFrame& f,Gesture wanted,float travel=.4f) {
        return answers(repeat(24,[&](uint64_t ms,float t) {
            return moved(f,ms,travel*knuckles(f)*std::sin(2*pi*t/1.5f));
        }),wanted);
    };
    expect("sway: high five",.80f,1,open,[&](const HandFrame& f) {return sway(f,Gesture::Five,.2f);});
    expect("sway: fist",.60f,1,label("fist"),[&](const HandFrame& f) {return sway(f,Gesture::Fist);});
    expect("sway: thumbs up",.80f,1,label("like"),[&](const HandFrame& f) {return sway(f,Gesture::ThumbsUp);});
    expect("fist taken for a thumbs up",0,.05f,label("fist"),held(Gesture::ThumbsUp));
    for(float wait:{0.f,.35f,.6f,.9f}) for(float length:{.25f,.8f,1.2f})
        expect("push: any start and speed",.80f,1,open,[&](const HandFrame& f) {
            return answers(repeat(42,[&](uint64_t ms,float t) {
                return moved(f,ms,0,1+.35f*std::clamp((t-wait)/length,0.f,1.f));
            }),Gesture::Push);
        });
    expect("no push: reaching across",0,.05f,open,[&](const HandFrame& f) {
        return answers(repeat(20,[&](uint64_t ms,float t) {
            const float u=std::clamp((t-.1f)/.6f,0.f,1.f);
            return moved(f,ms,2*knuckles(f)*u,1+.5f*u);
        }),Gesture::Push);
    });
    auto only=[](const Clip& clip,Gesture wanted) {
        HandGestures g;
        bool any=false;
        for(auto& f:clip) {
            const auto a=g.sample(f,{},false).action;
            if(a==wanted) any=true;
            else if(a!=Gesture::None && a!=Gesture::Track) return false;
        }
        return any;
    };
    // Following a fingertip comes last: not on the way to, during or after a call.
    expect("call: finger not followed",0,.05f,pointing,[&](const HandFrame& f) {
        HandGestures g;
        bool followed=false;
        for(auto& s:repeat(24,[&](uint64_t ms,float t) {
            const float u=.5f-.5f*std::cos(2*pi*std::clamp((t-.1f)/.5f,0.f,2.f));
            return curled(f,ms,10*d*u,90*d*u,50*d*u);
        })) followed|=g.sample(s,{},false).action==Gesture::Track;
        return followed;
    });
    for(auto s:{"like","ok","fist","peace"})
        expect("pose: finger not followed",0,.05f,label(s),held(Gesture::Track));
    expect("point: followed while moving",.85f,1,pointing,[&](const HandFrame& f) {
        HandGestures g;
        int n=0,hits=0;
        for(auto& s:repeat(30,[&](uint64_t ms,float t) {return moved(f,ms,1.5f*knuckles(f)*std::sin(pi*t));})) {
            ++n;hits+=g.sample(s,{},false).action==Gesture::Track;
        }
        return hits>n*.6f;
    });
    // Gestures that resemble each other, or pass through each other.
    expect("fist taken for a pinch",0,0,label("fist"),held(Gesture::Pinch));
    expect("pinch taken for a fist",0,0,label("ok"),held(Gesture::Fist));
    expect("arriving hand: only a high five",.80f,1,open,[&](const HandFrame& f) {
        return only(repeat(32,[&](uint64_t ms,float t) {
            auto ease=[](float u) {u=std::clamp(u,0.f,1.f);return u*u*(3-2*u);};
            return moved(f,ms,knuckles(f)*(2*(1-ease(t/.5f))-.7f*(ease((t-.25f)/.25f)-ease((t-.5f)/.25f))));
        }),Gesture::Five);
    });
    for(float wait:{0.f,.4f}) for(float period:{.8f,1.6f})
        expect("wave: only a wave",.80f,1,open,[&](const HandFrame& f) {
            return only(repeat(int((wait+3*period)/.067f),[&](uint64_t ms,float t) {
                return moved(f,ms,.9f*knuckles(f)*std::sin(2*pi*std::max(0.f,t-wait)/period));
            }),Gesture::Wave);
        });
    expect("wave, then a hand left up",.80f,1,open,[&](const HandFrame& f) {
        return only(repeat(60,[&](uint64_t ms,float t) {
            return moved(f,ms,.8f*knuckles(f)*std::sin(2*pi*std::min(t,2.4f)/.8f));
        }),Gesture::Wave);
    });
    expect("wave: small",.80f,1,open,[&](const HandFrame& f) {
        return answers(repeat(30,[&](uint64_t ms,float t) {
            return moved(f,ms,.42f*knuckles(f)*std::sin(2*pi*t/.8f));
        }),Gesture::Wave);
    });
    check(failed.empty(),failed.c_str());
}
static void five(bool close,int interrupt) {
    Workbench desk;
    if(close) {
        desk.gesture(call(1,{}));
        for(int n=0;n<65;n++) desk.advance(.1);
    }
    check(desk.gesture({Gesture::Five,{1,0}}),"five refused");
    int lifted=0;
    float peak=0,windup=0,contact=0;
    for(int n=0;n<500;n++) {
        auto s=desk.advance(1./240);
        auto& p=s.pose;
        if(!p.articulation[1].presentPad) {
            if(lifted) {
                check(lifted==383 && peak>.95f,"five cut short");
                check(p.paw[1].y==(close?held:12),"five missed landing");
                return;
            }
            continue;
        }
        ++lifted;
        if(lifted==57) check(p.balance<-5 && p.paw[1].z<=(close?116:56),"reach before bracing");
        if(lifted==168) check(p.articulation[1].toe[3].splay>.12f && p.tilt>0,"missing tap");
        if(lifted==interrupt) {
            if(close) desk.gesture({Gesture::Push});else desk.gesture(call(-1,{}));
        }
        LegIK ik(p,1);
        check(!ik.limited && p.paw[0].y==(close?held:12),"five IK or other paw");
        if(lifted==115) windup=ik.sole.z;
        if(lifted==158) {
            contact=ik.sole.z;
            check(contact-windup>30 && ik.wrist.y>ik.bend.y+20,"no upward strike");
            Skeleton rig;
            Surface skin;
            static const Mesh cat=Sculpt{}.build();
            deform(cat,p,skin,rig);
            auto view=Stage::camera(0,s);
            auto head=view.project(rig.joint[bones::head]),pad=view.project(ik.sole);
            check(pad.x-head.x>75 && pad.y<head.y+25 && -ik.frame.y.z>.95f,"pad not beside face");
        }
        if(lifted==200) check(contact-ik.sole.z>4 && contact-ik.sole.z<6,"missing rebound");
        if(lifted==220) check(contact-ik.sole.z<6,"paw pulled away too soon");
        peak=std::max(peak,-ik.frame.y.z);
    }
    check(false,"unbounded five");
}
static void cheekRub() {
    Workbench desk;
    desk.beckon({});
    for(int i=0;i<65;i++) desk.advance(.1);
    Workbench left=desk,right=desk;
    check(left.gesture({Gesture::Pet,{-1,0}}) && right.gesture({Gesture::Pet,{1,0}}),"rub");
    for(int tick=1;tick<=240;tick++) {
        auto a=left.advance(1./240).pose,b=right.advance(1./240).pose;
        if(tick==72) {
            check(a.tilt>.2f && b.tilt<-.2f && a.ears[0]<a.ears[1],"lean into hand");
            check(a.blink>.9f && a.lean>8,"relaxed press");
        }
        if(tick==168) check(a.tilt<0 && b.tilt>0,"cheek did not follow stroke");
        for(int i=0;i<2;i++) check(a.paw[i].y==held && b.paw[i].y==held,"rub lifted paw");
    }
}
static void replay(int hz) {
    Workbench desk;
    desk.setLive(true);
    for(int i=0;i<6;i++) desk.advance(.1);
    desk.tap();desk.advance(.1);
    check(!desk.gesture({Gesture::Pet}),"pet from desk");
    desk.gesture(call(1,{}));
    bool rebound=false;
    Scene s;
    for(int n=0;n<7*hz;n++) {
        s=desk.advance(1./hz);
        for(auto press:s.bench.press) if(press.drop>0) {rebound=true;check(!s.depart,"abandoned stroke");}
    }
    check(rebound && desk.atRim(),"typing to rim");
    desk.gesture({Gesture::Track,{1,0}});
    s=desk.advance(.075);
    check(s.pose.gazeX>.65f && s.pose.yaw<.12f,"eyes should lead");
    s=desk.advance(.1);
    check(s.pose.yaw>.12f,"head follow");
    check(desk.gesture({Gesture::Pet}),"pet");
    check(!desk.gesture({Gesture::Track,{-1,0}}),"follow during an answer");
    for(int n=0;n<hz/2;n++) s=desk.advance(1./hz);
    check(s.pose.blink>.85f,"pet eyes");
    desk.gesture({Gesture::Push});
    check(desk.advance(.1).close==1,"interrupted pet");
    for(int n=0;n<9*hz;n++) s=desk.advance(1./hz);
    check(desk.listening() && s.depart==0,"return");
    desk.gesture(call(-1,{}));desk.clearVision(false);
    check(desk.approaching(),"pointer press lost current direction");
    desk.clearVision();
    check(!desk.approaching(),"revocation");
    desk.beckon({});desk.clearVision();
    check(desk.approaching(),"revoked manual call");
}
// The worker reports both hands in either order. A hand at rest must not hide
// the other, and two hands doing the same thing get a single answer.
static void bothHands() {
    auto pair=[](HandFrame a,const HandFrame& b) {
        a.secondConfidence=b.confidence;
        std::copy(b.joint,b.joint+21,a.secondJoint);
        return a;
    };
    for(int side:{1,-1}) for(int order=0;order<3;order++) {
        auto both=[&](int i,const HandFrame& a,const HandFrame& b) {
            return order==0 || (order==2 && i%2)?pair(a,b):pair(b,a);
        };
        HandGestures g;
        int calls=0,fives=0,total=0;
        for(int i=0;i<=8;i++) {
            auto t=10000+75*i;
            auto rest=hand(t,Down,-side,.75f);
            auto cue=g.sample(both(i,hand(t,(i/2)%2?Curling:Pointing,side,.25f),rest),{},false);
            calls+=cue.action==Gesture::Beckon;
            total+=cue.action!=Gesture::None && cue.action!=Gesture::Track;
        }
        check(calls==1 && total==1,"a resting hand hid the call");
        for(int i=0;i<60;i++) {
            auto t=20000+75*i;
            auto cue=g.sample(both(i,hand(t,Open,side,.25f),hand(t,Open,-side,.75f)),{},false);
            fives+=cue.action==Gesture::Five;
        }
        check(fives==1,"two open hands answered twice");
        // The hand that remains keeps its latch when the other one leaves.
        for(int i=0;i<30;i++)
            check(g.sample(hand(24500+75*i,Open,-side,.75f),{},false).action==Gesture::None,"latch after a hand left");
    }
}
int main(int argc,char** argv) {
    check(argc==2,"usage: gestures_test hands.txt");
    trials();detect();bothHands();cheekRub();
    for(int ms:{67,33}) {
        sampleMs=ms;
        std::printf("Sampled every %d ms\n",ms);
        photographs(argv[1]);
    }
    for(bool close:{false,true}) for(int tick:{1,192,383}) five(close,tick);
    for(int hz:{30,60,120,144,165,240}) replay(hz);
    auto purr=DeskMix::make<16000>(5,3);
    check(purr.size()==32044 && std::any_of(purr.begin()+44,purr.end(),[](char c){return c!=0;}),"purr");
    std::puts("Both hands, interruptions and six replay rates passed");
}
