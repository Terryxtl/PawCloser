#include "../src/npr/stage.hpp"
#include <cstdio>
#include <cwchar>
#include <set>
#include <stdexcept>

using namespace paw;
using namespace paw::npr;
static void check(bool ok,const char* why) {
    if(!ok) throw std::runtime_error(why);
}
constexpr Standard standards[]={Standard::ANSI,Standard::ISO,Standard::JIS};
constexpr BoardSize sizes[]={BoardSize::Compact,BoardSize::Tenkeyless,BoardSize::Full};
constexpr double dt=1./240;

static void geometry(const Board& b,int expected) {
    check(b.count()==expected && b.count()<Console::litBase,"cap count");
    std::set<int> ids;
    std::set<unsigned> scans;
    struct Box {float x,z,w,d;Key key;};
    std::vector<Box> boxes;
    for(int r=0;r<Board::rowCount;r++) for(int c=0;c<int(b.row(r).size());c++) {
        auto& k=b.cap({r,c});
        check(ids.insert(b.id({r,c})).second && b.id({r,c})>0,"duplicate id");
        check(scans.insert(k.scan).second,"duplicate scan code");
        auto cue=b.find(k.scan&0xff,(k.scan&0x100)!=0);
        check(cue.key.row==r && cue.key.col==c && cue.legend==k.legend && *cue.legend,"cap not found");
        // Every centre stays inside the area checked for the compact deck.
        check(std::abs(k.x-Board::centerX)<=Board::span+.01f && k.z>=Board::nearRow-.01f && k.z<=Board::farRow+.01f,"out of reach");
        check(std::abs(k.x-Board::centerX)+k.w<=79.5f && std::abs(k.z-106)+k.d<=27,"over the edge of the case");
        boxes.push_back({k.x,k.z,k.w,k.d,{r,c}});
        if(k.step) boxes.push_back({k.x+.125f*b.pitch,k.z+.5f*b.depth,.75f*b.pitch,.5f*b.depth,{r,c}});
    }
    for(size_t i=0;i<boxes.size();i++) for(size_t j=0;j<i;j++) {
        auto &p=boxes[i],&q=boxes[j];
        if(p.key.row==q.key.row && p.key.col==q.key.col) continue;
        check(std::abs(p.x-q.x)>p.w+q.w-.01f || std::abs(p.z-q.z)>p.d+q.d-.01f,"overlapping caps");
    }
    check(!b.id({-1,-1}) && !b.id({5,40}),"id of no key");
}

// Strike every cap once. The pad meets it, the legend follows it and no part
// of the paw goes through the deck or the caps around it.
static void contacts(const Board& b) {
    Stage stage(b);
    Surface skin;
    Skeleton rig;
    for(int r=0;r<Board::rowCount;r++) for(int c=0;c<int(b.row(r).size());c++) {
        Workbench cat;
        cat.setBoard(b);
        cat.setLive(true);
        for(int i=0;i<100;i++) cat.advance(dt);
        auto& cap=b.cap({r,c});
        auto cue=b.find(cap.scan&0xff,(cap.scan&0x100)!=0);
        cat.tap(cue);
        const int hand=cap.x>0;
        bool pressed=false;
        for(int i=0;i<=DeskInput::length;i++) {
            auto s=cat.advance(dt);
            auto press=s.bench.press[hand];
            check(s.bench.board==&b && !s.bench.press[1-hand].legend,"wrong paw or board");
            check(press.legend==(i<DeskInput::length?cue.legend:nullptr),"stale or missing legend");
            LegIK leg(s.pose,hand);
            check(!leg.limited,"unreachable key");
            if(press.drop<=2.39f) continue;
            Vec d=leg.sole-(Bench::key(press.key,b)-Vec{0,press.drop,0});
            check(dot(d,d)<1e-6f && press.key.row==r && press.key.col==c,"missed cap");
            if(pressed) continue;
            pressed=true;
            deform(stage.cat,s.pose,skin,rig);
            for(auto& v:skin) {
                auto q=s.root.world(v.p);
                if(std::abs(q.x-Board::centerX)>79 || std::abs(q.z-106)>26) continue;
                bool own=std::abs(q.x-cap.x)<cap.w && std::abs(q.z-cap.z)<cap.d;
                check(q.y>=Bench::keyHeight-(own?press.drop:0)-.001f,"key penetration");
            }
        }
        check(pressed,"no contact");
    }
}

