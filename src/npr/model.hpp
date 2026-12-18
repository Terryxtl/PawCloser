#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <utility>

namespace paw::npr {
// Rig rest space. +Y up, +Z towards the viewer, floor at Y=0.
struct Vec {
    float x,y,z;
    Vec()=default;
    constexpr Vec(float a,float b,float c):x(a),y(b),z(c){}
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(float k) const { return {x*k,y*k,z*k}; }
};
inline float dot(Vec a,Vec b){ return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec cross(Vec a,Vec b){
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline Vec unit(Vec a){return a*(1.f/std::sqrt(dot(a,a)));}
inline constexpr float pi=3.14159265f;

// Paint selects a region in the single coat shader. u,v stay attached to
// the surface, including the eye domes, ears and curved tail.
enum Paint { Foreleg, Hindleg, Head, Bib, Ear, Eye, Nose, Whisker, Tail };
struct Vertex { Vec p,n; float u,v,paint; };
enum class Part { Torso, Thigh, Arm, Curl, Skull };
struct Binding { Part part; int side; int ring=0; float radial=0; };

// Nelson Max weights compensate for uneven spacing on the sweeps. The contribution
// at a corner is the face cross product divided by both squared edge lengths.
template<class Point>
inline void addNormals(Point& a,Point& b,Point& c) {
    Vec ab=b.p-a.p,ac=c.p-a.p,bc=c.p-b.p;
    float x=dot(ab,ab),y=dot(ac,ac),z=dot(bc,bc);
    if(x==0 || y==0 || z==0) return;
    Vec n=cross(ab,ac)*(1.f/(x*y*z));
    a.n=a.n+n*z;
    b.n=b.n+n*y;
    c.n=c.n+n*x;
}

struct Mesh {
    std::vector<Binding> bindings;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};
// A section travels from the rump to the neck. Seated sections specify
// height, half-width, back and front. When extended they specify depth,
// half-width, back height and belly height above the floor (before lift).
struct Section {float along,width,back,front;};
inline constexpr Section seatedControls[]={
    {6,0,-19,-19},{7,32,-43,8},{11,51,-59,24},{19,64,-68,35},
    {32,72,-74,43},{50,76,-76,47},{69,77,-74,49},{86,76,-70,50},
    {103,73,-65,51},{119,69,-60,51},{134,65,-55,50},{148,60,-49,49},
    {161,55,-43,48},{173,51,-38,47},{184,48,-34,46},{195,45,-30,45},
    {204,42,-26,43},{212,37,-21,41},{219,30,-15,37},{224,20,-6,31},
    {227,0,14,14}
};
inline constexpr Section extendedControls[]={
    {-119,0,54,54},{-117,14,68,39},{-111,26,80,27},{-102,36,89,19},
    {-90,43,95,15},{-76,46,98,14},{-61,46,98,15},{-46,43,96,17},
    {-31,40,93,16},{-16,39,90,12},{0,40,88,8},{16,43,87,5},
    {31,46,87,4},{45,48,89,4},{58,48,94,6},{69,46,100,11},
    {79,42,104,18},{88,36,105,27},{96,28,101,36},{102,18,92,48},
    {105,0,72,72}
};
inline constexpr int torsoRows=int(sizeof(seatedControls)/sizeof(Section))-1;
// Resample the same rings more densely around the rump and neck.
// Keep the original spine coordinate for the shoulder and sway controls.
inline constexpr float spineStation[]={
    0,1,1.65f,2.2f,2.7f,3.25f,3.9f,4.7f,5.6f,6.6f,8,
    9.5f,11,13,14.75f,16,17,18,18.65f,19.25f,20
};
static_assert(sizeof(spineStation)/sizeof(float)==torsoRows+1);

// Evaluate both Catmull-Rom profiles at compile time, extending the
// endpoint tangents for samples in the first and last intervals.
constexpr auto resample(const Section (&control)[torsoRows+1]) {
    std::array<Section,torsoRows+1> rings{};
    for(int row=0;row<=torsoRows;row++) {
        int i=int(spineStation[row]);
        float t=spineStation[row]-i;
        if(t==0) {
            rings[row]=control[i];
            continue;
        }
        auto sample=[&](float Section::*field) {
            float b=control[i].*field,c=control[i+1].*field;
            float a=i==0 ? 2*b-c : control[i-1].*field;
            float d=i+1==torsoRows ? 2*c-b : control[i+2].*field;
            return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
        };
        rings[row]={sample(&Section::along),sample(&Section::width),
                    sample(&Section::back),sample(&Section::front)};
    }
    return rings;
}
inline constexpr auto seated=resample(seatedControls);
inline constexpr auto extended=resample(extendedControls);

inline Vec tailPoint(float t,const Vec (&knots)[9]) {
    float f=t*6;
    int k=std::clamp(int(f),0,5);
    float a=f-k;
    auto p=knots[k],q=knots[k+1],r=knots[k+2],s=knots[k+3];
    return q+((r-p)+((p*2-q*5+r*4-s)+(q*3-p-r*3+s)*a)*a)*(.5f*a);
}
inline constexpr Vec tucked[]={{-14,54,-35},{-40,43,-40},{-68,36,-43},
    {-94,36,-40},{-114,48,-34},{-130,68,-26},{-149,78,-17},
    {-166,79,-8},{-183,77,1}};
inline constexpr int tailRows=42;
// Space the final seven rings by angle around the rounded tip.
inline constexpr float tailCapStart=.92f;
inline float tailStation(float t) {
    constexpr float start=float(tailRows-7)/tailRows;
    if(t<=start) return tailCapStart*t/start;
    return tailCapStart+(1-tailCapStart)*std::sin(.5f*pi*(t-start)/(1-start));
}
inline float tailRadius(float t){
    float cap=std::clamp((t-tailCapStart)/(1-tailCapStart),0.f,1.f);
    return (t<=0||t>=1)?0.f:(10.6f+.9f*t)*std::sqrt(1-cap*cap);
}
// The sole, toes and wrist share rings with the leg. Keep the pad flat
// in the foot frame, even when the shoulder travels past a planted paw.
struct PadSection {float height,offset,width,depth;};
inline constexpr PadSection pad[]={
    {0,0,0,0},{.3f,0,9,11},{1.6f,0,12.7f,15},{4,0,14.6f,17},
    {7.5f,0,15.2f,17.8f},{11,-.5f,15,17.3f},{14,-1.4f,14.2f,16.4f},
    {17,-2.8f,13.3f,15.1f},{20,-4,12.6f,13.8f},{24,-5,12.2f,13.1f}
};
inline constexpr int wrist=int(sizeof(pad)/sizeof(PadSection))-1;
inline constexpr int limbRows=wrist+17;
struct Limb {
    struct Row {Vec center; float width,depth,drop;};
    Row rows[limbRows+1];
    Limb(bool fore,Vec paw,Vec root,Vec bend) {
        float scale=fore?1.f:11.f/12;
        Vec sole=paw-Vec{0,12*scale,0};
        // Roll the back of the pad into the forearm on a long reach.
        // Keep the front toes planted while the heel extends backwards.
        float reach=std::clamp((paw.z-root.z)/(root.y-paw.y)-.31f,0.f,1.f);
        for(int i=0;i<=wrist;i++) {
            auto k=pad[i];
            float roll=reach*std::max(0.f,k.height-2)*.63f;
            k.offset-=roll;
            k.depth+=roll*.73f;
            rows[i]={sole+Vec{0,k.height,k.offset}*scale,k.width*scale,k.depth*scale,roll*.55f};
        }
        auto base=rows[wrist];
        Vec span=root-base.center;
        float slope=span.z/span.y;
        for(int i=wrist+1;i<=limbRows;i++) {
            float t=float(i-wrist)/(limbRows-wrist);
            // Ease into the shoulder/hip cap, where the radius falls fastest.
            float tip=std::max(0.f,(t-.68f)/.32f);
            t+=tip*tip*(1-t);
            float arch=4*t*(1-t);
            Vec center=base.center+span*t+bend*arch;
            if(!fore) center.z-=5*std::sin(2*pi*t)*arch;
            float muscle=std::min(1.f,t/(fore?.69f:.61f));
            muscle=muscle*muscle*(3-2*muscle);
            float cap=std::max(0.f,(t-.68f)/.32f);
            float r=std::sqrt(std::max(0.f,1-cap*cap));
            float width=base.width+(fore?9.f:14.f)*muscle;
            float depth=base.depth+((fore?24.f:30.f)-base.depth)*muscle;
            // A slanted leg needs deeper horizontal sections to retain volume.
            depth*=std::sqrt(1+std::min(1.f,slope*slope)*arch*.6f);
            rows[i]={center,width*r,depth*r,base.drop*(1-t)};
        }
        // Round the change in tangent between the planted pad and the
        // moving leg without averaging across the toes or the sole.
        for(int pass=0;pass<2;pass++) {
            Row prev=rows[wrist-3];
            for(int i=wrist-2;i<=wrist+2;i++) {
                auto cur=rows[i],next=rows[i+1];
                rows[i]={(prev.center+cur.center*2+next.center)*.25f,
                         (prev.width+2*cur.width+next.width)*.25f,
                         (prev.depth+2*cur.depth+next.depth)*.25f,
                         (prev.drop+2*cur.drop+next.drop)*.25f};
                prev=cur;
            }
        }
    }
    Vec point(int i,float s,float c) const {
        auto k=rows[i];
        // Three rounded toes flow back into a single instep.
        float toes=i>0 && i<8?std::sin(i*pi/8):0;
        float scallop=std::max(0.f,c)*std::cos(12*s)*toes;
        return k.center+Vec{k.width*s,-k.drop*(1-c),k.depth*c+scallop};
    }
};

class Sculpt {
    Mesh mesh;
    Binding binding{Part::Torso,0};
    void triangle(uint32_t a,uint32_t b,uint32_t c) {
        auto& v=mesh.vertices;
        addNormals(v[a],v[b],v[c]);
        for(auto i:{a,b,c}) mesh.indices.push_back(i);
    }
    // A closed sweep has one vertex per pole, no duplicated seam and
    // shared vertex normals. Each sample returns position and paint coordinates.
    struct Sample {Vec p;float u=0,v=0;};
    template<class Surface>
    void sweep(Paint paint,int sides,int rows,Surface surface) {
        uint32_t first=uint32_t(mesh.vertices.size());
        auto ring=[=](int j,int i)->uint32_t {
            if(j==0) return first;
            return first+1+(j-1)*sides+(j==rows?0:i%sides);
        };
        for(int j=0;j<=rows;++j){
            for(int i=0;i<(j==0||j==rows?1:sides);++i){
                float a=2*pi*i/sides;
                float radial=std::sin(a);
                auto s=surface(float(j)/rows,radial,std::cos(a));
                mesh.bindings.push_back({binding.part,binding.side,j,radial});
                mesh.vertices.push_back({s.p,{},s.u,s.v,float(paint)});
            }
        }
        for(int j=0;j<rows;++j) for(int i=0;i<sides;++i){
            auto a=ring(j,i),b=ring(j,i+1),c=ring(j+1,i),d=ring(j+1,i+1);
            if(j) triangle(a,b,c);
            if(j+1<rows) triangle(b,d,c);
        }
    }
    static Vec sphere(float t,float s,float c) {
        float r=std::sin(pi*t);
        return {r*s,-std::cos(pi*t),r*c};
    }
    // A local frame in the plane normal to the stroke. End sections
    // taper to a point, so a whisker has no open edge in profile.
    template<class Path,class Radius>
    void stroke(Paint paint,int sides,int rows,Vec axis,Path path,Radius width) {
        sweep(paint,sides,rows,[=](float t,float s,float c)->Sample {
            if(paint==Tail) t=tailStation(t);
            Vec tangent=unit(path(t+.001f)-path(t-.001f));
            Vec x=unit(cross(tangent,axis)),z=cross(x,tangent);
            float r=(t<=0||t>=1)?0:width(t);
            return {path(t)+(x*s+z*c)*r,t,c};
        });
    }
    void face() {
        sweep(Head,56,32,[](float t,float s,float c)->Sample {
            Vec q=sphere(t,s,c);
            float cheek=1-.15f*q.y;
            float snout=std::exp(-11*(q.y+.47f)*(q.y+.47f)-13*q.x*q.x);
            return {{91*q.x*cheek,201+75*q.y,21+q.z*(73*cheek+13*snout*std::max(0.f,c))}};
        });
        for(float side:{-1.f,1.f}){
            sweep(Ear,24,16,[=](float t,float s,float c)->Sample{
                // Concentrate rings at the tip and round the abrupt
                // change from the flared base to the taper.
                t=.5f*(1-std::cos(pi*t));
                t+=.55f*t*t*(1-t);
                float flare=t*3.6f;
                constexpr float softness=.3f;
                float blend=std::max(0.f,softness-std::abs(flare-1));
                float base=std::min(flare,1.f)-blend*blend/(4*softness);
                float r=std::sqrt((1-t)*base)*(1-.26f*t);
                float x=side*(42+34*t+8*t*(1-t));
                return {{x+45*s*r,207+95*t,8+34*c*r-4*t},
                        s*side,c};
            });
            // A tilted gold cornea seated in the cheek. Both pupil and
            // highlights use local coordinates, never a camera-facing quad.
            sweep(Eye,32,16,[=](float t,float s,float c)->Sample{
                Vec q=sphere(t,s,c);
                return {{side*38+25*q.x+side*5*q.z,
                         198+24*q.y+side*3*q.x,
                         85-11*side*q.x+q.y+11*q.z},side*q.x,q.y};
            });
            for(float row:{0.f,1.f}) {
                stroke(Whisker,6,12,{0,0,1},[=](float t)->Vec{
                    return {side*(50+62*t-5*row*t),
                            166-7*row+(23-9*row)*t-(17+3*row)*t*t,
                            75+29*t-13*t*t};
                },[](float t){return .83f*(1-.62f*t);});
            }
        }
        sweep(Nose,16,8,[](float t,float s,float c)->Sample{
            Vec q=sphere(t,s,c);
            return {{7.4f*q.x*(1+.45f*q.y),161+5.3f*q.y,96+4*q.z},q.x,q.y};
        });
    }
    void body() {
        sweep(Bib,32,torsoRows,[](float t,float s,float c)->Sample{
            auto k=seated[int(t*torsoRows+.5f)];
            return {{s*k.width,k.along,(k.back+k.front+(k.front-k.back)*c)*.5f},s,c};
        });
        for(float side:{-1.f,1.f}){
            for(bool fore:{false,true}) {
                binding={fore?Part::Arm:Part::Thigh,side>0?1:0};
                Limb leg(fore,fore?Vec{side*21,12,67}:Vec{side*56,11,35},
                         fore?Vec{side*30,166,20}:Vec{side*42,112,-25},
                         fore?Vec{side*5,0,-3}:Vec{side*4,0,8});
                sweep(fore?Foreleg:Hindleg,fore?24:20,limbRows,[&](float t,float s,float c)->Sample{
                    return {leg.point(int(t*limbRows+.5f),s,c),s,c};
                });
            }
        }
        binding.part=Part::Curl;
        stroke(Tail,16,tailRows,{0,0,1},[](float t)->Vec{
            return tailPoint(t,tucked);
        },tailRadius);
    }
public:
    Mesh build() {
        mesh={};
        binding={Part::Torso,0};
        body();
        binding.part=Part::Skull;
        face();
        for(auto& v:mesh.vertices) v.n=unit(v.n);
        return std::move(mesh);
    }
};
} // namespace paw::npr
