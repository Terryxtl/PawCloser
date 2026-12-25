#pragma once
// The clips of the review tool: every behaviour on its own and the whole-body
// moves as the desktop plays them. The clearance test judges the same ones.
#include "../src/npr/stage.hpp"
#include <chrono>
#include <cstdlib>
#include <map>
#include <optional>
#include <random>
#include <string>

namespace paw::npr {
inline constexpr const char* leafNames[]={
    "none","breath","blink","earflick","yawn","lickpaw","washface","groom","shake","scratch",
    "sit","lie","loaf","siderest","curl","roll","wake","stretch","look","sniff","trackmouse","explore","crawl",
    "tailplay","tailpounce","knead","keyplay","mouseplay","pounce","tilt","tailup","shy","tailflick","earsback","puff",
    "approach","rub","slowblink","waitpet","return","type","slack","daydream","observe","resume"};
// The desk applies this to every pose. Set PAW_RAW to look at the authored ones.
inline void separate(Scene& s) {
    static const bool raw=std::getenv("PAW_RAW")!=nullptr;
    if(raw) return;
    Separation::resolve(s.pose);
    if(s.guest.cat>=0) Separation::resolve(s.guest.pose);
}
using Clip=std::vector<Scene>;
inline std::vector<std::string> split(const std::string& s,char c=',') {
    std::vector<std::string> out;
    size_t i=0;
    while(i<=s.size()) {
        size_t j=s.find(c,i);
        if(j==std::string::npos) j=s.size();
        out.push_back(s.substr(i,j-i));
        i=j+1;
    }
    return out;
}
inline std::vector<std::string> library() {
    std::vector<std::string> names;
    for(int i=1;i<int(paw::Behavior::Count);i++) if(paw::Behavior(i)!=paw::Behavior::Approach && paw::Behavior(i)!=paw::Behavior::Return) names.push_back(leafNames[i]);
    for(const char* extra:{"call","home","actions","handoff","five","wave","pinch","fist","leap","like","peace","heart","rimfive","rimpet","rimleap","visit","typing","idle"})
        names.push_back(extra);
    return names;
}
inline Clip record(const std::string& name) {
    Clip clip;
    if(auto at=name.find('@');at!=std::string::npos) {
        clip=record(name.substr(0,at));
        for(auto& s:clip) s.cat=std::clamp(std::atoi(name.c_str()+at+1),0,breedCount-1);
        return clip;
    }
    for(int i=1;i<int(paw::Behavior::Count);i++) if(name==leafNames[i]) {
        int n=int(paw::behaviorMs[i]*.06f+.5f);
        bool rim=paw::Behavior(i)==paw::Behavior::Rub || paw::Behavior(i)==paw::Behavior::WaitPet;
        for(int k=0;k<=n;k++) {
            Scene s;
            if(rim) Visit::rim(s);
            else Route::sample(s,0);
            behaviorPose(s,paw::Behavior(i),float(k)/n);
            separate(s);
            s.clock=clip.size()/60.;
            clip.push_back(s);
        }
        return clip;
    }
    // long:<leaf> goes on for twelve laps, where the strokes start to differ.
    if(name.rfind("long:",0)==0) {
        for(int i=1;i<int(paw::Behavior::Count);i++) if(name.substr(5)==leafNames[i]) {
            const auto stay=paw::dwell(paw::Behavior(i));
            const int n=int(paw::behaviorMs[i]*.06f+.5f),stop=int(stay.at*n),unit=std::max(1,int(stay.period*n+.5f)),laps=stay.loops()?12*unit:0;
            for(int k=0;k<=n+laps;k++) {
                const int run=std::clamp(k-stop,0,laps);
                paw::Style style;
                style.lap=run<laps?stay.period*(run%unit)/unit:0;
                style.laps=run/unit;style.whim=5.3f;
                Scene s;
                if(paw::Behavior(i)==paw::Behavior::WaitPet) Visit::rim(s);
                else Route::sample(s,0);
                behaviorPose(s,paw::Behavior(i),float(k-run)/n,style);
                separate(s);
                s.clock=clip.size()/60.;
                clip.push_back(s);
            }
        }
        return clip;
    }
    // play:<leaf> runs the whole sequence with the scheduler's own joins.
    if(name.rfind("play:",0)==0) {
        Workbench cat;
        cat.setLive(true);
        cat.configure({true});
        for(int i=0;i<60;i++) cat.advance(1./60);
        for(int i=1;i<int(paw::Behavior::Count);i++) if(name.substr(5)==leafNames[i]) cat.rehearse(paw::Behavior(i));
        bool started=false;
        for(int i=0,rest=0;i<3600 && rest<30;i++) {
            clip.push_back(cat.advance(1./60));
            bool active=cat.behavior()!=paw::Behavior::None;
            started|=active;
            if(started && !active) ++rest;
        }
        return clip;
    }
    // chaos:<seed> interrupts everything with everything for half a minute.
    if(name.rfind("chaos:",0)==0) {
        std::mt19937 rng(unsigned(std::atoi(name.c_str()+6)));
        auto draw=[&](int n) {return int(rng()%unsigned(n));};
        Workbench cat(rng());
        cat.setLive(true);
        cat.configure({true,true,false,2});
        for(int i=0;i<1800;i++) {
            if(!draw(75)) switch(draw(6)) {
            case 0: cat.beckon({draw(200)*.01-1,draw(200)*.01-1}); break;
            case 1: cat.retreat(); break;
            case 2: cat.rehearse(paw::Behavior(1+draw(int(paw::Behavior::Count)-1))); break;
            case 3: for(int k=0;k<6;k++) cat.tap(); break;
            default: cat.gesture({paw::Gesture(1+draw(int(paw::Gesture::Count)-1)),{draw(200)*.01-1,draw(200)*.01-1}});
            }
            // Frames of uneven length, as on a busy machine.
            clip.push_back(cat.advance(draw(9)?1./60:1./20));
        }
        return clip;
    }
    if(name=="actions") {
        Animator sim;
        for(int i=0;i<720;i++) sim.advance(1./60);
        for(int i=0;i<720;i++) {
            Scene s;
            s.pose=sim.advance(1./60);
            s.depart=1;
            separate(s);
            s.clock=clip.size()/60.;
            clip.push_back(s);
        }
        return clip;
    }
    if(name=="handoff") {
        for(int t=0;t<=Handoff::length;t+=4) {
            Scene s;
            Handoff::sample(s,t,1);
            separate(s);
            s.clock=clip.size()/60.;
            clip.push_back(s);
        }
        return clip;
    }
    static const std::map<std::string,std::pair<paw::Gesture,bool>> gestures={
        {"five",{paw::Gesture::Five,false}},{"wave",{paw::Gesture::Wave,false}},{"pinch",{paw::Gesture::Pinch,false}},
        {"fist",{paw::Gesture::Fist,false}},{"like",{paw::Gesture::ThumbsUp,false}},{"peace",{paw::Gesture::Peace,false}},{"heart",{paw::Gesture::Heart,false}},{"leap",{paw::Gesture::Pounce,false}},
        {"rimfive",{paw::Gesture::Five,true}},{"rimpet",{paw::Gesture::Pet,true}},{"rimleap",{paw::Gesture::Pounce,true}}};
    Workbench cat;
    cat.setLive(name!="typing");
    auto run=[&](int n) {for(int i=0;i<n;i++) clip.push_back(cat.advance(1./60));};
    auto skip=[&](int n) {for(int i=0;i<n;i++) cat.advance(1./60);};
    if(auto g=gestures.find(name);g!=gestures.end()) {
        if(g->second.second) cat.beckon({});
        skip(g->second.second?384:60);
        cat.gesture({g->second.first,{.6,-.25}});
        run(110);
        return clip;
    }
    if(name=="visit") {
        // Down to the bar and back up, with the jumps in full.
        skip(60);cat.beckon({});
        for(int i=0;i<1200 && !cat.atRim();i++) run(1);
        run(60);cat.retreat();
        for(int i=0;i<1200 && (i<60 || cat.away());i++) run(1);
        return clip;
    }
    if(name=="call") {skip(60);cat.beckon({});run(384);return clip;}
    if(name=="home") {cat.beckon({});skip(384);cat.retreat();run(456);return clip;}
    if(name=="typing") {run(180);return clip;}
    if(name.rfind("tail:",0)==0) { // tail:0 loose, 1 down, 2 up, 3 wrapped
        cat.setLive(true);skip(60);
        cat.holdTail(TailLife::Carriage(std::clamp(std::atoi(name.c_str()+5),0,3)));
        run(480);return clip;
    }
    if(name=="idle") {skip(60);run(2400);return clip;}
    std::fprintf(stderr,"unknown clip %s\n",name.c_str());
    std::exit(2);
}
// The state of the soft tissue before each frame, so frames can be drawn in any
// order. PAW_FLESH picks low, medium or high.
struct Skin {
    std::optional<Flesh> first,second;
    float ms=0; // CPU time of the frame, measured one at a time
    Flesh* own() {return first?&*first:nullptr;}
    Flesh* other() {return second?&*second:nullptr;}
};
inline std::vector<Skin> soften(const Stage& stage,const Clip& clip) {
    std::vector<Skin> skins(clip.size());
    const char* tier=std::getenv("PAW_FLESH");
    const auto detail=!tier || *tier=='h'?Flesh::Detail::High:*tier=='m'?Flesh::Detail::Medium:Flesh::Detail::Low;
    Skin skin;
    if(detail!=Flesh::Detail::Low && !std::getenv("PAW_RAW")) {
        skin.first.emplace(stage.cat);skin.second.emplace(stage.cat);
        skin.first->detail=skin.second->detail=detail;
    }
    Surface out,other;
    Shadows floor(View(0),{});
    for(size_t i=0;i<clip.size();i++) {
        const auto start=std::chrono::steady_clock::now();
        stage.compose(View(0),clip[i],out,&other,&floor,skin.own(),skin.other());
        skin.ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-start).count();
        skins[i]=skin;
    }
    return skins;
}
} // namespace paw::npr
