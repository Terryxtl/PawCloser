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
enum Paint { Foreleg, Hindleg, Head, Bib, Ear, Eye, Nose, Whisker, Tail, Prop };
struct Vertex { Vec p,n; float u,v,paint; };
enum class Part { Torso, Thigh, Arm, Curl, Skull };
struct Binding { Part part; int side; int ring=0; float radial=0,forward=0; };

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
    Limb(bool fore,Vec paw,Vec root) {
        float scale=fore?1.f:11.f/12;
        Vec sole=paw-Vec{0,12*scale,0};
        // Roll the back of the pad into the forearm on a long reach.
        // Keep the front toes planted while the heel extends backwards.
        float reach=std::clamp((paw.z-root.z)/(root.y-paw.y)-.31f,0.f,1.f);
        for(int i=0;i<=wrist;i++) {
            auto k=pad[i];
            float roll=reach*std::max(0.f,k.height-8)*.86f;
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
            Vec center=base.center+span*t;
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
    static Limb bind(bool fore,float side) {
        return Limb(fore,fore?Vec{side*21,12,67}:Vec{side*56,11,35},
                    fore?Vec{side*30,166,20}:Vec{side*42,112,-25});
    }
    Vec point(int i,float s,float c) const {
        auto k=rows[i];
        // Four rounded toes flow back into a single instep.
        float toes=i>0 && i<8?std::sin(i*pi/8):0;
        float scallop=std::max(0.f,c)*(-.72f*std::cos(16*s))*toes;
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
                // Spend more of the fixed ring budget across the four toes.
                if(paint==Foreleg || paint==Hindleg) a-=.31f*std::sin(a);
                float radial=std::sin(a);
                auto s=surface(float(j)/rows,radial,std::cos(a));
                mesh.bindings.push_back({binding.part,binding.side,j,radial,std::cos(a)});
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
    // Horizontal skull sections. Keep the crown broad, round out the cheeks
    // below the eyes and bring the narrower chin forward under the muzzle.
    struct SkullSection {
        float width,depth,center;
        explicit SkullSection(float y) {
            float h=(y-201)/75;
            float r=std::sqrt(std::max(0.f,1-h*h));
            float jaw=std::max(0.f,-h);
            float cheek=std::exp(-10*(h+.23f)*(h+.23f));
            width=r*(86+4*cheek+7*h*h-6*jaw*jaw);
            depth=r*(77-8*jaw);
            center=21+26*jaw*jaw;
        }
    };
    // Share the front profile with the corneas so their rims follow the
    // curvature of the skull, including the outer corners in three-quarter view.
    static float relief(float x,float y,float c) {
        auto bulge=[](float a,float b){return std::exp(-a*a-b*b);};
        float bridge=bulge(x/15,(y-173)/19);
        float pads=bulge((x-11)/14,(y-161)/15)+bulge((x+11)/14,(y-161)/15);
        float sockets=bulge((std::abs(x)-37)/24,(y-201)/20);
        return (11*bridge+13*pads-5*sockets)*std::max(0.f,c);
    }
    static float front(float x,float y) {
        SkullSection k(y);
        float s=x/k.width;
        float c=std::sqrt(std::max(0.f,1-s*s));
        return k.center+k.depth*c+relief(x,y,c);
    }
    void face() {
        sweep(Head,56,32,[](float t,float s,float c)->Sample {
            float y=201-75*std::cos(pi*t);
            SkullSection k(y);
            float x=k.width*s;
            // Lift the chin smoothly below the mouth, leaving the muzzle in place.
            float chin=std::max(0.f,(159-y)/33);
            float lift=8*chin*chin*(2.2f-1.2f*chin);
            return {{x,y+lift,k.center+k.depth*c+relief(x,y,c)}};
        });
        for(float side:{-1.f,1.f}){
            binding.side=side>0?1:0;
            sweep(Ear,24,16,[=](float t,float s,float c)->Sample{
                // A swept outer rim around a shallow, forward-facing ear bowl.
                t=.5f*(1-std::cos(pi*t));
                t+=.55f*t*t*(1-t);
                float r=std::sqrt(4*t*(1-t))*(1-.64f*t);
                float x=side*(39+30*t+6*t*(1-t));
                float bowl=std::max(0.f,c);
                // Ease the hollow and twist out before the rounded tip.
                float fade=1-t*t*t*t;
                return {{x+49*s*r,205+97*t,
                         10-15*t+r*(34*c-fade*(16*bowl*bowl*bowl+15*s*side))},
                        s*side,c};
            });
            sweep(Eye,32,16,[=](float t,float s,float c)->Sample{
                Vec q=sphere(t,s,c);
                float x=side*37+25*q.x;
                float y=201+23*q.y+side*3*q.x;
                return {{x,y,front(x,y)+8*q.z-1.6f},side*q.x,q.y};
            });
            for(float row:{0.f,1.f}) {
                stroke(Whisker,6,12,{0,0,1},[=](float t)->Vec{
                    return {side*(31+84*t-6*row*t),
                            165-8*row+(43-21*row)*t-(30+4*row)*t*t,
                            76+50*t-27*t*t};
                },[](float t){return 1.05f*(1-.75f*t);});
            }
        }
        const float noseDepth=front(0,173)+.4f;
        sweep(Nose,16,8,[=](float t,float s,float c)->Sample{
            Vec q=sphere(t,s,c);
            return {{7.4f*q.x*(1+.62f*q.y),173+5*q.y,noseDepth+4.6f*q.z},q.x,q.y};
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
                auto leg=Limb::bind(fore,side);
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
