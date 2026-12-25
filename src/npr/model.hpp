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
inline float ease(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}

// Paint selects a region in the single coat shader. u,v stay attached to
// the surface, including the eye domes, ears and curved tail.
enum Paint { Foreleg, Hindleg, Head, Bib, Ear, Eye, Nose, Whisker, Tail, Tongue, Prop };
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

// Vertex numbers of a closed sweep. The first and last rows are single poles.
struct Sheet {
    uint32_t first=0;
    int sides=0,rows=0;
    uint32_t at(int row,int side) const {
        return row==0?first:first+1+(row-1)*sides+(row==rows?0:side%sides);
    }
};
struct Mesh {
    Sheet trunk,limb[4]; // Fore left/right, hind left/right.
    std::vector<Binding> bindings;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};
// A section travels from the rump to the neck. Seated sections specify
// height, half-width, back and front. When extended they specify depth,
// half-width, back height and belly height above the floor (before lift).
struct Section {float along,width,back,front;};
inline constexpr Section seatedControls[]={
    {6,0,-19,-19},{7,33,-47,8},{11,50,-64,24},{18,60,-74,35},
    {29,67,-80,42},{44,72,-82,45},{60,74,-79,46},{75,75,-74,46},
    {89,74,-68,46},{103,71,-61,46},{116,67,-54,46},{128,62,-47,46},
    {139,60,-41,46},{149,58,-37,46},{159,55,-33,45},{168,51,-29,44},
    {176,46,-24,43},{183,38,-19,41},{189,30,-14,37},{194,20,-6,31},
    {197,0,14,14}
};
inline constexpr Section extendedControls[]={
    {-119,0,54,54},{-117,16,68,39},{-111,30,80,27},{-102,42,89,19},
    {-90,50,95,15},{-76,54,98,14},{-61,54,98,15},{-46,51,97,16},
    {-31,47,94,15},{-16,46,91,11},{0,49,89,8},{16,53,88,5},
    {31,57,88,4},{45,58,90,4},{58,57,94,6},{69,54,100,11},
    {79,48,104,18},{88,40,105,27},{96,31,101,36},{102,19,92,48},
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
inline constexpr Vec tucked[]={{-18,46,-42},{-42,29,-50},{-71,20,-50},
    {-100,20,-43},{-125,31,-34},{-141,54,-27},{-144,83,-21},
    {-135,110,-16},{-118,132,-11}};
inline constexpr int tailRows=42;
// Space the final seven rings by angle around the rounded tip.
inline constexpr float tailCapStart=.88f;
inline float tailStation(float t) {
    constexpr float start=float(tailRows-7)/tailRows;
    if(t<=start) return tailCapStart*t/start;
    return tailCapStart+(1-tailCapStart)*std::sin(.5f*pi*(t-start)/(1-start));
}
inline float tailRadius(float t){
    float cap=std::clamp((t-tailCapStart)/(1-tailCapStart),0.f,1.f);
    return (t<=0||t>=1)?0.f:(12.8f+3.2f*ease((t-.10f)/.62f))*std::sqrt(1-cap*cap);
}
// The sole, toes and wrist share rings with the leg. Keep the pad flat
// in the foot frame, even when the shoulder travels past a planted paw.
// A paw is a round mitten: widest at half its height, rolled under at the floor
// and set off from a slimmer wrist. A wall that widens down to the ground reads
// as a hoof. `toe` is how far the toes stand out at that height.
struct PadSection {float height,offset,width,depth,toe;};
inline constexpr PadSection pad[]={
    {0,0,0,0,0},{.5f,-.5f,12.2f,11.7f,.6f},{2.4f,-.8f,16.8f,16.6f,.9f},{5.8f,-1,19.4f,19.4f,1},
    {9.8f,-1,20,20,1},{13.4f,-1.2f,19.2f,18.5f,.8f},{16.6f,-1.9f,16.6f,15.5f,.38f},
    {19.4f,-3.2f,13.6f,12.6f,.08f},{22.2f,-4.4f,11.7f,11.3f,0},{25.6f,-5,10.9f,11,0}
};
inline constexpr int wrist=int(sizeof(pad)/sizeof(PadSection))-1;
inline constexpr int limbRows=wrist+17;
// Toes lie side by side across the front of the pad, each this wide in `s`. The
// grooves are at 0, one and two widths, the outer ones where the paw turns back.
inline constexpr float toeWidth=.39f,toeDepth=4.2f;
// Angle of a column of the limb. Below the wrist three segments go to each toe,
// so every groove has vertices of its own. The heel makes do with the rest, and
// above the wrist the columns even out.
inline float limbAngle(int column,int sides,int row) {
    const float even=2*pi*column/sides,leg=even-.31f*std::sin(even);
    const float share=1-ease((row-6)/4.f);
    if(share<=0) return leg;
    constexpr int across=6;
    const float edge=std::asin(2*toeWidth);
    const int k=column<=sides/2?column:sides-column;
    const float a=k<=across?std::asin(2*toeWidth*k/across):edge+(pi-edge)*std::pow(float(k-across)/(sides/2-across),1.2f);
    return leg+((column<=sides/2?a:2*pi-a)-leg)*share;
}
struct Limb {
    // The heel adds length behind the centre, without moving the toes. A full
    // section keeps its width towards both ends, like a thigh seen from above.
    // The ends shift sideways with a limb that does not run straight ahead.
    struct Row {Vec center; float width,depth,drop,heel=0,full=0,fore=0,aft=0;};
    Row rows[limbRows+1];
    Limb()=default;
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
            float width=base.width+(fore?12.f:18.f)*muscle;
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
                    fore?Vec{side*38,146,20}:Vec{side*42,97,-25});
    }
    Vec point(int i,float s,float c) const {
        auto k=rows[i];
        // Four rounded toes flow back into a single instep. The grooves cut
        // towards the middle of the pad.
        float groove=0;
        if(i<wrist && c>0) {
            const float lane=std::abs(s)/toeWidth,x=lane-std::floor(lane);
            groove=lane<2?1-2*std::sqrt(std::max(0.f,x*(1-x))):.55f*ease((c-.25f)/.375f);
            if(lane>1) groove=std::max(groove,.10f);
            groove*=toeDepth*pad[i].toe*std::min(1.f,k.depth/19);
        }
        const float cut=1-groove/std::max(1.f,k.depth);
        float front=c<0 || i>wrist+2?1.f:std::max(0,i-wrist+3)/6.f;
        float aside=front*(c<0?k.aft:k.fore)*c*c*(2-std::abs(c));
        return k.center+Vec{k.width*s*cut*std::sqrt(1+front*k.full*c*c)+aside,-k.drop*(1-c),k.depth*c*cut+k.heel*std::min(c,0.f)};
    }
};

