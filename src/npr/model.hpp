#pragma once
#include <algorithm>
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
enum Paint { Fur, Head, Bib, Ear, Eye, Cream, Nose, Whisker, Tail };
struct Vertex { Vec p,n; float u,v,paint; };
enum class Part { Torso, Thigh, HindPaw, Arm, ForePaw, Curl, Skull };
struct Binding { Part part; int side; int ring=0; float radial=0; };
struct Mesh {
    std::vector<Binding> bindings;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};
// A section travels from the rump to the neck. Seated sections specify
// height, half-width, back and front. When extended they specify depth,
// half-width, back height and belly height above the floor (before lift).
struct Section {float along,width,back,front;};
inline constexpr Section seated[]={
    {6,0,-19,-19},{7,32,-43,8},{11,51,-59,24},{19,64,-68,35},
    {32,72,-74,43},{50,76,-76,47},{69,77,-74,49},{86,76,-70,50},
    {103,73,-65,51},{119,69,-60,51},{134,65,-55,50},{148,60,-49,49},
    {161,55,-43,48},{173,51,-38,47},{184,48,-34,46},{195,45,-30,45},
    {204,42,-26,43},{212,37,-21,41},{219,30,-15,37},{224,20,-6,31},
    {227,0,14,14}
};
inline constexpr Section extended[]={
    {-119,0,54,54},{-117,14,68,39},{-111,26,80,27},{-102,36,89,19},
    {-90,43,95,15},{-76,46,98,14},{-61,46,98,15},{-46,43,96,17},
    {-31,40,93,16},{-16,39,90,12},{0,40,88,8},{16,43,87,5},
    {31,46,87,4},{45,48,89,4},{58,48,94,6},{69,46,100,11},
    {79,42,104,18},{88,36,105,27},{96,28,101,36},{102,18,92,48},
    {105,0,72,72}
};
inline constexpr int torsoRows=int(sizeof(seated)/sizeof(Section))-1;
static_assert(sizeof(extended)==sizeof(seated));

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
inline float tailRadius(float t){
    float cap=std::clamp((t-.92f)/.08f,0.f,1.f);
    return (t<=0||t>=1)?0.f:(10.6f+.9f*t)*std::sqrt(1-cap*cap);
}
class Sculpt {
    Mesh mesh;
    Binding binding{Part::Torso,0};
    void triangle(uint32_t a,uint32_t b,uint32_t c) {
        auto& v=mesh.vertices;
        Vec n=cross(v[b].p-v[a].p,v[c].p-v[a].p);
        for(auto i:{a,b,c}) {
            mesh.indices.push_back(i);
            v[i].n=v[i].n+n;
        }
    }
    // A closed sweep has one vertex per pole, no duplicated seam and
    // area-weighted normals. Each sample returns position and paint coordinates.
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
    void oval(Paint paint,Vec center,Vec size,int sides,int rows,float lean=0) {
        sweep(paint,sides,rows,[=](float t,float s,float c)->Sample {
            auto q=sphere(t,s,c);
            return {center+Vec{size.x*q.x+lean*q.y,size.y*q.y,size.z*q.z}};
        });
    }
    // A local frame in the plane normal to the stroke. End sections
    // taper to a point, so a whisker has no open edge in profile.
    template<class Path,class Radius>
    void stroke(Paint paint,int sides,int rows,Vec axis,Path path,Radius width) {
        sweep(paint,sides,rows,[=](float t,float s,float c)->Sample {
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
                float r=std::sqrt(1-t)*(1-.26f*t)*std::sqrt(std::min(t*3.6f,1.f));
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
            binding={Part::Thigh,side>0?1:0};
            // A single continuous contour from the heel through the hock
            // and folded knee to the hip. Radial coordinates survive posing.
            sweep(Fur,16,19,[=](float t,float s,float c)->Sample{
                float r=std::sin(t*pi);
                return {{side*(57-15*t)+22*s*r,9+94*t,29-57*t+30*c*r},s,c};
            });
            binding.part=Part::HindPaw;
            oval(Cream,{side*56,11,35},{14,11,18},16,10);
            binding.part=Part::Arm;
            sweep(Fur,20,14,[=](float t,float s,float c)->Sample{
                float r=std::sin(t*pi);
                return {{side*(21+11*t)+s*19*r,9+148*t,67-48*t+21*c*r},s,c};
            });
            binding.part=Part::ForePaw;
            oval(Cream,{side*21,12,67},{15,12,17},22,12);
            for(int i=-1;i<=1;++i)
                oval(Cream,{side*21+7*i,9,75.f-1.5f*std::abs(i)},
                     {7,9,9},12,8);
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