// Anonymous strikes keep to two fixed caps whatever was typed.
static void anonymous(const Board& b) {
    Workbench cat;
    cat.setBoard(b);
    cat.setLive(true);
    std::set<int> landed;
    for(int i=0;i<900;i++) {
        if(i>100 && i<700) cat.tap();
        auto s=cat.advance(dt);
        for(auto p:s.bench.press) {
            check(!p.legend,"anonymous legend");
            if(p.drop>0) landed.insert(b.id(p.key));
        }
        for(int k=0;k<2;k++) check(!LegIK(s.pose,k).limited,"anonymous reach");
    }
    check(landed.size()==2 && !landed.count(0),"anonymous landing");
    // The demonstration uses the same phrase on every keyboard.
    cat.setLive(false);
    std::set<int> phrase;
    for(int i=0;i<1400;i++) for(auto p:cat.advance(dt).bench.press) if(p.drop>0) phrase.insert(b.id(p.key));
    check(phrase.size()>=6 && !phrase.count(0),"demonstration keys");
}

static void names() {
    auto& ansi=Board::compact();
    auto& full=Board::of(Standard::ISO,BoardSize::Full);
    auto& jis=Board::of(Standard::JIS,BoardSize::Tenkeyless);
    KeyNames french;
    french.at[0x10]=L"A";french.at[0x29]=L"²";french.at[0x0f]=L"wrong";
    auto is=[](KeyCue cue,const wchar_t* text) {return cue.legend && !std::wcscmp(cue.legend,text);};
    check(is(full.find(0x10,false,&french),L"A") && is(full.find(0x11,false,&french),L"W"),"layout name");
    check(is(full.find(0x0f,false,&french),L"Tab"),"renamed a function key");
    check(is(ansi.find(0x29,false,&french),L"²") && ansi.find(0x29,false).key.col==0,"shared escape cap");
    check(is(jis.find(0x29,false,&french),L"半/全"),"JIS key above Tab");
    // A full board has real keys where a compact one shares them.
    check(is(ansi.find(0x48,false),L"Num 8") && ansi.find(0x48,false).key.row==0,"embedded pad");
    check(is(full.find(0x48,false),L"Num 8") && full.find(0x48,false).key.col>14,"number pad");
    check(is(full.find(0x3b,false),L"F1") && full.find(0x3b,false).key.row==5,"function row");
    check(!ansi.find(0x48,true).legend && is(jis.find(0x48,true),L"↑"),"arrows");
    // Keys that only other standards have stay anonymous.
    check(full.find(0x56,false).legend && !ansi.find(0x56,false).legend && !full.find(0x7b,false).legend,"foreign key");
    check(is(ansi.find(0x72,false),L"Alt") && is(ansi.find(0x71,false),L"Ctrl"),"Korean modifiers");
    for(auto s:standards) for(auto z:sizes) {
        auto& b=Board::of(s,z);
        for(unsigned scan=0;scan<256;scan++) for(bool e:{false,true}) {
            auto cue=b.find(scan,e);
            check(!cue.legend || b.has(cue.key),"legend without a cap");
        }
        for(unsigned scan:{0x3bu,0x58u,0x47u,0x53u,0x29u}) check(b.find(scan,false).legend!=nullptr,"lost key");
    }
}

// Changing the keyboard drops a waiting or landing strike.
static void swap() {
    Workbench cat;
    cat.setLive(true);
    for(int i=0;i<100;i++) cat.advance(dt);
    cat.tap(Board::compact().find(30,false));
    for(int i=0;i<30;i++) cat.advance(dt);
    auto& next=Board::of(Standard::JIS,BoardSize::Full);
    cat.setBoard(next);
    cat.recover();
    check(&cat.board()==&next,"board lost on recovery");
    for(int i=0;i<200;i++) for(auto p:cat.advance(dt).bench.press) check(!p.legend && p.drop==0,"strike on the old board");
}

int main() {
    constexpr int counts[3][3]={{61,87,104},{62,88,105},{65,91,108}};
    int caps=0;
    for(auto s:standards) for(auto z:sizes) {
        auto& b=Board::of(s,z);
        geometry(b,counts[int(s)][int(z)]);
        contacts(b);
        anonymous(b);
        caps+=b.count();
    }
    names();
    swap();
    std::printf("9 keyboards, %d caps struck\n",caps);
}