// The tongue is a flat strip along an arc. It rests behind the lips, slides out
// over the lower one and then curls down (lick<0) or up (lick>0).
struct TongueShape {
    static constexpr int sides=14,rows=11;
    static constexpr float half=7.2f;
    Vec spine[rows+1],across[rows+1],top[rows+1];
    float width[rows+1];
    explicit TongueShape(float out=0,float lick=0,float jaw=0) {
        float length=16+36*out;
        Vec at{0,158-29*jaw,68+13*out};
        float last=0;
        for(int j=0;j<=rows;j++) {
            // Spend the last rings on the round tip.
            float t=std::sin(.5f*pi*std::pow(float(j)/rows,.85f));
            constexpr int steps=4;
            for(int k=0;k<steps && j;k++) {
                float s=last+(t-last)*(k+.5f)/steps,a=slope(s,out,lick);
                at=at+Vec{0,std::sin(a),std::cos(a)}*(length*(t-last)/steps);
            }
            last=t;
            float a=slope(t,out,lick);
            spine[j]=at;
            across[j]={-1,0,0};
            top[j]={0,std::cos(a),-std::sin(a)};
            float tip=std::max(0.f,(t-.74f)/.26f),root=std::min(1.f,t/.10f);
            width[j]=j==rows?0:half*std::sqrt(std::max(0.f,1-tip*tip))*std::sqrt(root*(2-root))*(.86f+.14f*t);
        }
    }
    static float slope(float t,float out,float lick) {
        float free=std::max(0.f,(t-.42f)/.58f);
        return out*(-.30f+free*(lick<0?1.45f*lick:1.9f*lick));
    }
    Vec point(int row,float s,float c) const {
        // Thin towards the tip, with a groove along the middle of the back.
        float w=width[row],thick=w*(.40f-.14f*row/rows);
        float groove=std::max(0.f,c)*std::exp(-14*s*s)*.34f;
        return spine[row]+across[row]*(w*s)+top[row]*(thick*(c-groove));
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
        const Sheet sheet{uint32_t(mesh.vertices.size()),sides,rows};
        if(binding.part==Part::Torso) mesh.trunk=sheet;
        if(paint==Foreleg || paint==Hindleg) mesh.limb[binding.side+(paint==Hindleg?2:0)]=sheet;
        for(int j=0;j<=rows;++j){
            for(int i=0;i<(j==0||j==rows?1:sides);++i){
                const float a=paint==Foreleg || paint==Hindleg?limbAngle(i,sides,j):2*pi*i/sides;
                float radial=std::sin(a);
                auto s=surface(float(j)/rows,radial,std::cos(a));
                mesh.bindings.push_back({binding.part,binding.side,j,radial,std::cos(a)});
                mesh.vertices.push_back({s.p,{},s.u,s.v,float(paint)});
            }
        }
        for(int j=0;j<rows;++j) for(int i=0;i<sides;++i){
            auto a=sheet.at(j,i),b=sheet.at(j,i+1),c=sheet.at(j+1,i),d=sheet.at(j+1,i+1);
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
            // A kitten is widest below the eyes, with a short round chin.
            width=r*(87+6*ease(jaw/.70f));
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
        float sockets=bulge((std::abs(x)-42)/26,(y-190)/22);
        return (8*bridge+12*pads-5*sockets)*std::max(0.f,c);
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
                float r=std::sqrt(4*t*(1-t))*(1-.59f*t);
                float x=side*(42+30*t+6*t*(1-t));
                float bowl=std::max(0.f,c);
                // Ease the hollow and twist out before the rounded tip.
                float fade=1-t*t*t*t;
                return {{x+47*s*r,205+89*t,
                         10-15*t+r*(34*c-fade*(16*bowl*bowl*bowl+15*s*side))},
                        s*side,c};
            });
            sweep(Eye,32,16,[=](float t,float s,float c)->Sample{
                Vec q=sphere(t,s,c);
                float x=side*42+28.5f*q.x;
                float y=190+28*q.y-side*2*q.x;
                return {{x,y,front(x,y)+8*q.z-1.6f},side*q.x,q.y};
            });
            for(float row:{0.f,1.f}) {
                stroke(Whisker,6,12,{0,0,1},[=](float t)->Vec{
                    return {side*(31+79*t-6*row*t),
                            165-8*row+(43-21*row)*t-(30+4*row)*t*t,
                            76+38*t-27*t*t};
                },[](float t){return 1.05f*(1-.75f*t);});
            }
        }
        const float noseDepth=front(0,171)+.4f;
        sweep(Nose,16,8,[=](float t,float s,float c)->Sample{
            Vec q=sphere(t,s,c);
            return {{6.3f*q.x*(1+.55f*q.y),171+4.3f*q.y,noseDepth+4.6f*q.z},q.x,q.y};
        });
        const TongueShape rest;
        sweep(Tongue,rest.sides,rest.rows,[&](float t,float s,float c)->Sample{
            return {rest.point(int(t*rest.rows+.5f),s,c),t,s};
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
