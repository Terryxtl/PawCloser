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
enum class Part { Torso, Thigh, Shin, HindPaw, Arm, ForePaw, Curl, Skull };
struct Binding { Part part; int side; };
struct Mesh {
    std::vector<Binding> bindings;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};
inline Vec tailPoint(float t) {
    // Catmull-Rom through the rump, floor arc, lifted curl and tip.
    constexpr Vec knots[]={{0,42,-38},{-32,26,-50},{-77,19,-55},
        {-122,29,-43},{-148,62,-22},{-145,99,-4},
        {-118,114,12},{-93,110,27},{-73,99,41}};
    float f=t*6;
    int k=std::clamp(int(f),0,5);
    float a=f-k;
    auto p=knots[k],q=knots[k+1],r=knots[k+2],s=knots[k+3];
    return q+((r-p)+((p*2-q*5+r*4-s)+(q*3-p-r*3+s)*a)*a)*(.5f*a);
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
                auto s=surface(float(j)/rows,std::sin(a),std::cos(a));
                mesh.bindings.push_back(binding);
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
                return {{side*40+22*q.x+side*5*q.z,
                         188+22*q.y+side*3*q.x,
                         82-10*side*q.x+2*q.y+10*q.z},side*q.x,q.y};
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
        sweep(Bib,32,20,[](float t,float s,float c)->Sample{
            Vec q=sphere(t,s,c);
            float r=1-.31f*q.y;
            return {{78*r*q.x,91+91*q.y,-10+66*r*q.z}};
        });
        for(float side:{-1.f,1.f}){
            binding={Part::Thigh,side>0?1:0};
            oval(Fur,{side*61,49,-4},{44,49,49},20,12,-side*10);
            binding.part=Part::Shin;
            oval(Fur,{side*70,36,8},{18,30,17},12,9);
            binding.part=Part::HindPaw;
            oval(Cream,{side*82,17,39},{21,17,28},16,10);
            binding.part=Part::Arm;
            // The sitting forelegs converge towards the two weight-bearing paws.
            sweep(Fur,20,14,[=](float t,float s,float c)->Sample{
                Vec q=sphere(t,s,c);
                return {{side*(35+14*q.y+8*(1-q.y*q.y))+q.x*23,
                         79+66*q.y,51-21*q.y+q.z*23}};
            });
            binding.part=Part::ForePaw;
            oval(Cream,{side*34,18,82},{22,18,24},22,12);
            for(int i=-1;i<=1;++i)
                oval(Cream,{side*34+11*i,13,94.f-2*std::abs(i)},
                     {10,13,12.5f},12,8);
        }
        binding.part=Part::Curl;
        stroke(Tail,16,42,{0,0,1},[](float t)->Vec{
            return tailPoint(t);
        },[](float t){
            float cap=std::clamp((t-.90f)/.10f,0.f,1.f);
            return (15+3*t)*std::sqrt(1-cap*cap);
        });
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
