#pragma once
#include "motion.hpp"
#include <iterator>

namespace paw::npr {
// Ordered from the pelvis outwards. Row numbers are mesh stations, not
// vertex indices. Toe weights additionally depend on the angular sample.
namespace bones {
inline constexpr int spineRows[]={0,2,4,6,8,10,12,14,16,18,20};
// Fore: shoulder cap, shoulder, elbow, forearm, carpus, palm, sole.
// Hind: hip cap, hip, stifle, hock, metatarsophalangeal joint, pad, sole.
inline constexpr int legRows[]={26,21,17,13,wrist,4,0};
inline constexpr int spineCount=int(std::size(spineRows)),legCount=int(std::size(legRows));
inline constexpr int pelvis=4,shoulder=7,head=spineCount;
constexpr int ear(int side){return head+1+side*2;}
constexpr int leg(int foot){return ear(2)+foot*legCount;}
constexpr int toe(int foot,int digit=0){return leg(4)+4*foot+digit;}
inline constexpr int tail=toe(4),count=tail+9;
static_assert(legRows[0]==limbRows && spineRows[spineCount-1]==torsoRows);
constexpr int parent(int id) {
    if(id==pelvis) return -1;
    if(id<head) return id<pelvis?id+1:id-1;
    if(id==head) return head-1;
    if(id<leg(0)) return (id-ear(0))%2?id-1:head;
    if(id<toe(0)) return (id-leg(0))%legCount?id-1:(id<leg(2)?shoulder:pelvis);
    if(id<tail) return leg((id-toe(0))/4)+5;
    // The two end guides extend the first and last tail tangents.
    if(id==tail+1) return pelvis;
    return id==tail?tail+1:id-1;
}
struct Weights {
    int id[4]{};
    float w[4]{};
    Vec sample(const Vec* points) const {
        Vec value{};
        for(int j=0;j<4;j++) if(w[j]) value=value+points[id[j]]*w[j];
        return value;
    }
};
template<size_t N>
constexpr Weights chain(int start,const int (&rows)[N],int row) {
    int i=0;
    while(i+2<int(N) && (rows[i+1]-row)*(rows[1]-rows[0])<0) ++i;
    float t=float(row-rows[i])/(rows[i+1]-rows[i]);
    return {{start+i,start+i+1},{1-t,t}};
}
inline Weights curl(float t) {
    float f=t*6;
    int k=std::clamp(int(f),0,5);
    float a=f-k,b=1-a;
    return {{tail+k,tail+k+1,tail+k+2,tail+k+3},
            {b*b*b/6,(4-6*a*a+3*a*a*a)/6,(4-6*b*b+3*b*b*b)/6,a*a*a/6}};
}
inline Weights pinna(int side,int row) {
    float t=ease((row-3)/8.f),u=ease((row-8)/7.f);
    return {{head,ear(side),ear(side)+1},{1-t,t*(1-u),t*u}};
}
inline Weights limb(int foot,const Binding& b) {
    auto w=chain(leg(foot),legRows,b.ring);
    if(b.ring<=0 || b.ring>=8 || b.forward<=.5f) return w;
    float lane=std::clamp(1.5f+b.radial/.39f,0.f,3.f);
    int j=std::min(2,int(lane));
    float padWeight=ease(1-std::abs(b.ring-4)/4.f);
    float influence=ease((b.forward-.5f)/.28f)*padWeight*padWeight;
    float mix=ease(lane-j);
    w.w[0]*=1-influence;
    w.w[1]*=1-influence;
    w.id[2]=toe(foot,j); w.w[2]=influence*(1-mix);
    w.id[3]=toe(foot,j+1); w.w[3]=influence*mix;
    return w;
}
inline Weights weights(const Binding& b,Paint paint) {
    switch(b.part) {
    case Part::Torso: return chain(0,spineRows,b.ring);
    case Part::Arm: return limb(b.side,b);
    case Part::Thigh: return limb(2+b.side,b);
    case Part::Curl: return curl(tailStation(float(b.ring)/tailRows));
    case Part::Skull: return paint==Ear?pinna(b.side,b.ring):Weights{{head},{1}};
    }
    return {};
}
} // namespace bones

// The contact solver supplies absolute targets. Blend translations relative
// to the bind pose before applying the profile's radial volume correctives.
// Store both tail guides so the spline and its derivative use the same rig.
struct Skeleton {
    Vec joint[bones::count]{};
    template<size_t N,class Rows>
    void capture(int first,const int (&stations)[N],const Rows& rows) {
        for(size_t j=0;j<N;j++) joint[first+j]=rows[stations[j]].center;
    }
    template<size_t N,class Rows>
    void skin(int first,const int (&stations)[N],Rows& rows,const Rows& rest) const {
        // Cache deltas first so the folded spine can be skinned in place.
        Vec offset[N];
        for(size_t j=0;j<N;j++) offset[j]=joint[first+j]-rest[stations[j]].center;
        for(int i=0;i<int(std::size(rows));++i) {
            auto weights=bones::chain(first,stations,i);
            rows[i].center=rest[i].center+offset[weights.id[0]-first]*weights.w[0]
                                         +offset[weights.id[1]-first]*weights.w[1];
        }
    }
};
} // namespace paw::npr
