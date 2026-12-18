#pragma once
#include "motion.hpp"
#include <iterator>

namespace paw::npr {
// Ordered from the pelvis outwards. Row numbers are mesh stations, not
// vertex indices. All vertices on a ring share the same skin weights.
namespace bones {
inline constexpr int spineRows[]={0,2,4,6,8,10,12,14,16,18,20};
inline constexpr int legRows[]={26,21,17,13,10,9,7,0};
inline constexpr int spineCount=int(std::size(spineRows)),legCount=int(std::size(legRows));
inline constexpr int pelvis=4,shoulder=7,head=spineCount;
constexpr int ear(int side){return head+1+side*2;}
constexpr int leg(int foot){return ear(2)+foot*legCount;}
inline constexpr int tail=leg(4),count=tail+9;
static_assert(legRows[0]==limbRows && spineRows[spineCount-1]==torsoRows);
constexpr int parent(int id) {
    if(id==pelvis) return -1;
    if(id<head) return id<pelvis?id+1:id-1;
    if(id==head) return head-1;
    if(id<leg(0)) return (id-ear(0))%2?id-1:head;
    if(id<tail) return (id-leg(0))%legCount?id-1:(id<leg(2)?shoulder:pelvis);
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
inline Weights weights(const Binding& b,Paint paint) {
    switch(b.part) {
    case Part::Torso: return chain(0,spineRows,b.ring);
    case Part::Arm: return chain(leg(b.side),legRows,b.ring);
    case Part::Thigh: return chain(leg(2+b.side),legRows,b.ring);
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
