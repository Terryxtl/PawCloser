#include "../src/text.hpp"
#include "../src/screens.hpp"
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

using namespace paw;
static void check(bool ok,const char* why) {if(!ok) throw std::runtime_error(why);}

static std::wstring holes(const std::wstring& s) {
    std::wstring found;
    for(size_t i=0;i<s.size();i++) if(s[i]==L'%') {
        size_t j=i+1;
        while(j<s.size() && (std::wstring(L"0123456789.").find(s[j])!=std::wstring::npos)) ++j;
        check(j<s.size(),"dangling format");
        found+=s.substr(i,j-i+1)+L"|";
        i=j;
    }
    return found;
}
static bool han(wchar_t c) {return c>=0x4e00 && c<=0x9fff;}

static void lines() {
    const int first=int(Text::StatsSummary),last=int(Text::StatsPresent);
    for(int id=0;id<int(Text::Count);id++) for(int l=1;l<=languageCount;l++) {
        auto language=Language(l);
        std::wstring text=line(Text(id),language),source=line(Text(id),Language::Simplified);
        check(!text.empty() && (Text(id)==Text::StopFirst || (text.front()!=L' ' && text.back()!=L' ')),"empty or padded line");
        // Menus would swallow it and underline the next letter.
        check(text.find(L'&')==text.npos,"menu accelerator");
        // The same arguments are passed whatever the language.
        if((id>=first && id<=last) || Text(id)==Text::DeviceFailed) check(holes(text)==holes(source),"format mismatch");
        if(language>=Language::French || language==Language::English || language==Language::Korean)
            for(wchar_t c:text) check(!han(c),"untranslated line");
    }
    for(int l=1;l<=languageCount;l++) {
        spoken=Language(l);
        auto size=[](Text id) {return std::wstring(tr(id)).size();};
        // Limits of NOTIFYICONDATAW, with the longest prefix. A tip may lose
        // the end of its second half, but never the camera notice.
        check(12+size(Text::CameraOffTitle)<64 && size(Text::CameraOffBody)<256,"balloon too long");
        for(auto id:{Text::TipKeys,Text::TipSync}) check(18+size(Text::TipCamera)+size(Text::TipMusic)+size(id)<128,"tip too long");
        check(size(Text::CameraConsent)<500 && size(Text::ShowKeysConsent)<500,"long question");
    }
    spoken=Language::Simplified;
    struct Case {const wchar_t* tag;Language language;};
    for(auto c:{Case{L"zh-Hans-CN",Language::Simplified},{L"zh-CN",Language::Simplified},{L"zh-TW",Language::Traditional},
                {L"zh-Hant-HK",Language::Traditional},{L"zh-MO",Language::Traditional},{L"en-GB",Language::English},
                {L"ja-JP",Language::Japanese},{L"ko",Language::Korean},{L"fr-CA",Language::French},{L"de-AT",Language::German},
                {L"es-419",Language::Spanish},{L"pt-PT",Language::Portuguese},{L"ru-RU",Language::English},
                {L"fil-PH",Language::English},{L"",Language::English}})
        check(matchLanguage(c.tag)==c.language,"language match");
}

