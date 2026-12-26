#pragma once
#include "point.hpp"
#include "npr/model.hpp"

namespace paw {
// Wire format of tools/vision.py. Raw camera coordinates; mirror the target,
// not the anatomy. Signed handedness confidence: Right positive, absent zero.
struct HandFrame {
    uint64_t ms=0;
    float confidence=0,aspect=0;
    npr::Vec joint[21]{};
    float secondConfidence=0;
    npr::Vec secondJoint[21]{};
};

enum class Gesture { None, Beckon, Track, Five, Pet, Push, Wave, Pinch, ThumbsUp, Peace, Fist, Heart, Pounce, Count };
struct VisionOptions {
    int device=-1; // Session ID, mapped to a capture index at startup.
    bool mirror=true,purr=false;
    int sensitivity=1;
    bool enabled[int(Gesture::Count)]={false,true,true,true,true,true,true,true,true,true,true,true,true};
};
struct Cue {
    Gesture action=Gesture::None;
    Point target{};
};

// Per-sample diagnostics. candidateMs spans the qualifying samples only.
struct GestureTrace {
    float width=0,palmY=0,normalY=0,normalZ=0,indexFlex=0;
    bool facing=false,index=false,petZone=false,bent=false;
    int others=0,bends=0;
    uint64_t held=0,cooldown=0,candidateMs=0;
};

// One hand gives one answer per sample. In order: heart, pinch, thumbs up, peace,
// fist, pounce or wave, beckon, push, high five, pet. Following a fingertip comes
// last, because most of the others pass through a pointing hand.
class Gestures {
    using Vec=npr::Vec;
public:
    // Longest gap between usable samples of one hand. Blur, occlusion and a
    // flipped left/right label often spoil two samples in a row at 15 Hz.
    static constexpr uint64_t gap=240;
private:
    uint64_t last=0,seen=0,labelled=0,cooldown=0,pushCooldown=0;
    int side=0;
    Vec previous{},facet{};
    float width=0;
    // Each candidate is bounded to one continuous hand and pose.
    uint64_t curlStart=0,curlSeen=0,change=0,openStart=0,still=0,stroke=0;
    int bends=0,direction=0,curlFace=0;
    bool bent=false,raised=false;
    float rest=0,trend=0; // finger angle when extended, recent palm scale
    Vec anchor{};
    float stillWidth=0,extreme=0;
    // Recent open palms, smoothed. A push is judged against any of them, so it
    // may start at any moment and does not have to fit a fixed window.
    struct Palm {uint64_t ms=0;Vec at{},tips{};float scale=0,height=0;} recent[48],smooth;
    int palms=0;
    static float norm(Vec a) {return std::sqrt(dot(a,a));}
    static float cosine(Vec a,Vec b) {return dot(a,b)/std::max(.000001f,norm(a)*norm(b));}
    Gesture pose=Gesture::None,sweep=Gesture::None;
    uint64_t pointStart=0,pointSeen=0;
    uint64_t poseStart=0,poseSeen=0,sweepStart=0,sweepSeen=0,pounceUntil=0;
    Vec poseAnchor{},pairAnchor{},contactAnchor{},sweepAnchor{};
    float peak=0,low=0,sweepWidth=0;
    int sign=0,turns=0;
    bool latched=false,pinched=false,following=false;

    static constexpr float smallest=.03f; // palm width in frame widths

