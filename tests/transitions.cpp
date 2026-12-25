// From the middle of every behaviour to every other one, by the scheduler and
// by the interruption of a key press. No joint may jump, stretch or leave the
// floor, and the next one has to come.
#include "../src/npr/workbench.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

using namespace paw::npr;
using B=paw::Behavior;
namespace paw {
struct AutonomyTest {
    // One behaviour of each sequence stands for all that begin alike.
    static std::vector<B> openings() {
        std::vector<B> out;
        for(auto& t:Autonomy::trees) if(std::find(out.begin(),out.end(),t.steps[0])==out.end()) out.push_back(t.steps[0]);
        return out;
    }
};
}

static float length(Vec v) {return std::sqrt(dot(v,v));}
struct Joints {
    Vec at[4][3],head;
    explicit Joints(const Scene& s) {
        for(int i=0;i<4;i++) {
            LegIK leg(s.pose,i);
            const Vec local[]={leg.root,leg.bend,leg.sole};
            for(int k=0;k<3;k++) at[i][k]=s.root.world(local[k]);
        }
        head=s.root.world(HeadFrame(s.pose).origin);
    }
};
int main(int argc,char** argv) {
    const int part=argc>1?std::atoi(argv[1]):0,parts=argc>2?std::atoi(argv[2]):1;
    const auto goals=paw::AutonomyTest::openings();
    float fastest[2][4]{};  // hip or shoulder, knee or elbow, sole, head
    int pairs=0;
    for(int from=1+part;from<int(B::Count);from+=parts) {
        Workbench start(unsigned(from)+7);
        start.setLive(true);
        start.configure({true,true,false,1});
        if(!start.rehearse(B(from))) continue;
        int wait=0;
        // A walk is over well before its time limit.
        const float half=B(from)==B::Approach || B(from)==B::Return?.1f:.45f;
        while(!(start.behavior()==B(from) && start.progress()>half) && ++wait<240*60) start.advance(1./240);
        if(wait==240*60) throw std::runtime_error("a behaviour never came");
        for(auto goal:goals) for(bool key:{false,true}) {
            Workbench cat=start;
            if(key) cat.tap();
            Joints last(cat.advance(1./60));
            bool came=false;
            for(int f=0,after=0;f<60*60 && after<30;f++) {
                // Keep asking, so the rest between two sequences is skipped.
                if(!came) cat.rehearse(goal);
                const auto s=cat.advance(1./60);
                came|=cat.behavior()==goal && goal!=B(from);
                after+=came || goal==B(from);
                const Joints now(s);
                // The jumps to the bar and back have their own test.
                if(!cat.aloft() && !s.perched) {
                    for(int i=0;i<4;i++) for(int k=0;k<3;k++) {
                        const float v=length(now.at[i][k]-last.at[i][k]);
                        if(!(v<1000)) throw std::runtime_error("a joint left the desk");
                        fastest[key][k]=std::max(fastest[key][k],v);
                    }
                    fastest[key][3]=std::max(fastest[key][3],length(now.head-last.head));
                }
                last=now;
            }
            if(!came && goal!=B(from)) throw std::runtime_error("the next behaviour never came");
            pairs++;
        }
    }
    // Units per frame at 60 Hz. The shaft of a leg turns fastest in a pounce,
    // and a paw strikes a key at up to 1400 units a second.
    constexpr float most[2][4]={{8,16,20,14},{8,21,26,14}};
    for(int key=0;key<2;key++) {
        auto& v=fastest[key];
        std::printf("%s: root %.1f joint %.1f sole %.1f head %.1f\n",key?"after a key press":"left alone",v[0],v[1],v[2],v[3]);
        for(int k=0;k<4;k++) if(v[k]>most[key][k]) throw std::runtime_error("a joint jumped");
    }
    std::printf("%d transitions\n",pairs);
}