static bool inside(const Area& window,const Area& screen) {
    int x=(window.left+window.right)/2,y=(window.top+window.bottom)/2;
    return x>=screen.left-1 && x<=screen.right+1 && y>=screen.top-1 && y<=screen.bottom+1;
}
static void displays() {
    // A 150% laptop, a 100% monitor on its left and a 200% one above.
    Screen laptop{L"//?/DISPLAY#A",1,{0,0,2560,1600},{0,0,2560,1528},144,true};
    Screen left{L"//?/DISPLAY#B",2,{-1920,200,0,1280},{-1920,200,0,1240},96,false};
    Screen top{L"//?/DISPLAY#C",3,{0,-2160,3840,0},{0,-2160,3840,-80},192,false};
    std::vector<Screen> all{laptop,left,top};
    Perch perch;
    check(perch.valid() && perch.choose(all)==&all[0] && !perch.choose({}),"default display");
    // The first visit keeps the usual gap to the taskbar at every scaling.
    for(auto& s:all) for(int percent=CatScale::least;percent<=CatScale::most;percent+=CatScale::step) {
        auto spot=perch.settle(s,percent);
        check(s.work.right-(spot.right-Perch::spare(spot.width()))==20*s.dpi/96 && s.work.bottom-spot.bottom==12*s.dpi/96,"default corner");
        check(std::abs(spot.width()-3.4*percent*s.dpi/96)<=.5 && std::abs(spot.height()-2.89*percent*s.dpi/96)<=.5,"scaled size");
    }
    // Every display remembers its own spot, to the pixel after a round trip.
    auto at=[&](const Screen& s,int x,int y) {
        int w=Perch::width(100,s.dpi),h=Perch::height(100,s.dpi);
        return Area{x,y,x+w,y+h};
    };
    auto a=at(left,-1500,400),b=at(top,900,-1700);
    perch.keep(all[1],a);
    check(perch.choose(all)==&all[1],"home after a drag");
    perch.keep(all[2],b);
    check(perch.choose(all)==&all[2] && perch.spots.size()==2 && perch.valid(),"second display");
    auto close=[](Area p,Area q) {
        return std::abs(p.left-q.left)<=1 && std::abs(p.top-q.top)<=1 && p.width()==q.width() && p.height()==q.height();
    };
    check(close(perch.settle(all[1],100),a) && close(perch.settle(all[2],100),b),"spot moved");
    // Settling and saving again must not creep across the screen.
    auto spot=perch.settle(all[1],100);
    for(int i=0;i<200;i++) {perch.keep(all[1],spot);spot=perch.settle(all[1],100);}
    check(close(spot,a),"creep");
    perch.keep(all[2],b);
    // Unplug it: wait on the primary display without giving up the home.
    std::vector<Screen> two{laptop,left};
    check(perch.choose(two)==&two[0] && perch.home==top.id,"unplugged");
    check(perch.choose(all)==&all[2] && close(perch.settle(*perch.choose(all),100),b),"replugged");
    // New resolution and scaling keep the cat on screen at the same place.
    Screen small=top;
    small.full={0,-1080,1920,0};small.work={0,-1080,1920,-40};small.dpi=96;
    auto moved=perch.settle(small,100);
    check(inside(moved,small.full) && std::abs(moved.right*2-b.right)<=2 && std::abs(moved.bottom*2-b.bottom)<=2,"resolution change");
    // A window left mostly outside still shows half of itself.
    for(auto lost:{Area{-9000,-9000,-8600,-8660},Area{9000,9000,9400,9340}}) for(auto& s:all) {
        Perch p;
        p.keep(s,lost);
        check(p.valid(),"range of a spot");
        for(int percent:{CatScale::least,CatScale::most}) check(inside(p.settle(s,percent),s.full),"lost window");
    }
    // Pushed against the right edge, the desk touches it at every size.
    for(auto& s:all) {
        Perch p;
        p.keep(s,at(s,s.full.right-60,s.full.top+300));
        for(int percent=CatScale::least;percent<=CatScale::most;percent+=CatScale::step) {
            auto spot=p.settle(s,percent);
            check(spot.right-Perch::spare(spot.width())==s.full.right,"gap at the edge");
            // Seated it stays there. Lying down, the whole cat stays in sight.
            check(Lean::need(spot,320,s.full.right)<=1,"seated cat leans in");
            Lean lean;
            int need=Lean::need(spot,400,s.full.right),last=0,frames=0;
            while(lean.follow(need,1./60)) {
                check(lean.pixels()>=last && lean.pixels()<=need && ++frames<120,"unsteady lean");
                last=lean.pixels();
            }
            check(need>0 && lean.pixels()==need && spot.left-need+390*spot.width()/400<=s.full.right+1,"lying cat cut off");
            for(frames=0;lean.follow(-50,1./60);) check(++frames<120,"lean without end");
            check(!lean.pixels(),"did not come back");
        }
    }
    check(Perch::under(all,-5,300)==&all[1] && Perch::under(all,10,-1)==&all[2] && Perch::under(all,-5000,-5000)==&all[2] && Perch::under(all,-5000,600)==&all[1],"nearest display");
    for(int i=0;i<12;i++) {
        auto s=left;
        s.id=L"panel "+std::to_wstring(i);
        perch.keep(s,a);
    }
    check(perch.spots.size()==Perch::maxSpots && perch.valid() && perch.spots.front().screen==L"panel 4","forgotten displays");
    perch.forget(L"panel 5");
    check(perch.spots.size()==Perch::maxSpots-1,"reset");
    Perch bad;
    bad.home=L"a\"b";
    check(!bad.valid(),"unsafe name");
    bad.home.clear();bad.spots={{L"x",0,0},{L"x",1,1}};
    check(!bad.valid(),"duplicate display");
    bad.spots={{L"x",-1,0}};
    check(!bad.valid(),"negative spot");
}
// Cross a scaling boundary in both directions with the same grip.
static void grip() {
    for(int x:{0,37,200,399}) for(int y:{0,170,339}) {
        Area window{-300,500,100,840};
        int px=window.left+x,py=window.top+y;
        auto big=regrip(window,px,py,600,510);
        check(big.width()==600 && big.height()==510 && px>=big.left && px<big.right && py>=big.top && py<big.bottom,"lost grip");
        auto back=regrip(big,px,py,400,340);
        check(std::abs(back.left-window.left)<=1 && std::abs(back.top-window.top)<=1,"grip drifts");
    }
}
int main() {
    lines();
    displays();
    grip();
    std::printf("%d lines in %d languages, 3 displays\n",int(Text::Count),languageCount);
}