    // Depth is wrist-relative for each hand. Compare contacts in image space.
    static bool heart(const HandFrame& f,const Vec* p,float w,Vec& other) {
        if(!(f.confidence*f.secondConfidence<0 && std::abs(f.secondConfidence)>=.70f &&
             std::abs(f.secondConfidence)<=1)) return false;
        Vec q[21];
        for(int i=0;i<21;i++) {
            auto a=f.secondJoint[i];
            if(!(std::abs(a.x)<2 && std::abs(a.y)<2 && std::abs(a.z)<2)) return false;
            q[i]={a.x,a.y/f.aspect,a.z};
        }
        float v=norm(q[5]-q[17]);
        if(v<smallest || v>.6f || v<.65f*w || v>1.55f*w ||
           norm(cross(q[5]-q[0],q[17]-q[0]))<.25f*v*v) return false;
        other=(q[0]+q[9])*.5f;
        float scale=(w+v)*.5f;
        auto touch=[&](int i) {
            return std::hypot(p[i].x-q[i].x,p[i].y-q[i].y)<.36f*scale;
        };
        auto half=[](const Vec* a,float d,float inward) {
            return (a[4].x-a[0].x)*inward>.4f*d && (a[8].x-a[0].x)*inward>.4f*d &&
                   a[4].y-a[8].y>.46f*d && a[4].y-a[6].y>.55f*d;
        };
        float dx=q[0].x-p[0].x,dir=dx>0?1.f:-1.f;
        return std::abs(dx)>1.2f*scale && touch(4) && touch(8) &&
               half(p,w,dir) && half(q,v,-dir);
    }
    void resetHand() {
        side=0;
        pose=sweep=Gesture::None;
        pinched=latched=false;
        pointStart=0;
        curlStart=openStart=still=stroke=0;
        raised=false;
    }
public:
    Cue sample(const HandFrame& f,const VisionOptions& opt,bool close,GestureTrace* trace=nullptr) {
        if(trace) *trace={};
        const auto t=f.ms;
        if(t<=last) return {};
        last=t;
        const auto elapsed=t-seen;
        // A spoiled sample is skipped. Only a lasting loss drops the candidates.
        if(elapsed>gap) resetHand();
        const auto confidence=std::abs(f.confidence);
        if(!(confidence>=.70f && confidence<=1 && f.aspect>=.5f && f.aspect<=3)) return {};
        Vec p[21];
        for(int i=0;i<21;i++) {
            auto q=f.joint[i];
            if(!(std::abs(q.x)<2 && std::abs(q.y)<2 && std::abs(q.z)<2)) return {};
            p[i]={q.x,q.y/f.aspect,q.z};
        }
        int hand=f.confidence>0?1:-1;
        Vec palm=(p[0]+p[9])*.5f;
        float w=norm(p[5]-p[17]);
        auto normal=cross(p[5]-p[0],p[17]-p[0]);
        if(w<smallest || w>.6f || norm(normal)<.25f*w*w) return {};
        normal=unit(normal);
        // Swapping hands mirrors the palm. A flipped label alone does not.
        if(hand==side) labelled=t;
        else if(side && t-labelled<=gap && dot(normal,facet)>.5f) hand=side;
        const float reach=std::min(2.4f,1+.012f*elapsed)*w;
        if(hand!=side || norm(palm-previous)>reach || w>1.5f*width || w<.65f*width) {
            resetHand();
            labelled=t;
        }
        seen=t;facet=normal;
        previous=palm;width=w;side=hand;
        normal=normal*float(hand);
        auto cue=[&](Gesture action,Vec point,uint64_t candidateMs=0)->Cue {
            if(!opt.enabled[int(action)]) return {};
            if(trace) trace->candidateMs=candidateMs;
            if(action==Gesture::Push || action>=Gesture::Wave) pushCooldown=t+850;
            if(action!=Gesture::Track) {cooldown=t+850;pointStart=0;}
            return {action,{std::clamp((point.x-.5)*(opt.mirror?-3.:3.),-1.,1.),
                            std::clamp((point.y*f.aspect-.5)*3.,-1.,1.)}};
        };
        float threshold=1.f+.16f*(1-opt.sensitivity);
        auto flex=[&](int i) {return cosine(p[i+1]-p[i],p[i+3]-p[i+1]);};
        auto straight=[&](int i) {
            return flex(i)>.66f && norm(p[i+3]-p[0])>norm(p[i+1]-p[0])+.17f*w;
        };
        bool index=straight(5);
        int others=straight(9)+straight(13)+straight(17);
        bool upright=p[0].y-p[9].y>.42f*w;
        bool facing=normal.z<-.53f && upright;
        bool petZone=std::abs(palm.x-.5f)<=.31f && palm.y*f.aspect<=.52f && palm.y>=0;
        if(trace) {
            trace->width=w;trace->palmY=palm.y*f.aspect;
            trace->normalY=normal.y;trace->normalZ=normal.z;trace->indexFlex=flex(5);
            trace->facing=facing;trace->index=index;trace->others=others;trace->petZone=petZone;
            if(t<cooldown) trace->cooldown=cooldown-t;
        }
        bool flat=index && others==3;
        Vec other{},target=palm;
        Gesture shape=Gesture::None;
        auto folded=[&](int i) {
            return flex(i)<.35f && norm(p[i+3]-palm)<1.05f*w;
        };
        bool fist=folded(5) && folded(9) && folded(13) && folded(17);
        // A raised thumb leaves the fingers looser than a fist does.
        auto tucked=[&](int i) {return flex(i)<.72f && norm(p[i+3]-palm)<1.2f*w;};
        bool thumb=norm(p[4]-p[3])>.08f*w && norm(p[3]-p[2])>.08f*w;
        // Do not take the closed half of a beckon for a pose.
        const bool curling=curlStart && !others && t-std::max(change,curlStart)<900;
        // Touching tips meet in the image, while their depths often disagree.
        // The other fingers tell a pinch from a fist whose thumb rests on the index.
        const bool away=!tucked(9) || !tucked(13) || !tucked(17);
        pinched=!curling && thumb && away && norm(p[8]-palm)>.80f*w &&
                std::hypot(p[4].x-p[8].x,p[4].y-p[8].y)<(pinched?.45f:.32f)*w &&
                norm(p[4]-p[8])<(pinched?.90f:.70f)*w;
        if(heart(f,p,w,other)) {
            shape=Gesture::Heart;
            target=(p[4]+p[8])*.5f;
        } else if(pinched && !fist) {
            shape=Gesture::Pinch;
            target=(p[4]+p[8])*.5f;
        } else if(tucked(5) && tucked(9) && tucked(13) && tucked(17) && thumb && !curling &&
                  p[2].y-p[4].y>.40f*w &&
                  p[4].y<std::min(p[5].y,p[17].y)-.52f*w &&
                  cosine(p[3]-p[2],p[4]-p[3])>.65f) shape=Gesture::ThumbsUp;
        else if(facing && index && straight(9) && folded(13) && folded(17) &&
                norm(p[8]-p[12])>.46f*w) shape=Gesture::Peace;
        else if(fist && facing && !curling) shape=Gesture::Fist;

        // One or two misread frames neither end a held pose nor let it answer again.
        // A heart must stay joined throughout.
        if(shape!=pose && pose!=Gesture::Heart && poseStart && t-poseSeen<=110) return {};
        if(shape!=pose) {pose=shape;latched=false;poseStart=0;}
        if(shape!=Gesture::None) {
            // A beckoning finger that stays down was a fist. Count some of that time.
            const auto down=curlStart && bent && shape==Gesture::Fist?std::max(change,t-250):t;
            sweep=Gesture::None;
            curlStart=openStart=still=stroke=0;
            raised=false;
            poseSeen=t;
            if(!opt.enabled[int(shape)] || t<cooldown) {poseStart=0;return {};}
            if(!poseStart || norm(palm-poseAnchor)>.4f*w ||
               (shape==Gesture::Heart && (norm(other-pairAnchor)>.3f*w ||
                                          norm(target-contactAnchor)>.3f*w))) {
                poseStart=poseStart?t:down;poseAnchor=palm;pairAnchor=other;contactAnchor=target;
            }
            if(trace) trace->held=t-poseStart;
            int delay=shape==Gesture::Pinch?180:shape==Gesture::Fist?480:360;
            if(!latched && t-poseStart>=delay*threshold) {
                latched=true;
                return cue(shape,target,t-poseStart);
            }
            return {};
        }

        // Require an outbound leg and a reversal within a single time window. A hand
        // that settles after arriving also turns back once, so a small wave must
        // turn twice.
        bool fast=index && !others;
        Gesture motion=fast?Gesture::Pounce:Gesture::Wave;
        // Fingertips also move when only the wrist swings.
        Vec pos=fast?p[8]:(p[8]+p[12]+p[16]+p[20])*.25f;
        if(!opt.enabled[int(motion)] || t<cooldown || (fast && t<pounceUntil)) sweep=Gesture::None;
        else if(!facing || (!fast && (!flat || (close && normal.y>=.48f && petZone)))) {
            if(t-sweepSeen>gap) sweep=Gesture::None;
        } else if(sweepSeen=t,sweep!=motion || t-sweepStart>(fast?440u:2300u) ||
                std::abs(pos.y-sweepAnchor.y)>(fast?.42f:.55f)*w ||
                std::abs(w-sweepWidth)>(fast?.18f:.25f)*w) {
            sweep=motion;sweepStart=t;sweepAnchor=pos;sweepWidth=w;peak=low=pos.x;sign=turns=0;
        } else {
            float dx=pos.x-peak,travel=(fast?.85f:.72f)*w*threshold;
            if(!sign) {
                peak=std::max(peak,pos.x);
                low=std::min(low,pos.x);
                if(peak-low>travel) {sign=pos.x==peak?1:-1;peak=pos.x;}
            }
            else if(sign*dx>0) peak=pos.x;
            else if(!fast && !turns && sign*dx < -travel) {turns=1;low=peak;peak=pos.x;sign=-sign;}
            if(sign && (fast?sign*dx < -travel && t-sweepStart>=100:
                        turns && t-sweepStart>=220 &&
                        (std::abs(peak-low)>1.f*w*threshold || sign*(pos.x-peak) < -.5f*w*threshold))) {
                sweep=Gesture::None;
                curlStart=openStart=still=stroke=0;
                if(fast) pounceUntil=t+2500;
                else raised=true; // stopping with the hand up is not a high five
                return cue(motion,pos,t-sweepStart);
            }
        }
        // Any joint may do the bending, so measure the outer finger against the
        // palm and compare with the same finger extended. Seen from behind, an
        // open or typing hand looks similar, so there the others must be folded.
        const int face=!upright?0:normal.z<-.53f?1:normal.z>.53f?-1:0;
        const bool calling=face>0?!others:face<0 && folded(9) && folded(13) && folded(17);
        if(t<cooldown || t-curlStart>3000 || t-curlSeen>gap || (face && face!=curlFace)) curlStart=0;
        if(calling && t>=cooldown) {
            const float angle=std::acos(std::clamp(cosine(p[5]-p[0],p[8]-p[6]),-1.f,1.f));
            curlSeen=t;
            if(!curlStart && index && angle<1.f) {
                curlStart=t;change=0;curlFace=face;
                bends=0;bent=false;rest=angle;
            }
            if(curlStart) {
                const float away=angle-rest;
                if(!bends && !bent && away<.35f) {
                    // Still extended. The call starts when the finger leaves here.
                    curlStart=t;
                    rest+=away*(away<0?1.f:.1f);
                }
                if(t-change>=85) {
                    if(!bent && away>.66f*threshold) {bent=true;change=t;}
                    else if(bent && away<.46f) {
                        bent=false;change=t;
                        if(++bends==2) {
                            if(trace) trace->bends=2;
                            auto span=t-curlStart;
                            curlStart=0;return cue(Gesture::Beckon,p[8],span);
                        }
                    }
                }
            }
        }
        if(trace && curlStart) {trace->bends=bends;trace->bent=bent;}
        if(!flat || !facing) {openStart=still=0;raised=false;}
        else {
            Palm now{t,palm,(p[8]+p[12]+p[16]+p[20])*.25f,std::hypot(p[5].x-p[17].x,p[5].y-p[17].y),p[0].y-p[9].y};
            if(!openStart) {
                openStart=t;palms=0;
                smooth=now;trend=now.scale;
            }
            const float blend=std::min(1.f,elapsed/90.f);
            smooth.ms=t;
            smooth.at=smooth.at+(now.at-smooth.at)*blend;
            smooth.tips=smooth.tips+(now.tips-smooth.tips)*blend;
            smooth.scale+=(now.scale-smooth.scale)*blend;
            smooth.height+=(now.height-smooth.height)*blend;
            trend+=(smooth.scale-trend)*std::min(1.f,elapsed/350.f);
            // An approaching palm is a push in the making, not a held one.
            const bool growing=smooth.scale>trend*1.04f;
            // A push must grow in both projected dimensions without sweeping sideways.
            if(opt.enabled[int(Gesture::Push)] && t>=pushCooldown) for(int i=0;i<std::min(palms,48);i++) {
                const auto& then=recent[i];
                const auto span=t-then.ms;
                if(span<120 || span>1100 || smooth.scale<=then.scale*(1+.21f*threshold) ||
                   smooth.height<=then.height*(1+.14f*threshold) || norm(smooth.at-then.at)>.5f*w) continue;
                openStart=still=0;raised=true;return cue(Gesture::Push,palm,span);
            }
            recent[palms++%48]=smooth;
            // A high five rests. Neither a slow wave at its turning point nor a
            // hand that starts to move again does.
            float left=smooth.tips.x,right=left;
            bool resting=true;
            for(int i=0;i<std::min(palms,48);i++) {
                const auto& then=recent[i];
                const auto age=t-then.ms;
                if(age>950) continue;
                left=std::min(left,then.tips.x);right=std::max(right,then.tips.x);
                if(age<=140 && norm(smooth.tips-then.tips)>.12f*w) resting=false;
            }
            if(right-left>.65f*w) resting=false;
            // Nor does a hand that has just let go of another pose.
            if(poseSeen && t-poseSeen<1500) resting=false;
            if(!still || growing || norm(smooth.at-anchor)>.25f*w || std::abs(smooth.scale-stillWidth)>.12f*w) {
                anchor=smooth.at;still=t;stillWidth=smooth.scale;
            }
            if(trace) trace->held=t-still;
            if(opt.enabled[int(Gesture::Five)] && !raised && resting && t>=cooldown+(cooldown?400:0) && t-still>=520*threshold) {
                raised=true;return cue(Gesture::Five,palm,t-still);
            }
        }
        if(!close || !flat || normal.y<.48f || !petZone || t<cooldown || (stroke && t-stroke>2000)) stroke=0;
        else if(!stroke) {stroke=t;extreme=palm.x;direction=0;}
        else {
            float dx=palm.x-extreme,travel=.62f*w*threshold;
            if(!direction && std::abs(dx)>travel) {direction=dx>0?1:-1;extreme=palm.x;}
            else if(direction*dx>0) extreme=palm.x;
            else if(direction*dx < -travel) {
                auto span=t-stroke;stroke=0;
                if(span>=360) return cue(Gesture::Pet,palm,span);
            }
        }
        // Pointing: the finger reaches out and the thumb is not closing in on it.
        const bool pointing=index && !others && t>=cooldown && norm(p[8]-palm)>1.5f*w &&
                            std::hypot(p[4].x-p[8].x,p[4].y-p[8].y)>.8f*w;
        if(pointStart && t-pointSeen>110) pointStart=0;
        if(!pointing) return {};
        if(!pointStart) {pointStart=t;following=false;}
        pointSeen=t;
        if(t-pointStart<300 || busy(t)) return {};
        following=true;
        return cue(Gesture::Track,p[8]);
    }
    // Another gesture is under way, so a pointing finger may belong to it.
    bool busy(uint64_t t) const {
        return (curlStart && (bent || (bends && t-change<900))) || (sweep!=Gesture::None && sign && !(sweep==Gesture::Pounce && pointStart && (following || t-pointStart>=500))) ||
               (pose!=Gesture::None && poseStart && !latched) || stroke;
    }
    bool joined() const {return pose==Gesture::Heart;}
    // The other hand has just answered. Share its cooldown, and wait for this
    // hand to change before it may answer too.
    void defer(const Gestures& other) {
        cooldown=std::max(cooldown,other.cooldown);
        pushCooldown=std::max(pushCooldown,other.pushCooldown);
        curlStart=openStart=still=stroke=0;
        sweep=Gesture::None;
        latched=raised=true;
    }
};

// One recognizer per hand, so a hand at rest in view cannot hide the one that
// is gesturing. The worker may swap its two slots. Match hands by position.
class HandGestures {
    using Vec=npr::Vec;
    struct Slot {
        Gestures detector;
        Vec palm{};
        uint64_t seen=0;
        // A hand lost for a moment keeps its place.
        float distance(Vec p,uint64_t t) const {
            return seen && t-seen<=Gestures::gap?std::hypot(p.x-palm.x,p.y-palm.y):.3f;
        }
    } hands[2];
    uint64_t last=0;
    int lead=0;
    static Vec middle(const Vec* joint,float aspect) {
        auto p=(joint[0]+joint[9])*.5f;
        return {p.x,p.y/std::max(.5f,aspect),0};
    }
public:
    Cue sample(const HandFrame& f,const VisionOptions& opt,bool close,GestureTrace* trace=nullptr) {
        if(trace) *trace={};
        if(f.ms<=last) return {};
        last=f.ms;
        HandFrame view[2];
        view[0].ms=view[1].ms=f.ms;
        view[0].aspect=view[1].aspect=f.aspect;
        bool present[2]{};
        auto put=[&](int slot,float confidence,const Vec* joint) {
            view[slot].confidence=confidence;
            std::copy(joint,joint+21,view[slot].joint);
            hands[slot].palm=middle(joint,f.aspect);
            present[slot]=true;
        };
        const auto a=middle(f.joint,f.aspect),b=middle(f.secondJoint,f.aspect);
        if(f.confidence!=0 && f.secondConfidence!=0) {
            int first=hands[1].distance(a,f.ms)+hands[0].distance(b,f.ms)<
                      hands[0].distance(a,f.ms)+hands[1].distance(b,f.ms);
            put(first,f.confidence,f.joint);
            put(1-first,f.secondConfidence,f.secondJoint);
            // Only one recognizer looks for a heart, or both would answer it.
            view[0].secondConfidence=view[1].confidence;
            std::copy(view[1].joint,view[1].joint+21,view[0].secondJoint);
        } else if(f.confidence!=0) put(hands[1].distance(a,f.ms)<hands[0].distance(a,f.ms),f.confidence,f.joint);
        Cue cue[2];
        GestureTrace seen[2];
        for(int i=0;i<2;i++) {
            if(present[i]) hands[i].seen=f.ms;
            if(i && hands[0].detector.joined()) hands[1].detector.defer(hands[0].detector);
            else cue[i]=hands[i].detector.sample(view[i],opt,close,trace?&seen[i]:nullptr);
        }
        // Neither does one hand follow while the other is in the middle of something.
        for(int i=0;i<2;i++)
            if(cue[i].action==Gesture::Track && present[1-i] && hands[1-i].detector.busy(f.ms)) cue[i]={};
        auto rank=[&](int i) {
            return cue[i].action==Gesture::None?0:cue[i].action==Gesture::Track?1:2;
        };
        if(rank(1-lead)>rank(lead) || (!rank(lead) && !present[lead] && present[1-lead])) lead=1-lead;
        if(rank(lead)==2) hands[1-lead].detector.defer(hands[lead].detector);
        if(trace) *trace=seen[lead];
        return cue[lead];
    }
};
} // namespace paw
