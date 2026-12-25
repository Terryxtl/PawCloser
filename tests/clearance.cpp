// No limb passes through another part of the cat, judged on the skin that is
// drawn, in every behaviour, gesture, trip and random interruption.
#include "../tools/clips.hpp"
#include "../tools/clearance.hpp"
#include <cstdio>
#include <stdexcept>

using namespace paw::npr;

// Units of the model. A forearm is 26 thick and a paw 30 wide, so two surfaces
// this close to each other's middle look like one limb inside another.
constexpr float through=13;
// Within a second the eye reads this as a seam that stays.
constexpr float seam=10;
struct Pair {
    const char* clip;
    int a,b;  // SolidArmL and SolidLegL stand for either side
    float deepest,lasting;
};
// Contacts that are deeper on purpose, all of them hidden from every side.
constexpr Pair hidden[]={
    {"loaf",SolidArmL,SolidLegL,18,17},    // the elbow is tucked into the haunch
    {"curl",SolidLegL,SolidHead,14,13},    // the chin rests on the hock
    // Asleep the chin lies on the forelegs. Climbing, the upper arm passes the
    // cheek below the rim.
    {"",SolidArmL,SolidHead,15,12},
};
static int kind(int solid) {return solid==SolidArmR?SolidArmL:solid==SolidLegR?SolidLegL:solid;}

int main(int argc,char** argv) {
    const int part=argc>1?std::atoi(argv[1]):0,parts=argc>2?std::atoi(argv[2]):1;
    static const Stage stage;
    const Clearance meter(stage.cat);
    auto names=library();
    for(const char* extra:{"visit@5","chaos:1","chaos:2","chaos:3","long:lickpaw","long:washface","long:groom","long:knead"}) names.push_back(extra);
    constexpr int step=6;  // a tenth of a second
    int measured=0;
    bool failed=false;
    float worst[solidCount][solidCount]{};
    for(size_t n=size_t(part);n<names.size();n+=size_t(parts)) {
        const auto& name=names[n];
        const auto clip=record(name);
        Flesh loose(stage.cat);
        Surface skin;
        Skeleton rig;
        std::vector<Clearance::Table> tables;
        std::vector<bool> curled;
        for(size_t i=0;i<clip.size();i++) {
            auto& s=clip[i];
            stage.dress(s.cat,s.pose,s.root,s.clock,skin,rig,&loose,s.give);
            if(i%step==0) {
                tables.push_back(meter.measure(skin));
                curled.push_back(s.pose.coil>.8f);
            }
        }
        measured+=int(tables.size());
        for(int a=0;a<solidCount;a++) for(int b=0;b<solidCount;b++) {
            // The caps of the limbs belong inside the trunk and the fillet
            // closes that seam.
            if(b==SolidTrunk && a!=SolidTail) continue;
            float deepest=0,lasting=0;
            for(size_t i=0;i<tables.size();i++) {
                deepest=std::max(deepest,tables[i][a][b].depth);
                float sum=0;
                size_t k=0;
                for(;k<60/step && i+k<tables.size();k++) sum+=tables[i+k][a][b].depth;
                if(k==60/step || !i) lasting=std::max(lasting,sum/k);
            }
            auto& w=worst[kind(a)][kind(b)];
            w=std::max(w,deepest);
            // A random clip may curl up as well. Only that pose is excused.
            bool curl=true;
            for(size_t i=0;i<tables.size();i++) curl&=curled[i] || tables[i][a][b].depth<=seam;
            float most=through,mean=seam;
            for(auto& h:hidden) if((!*h.clip || name==h.clip || (curl && h.clip==std::string("curl"))) && kind(a)==h.a && kind(b)==h.b) {most=h.deepest;mean=h.lasting;}
            if(deepest>most || lasting>mean) {
                failed=true;
                std::printf("%s: %s in %s, deepest %.1f, for a second %.1f\n",name.c_str(),solidNames[a],solidNames[b],deepest,lasting);
            } else if(deepest>8) std::printf("%s: %s in %s %.1f / %.1f\n",name.c_str(),solidNames[a],solidNames[b],deepest,lasting);
        }
    }
    std::printf("part %d of %d, %d frames, deepest",part,parts,measured);
    for(int a=0;a<solidCount;a++) for(int b=0;b<solidCount;b++)
        if(worst[a][b]>0) std::printf(" %.*s>%.*s %.1f",a==SolidTail?4:3,solidNames[a],b>=SolidTrunk?5:3,solidNames[b],worst[a][b]);
    std::puts("");
    if(failed) throw std::runtime_error("a limb passes through the body");
}
