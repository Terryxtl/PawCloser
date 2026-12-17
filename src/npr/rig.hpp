#pragma once
#include "motion.hpp"

namespace paw::npr {
// Bind-space positions remain available for the coat shader. Only the
// deformed positions and normals are streamed to the second vertex slot.
struct SurfacePoint {Vec p,n;};
using Surface=std::vector<SurfacePoint>;

struct Pitch {
    float c,s;
    explicit Pitch(float angle):c(std::cos(angle)),s(std::sin(angle)){}
    Vec operator()(Vec p) const {return {p.x,c*p.y-s*p.z,s*p.y+c*p.z};}
};

// Local axes are evaluated once per ring. Both legs and spine keep their
// original vertex order, so paint coordinates never slide across the skin.
struct Ring {
    Vec center,x,z;
    Vec point(const Vertex& v) const {return center+x*v.u+z*v.v;}
};

struct Trunk {
    Ring rows[torsoRows+1];
    Trunk(float ext,float lift,float sway,float bob) {
        Pitch turn(ext*pi*.5f);
        for(int i=0;i<=torsoRows;i++){
            auto a=seated[i],b=extended[i];
            float w=a.width+(b.width-a.width)*ext;
            float depth=((a.front-a.back)*(1-ext)+(b.back-b.front)*ext)*.5f;
            Vec base={0,a.along,(a.back+a.front)*.5f};
            Vec low={0,(b.front+b.back)*.5f,b.along};
            Vec center=blend(base,low,ext);
            // The upper spine follows the head, while the pelvis leads the fold.
            float shoulder=ease((i-6)/11.f);
            center.y+=90*lift+(68-56*shoulder)*ext*(1-ext)+bob*.45f;
            center.x=sway*(i*.1f-1);
            rows[i]={center,{w,0,0},turn({0,0,depth})};
        }
    }
};

struct Leg {
    Vec foot,root,bend;
    Pitch pitch;
    bool fore;
    Leg(Vec paw,Vec joint,Vec curve,bool front)
      :foot(paw+Vec{0,0,-4}),root(joint),bend(curve),
       pitch(std::atan2(root.z-foot.z,root.y-foot.y)),fore(front) {}
    Vec point(const Vertex& v,int row) const {
        float t=float(row)/(fore?14:19);
        float arch=4*t*(1-t);
        Vec center=blend(foot,root,t)+bend*arch;
        if(!fore) center.z-=7*std::sin(2*pi*t)*arch;
        float caps=std::sqrt(std::min({1.f,t*10,(1-t)*3.6f}));
        float muscle=ease((t-.12f)/.68f);
        float width=fore?12+8*muscle:11+13*muscle;
        float depth=fore?13+12*muscle:12+17*muscle;
        return center+pitch({width*v.u*caps,0,depth*v.v*caps});
    }
};

struct TailBend {
    Ring rows[tailRows+1];
    TailBend(float ext,float lift,float phase,float drive,float breath) {
        constexpr Vec low[]={{-5,55,-63},{-15,51,-89},{-33,44,-111},
            {-57,34,-129},{-85,25,-135},{-110,20,-123},{-132,20,-101},
            {-146,25,-80},{-152,34,-59}};
        constexpr Vec high[]={{0,119,-65},{-6,130,-90},{-10,146,-120},
            {-25,173,-141},{-51,200,-147},{-76,222,-140},{-88,238,-126},
            {-81,244,-102},{-64,237,-80}};
        constexpr Vec stalking[]={{0,79,-70},{-7,83,-88},{-17,92,-117},
            {-32,108,-142},{-56,131,-151},{-78,154,-147},{-91,170,-133},
            {-83,175,-109},{-65,171,-84}};
        Vec knots[9];
        for(int i=0;i<9;i++){
            float t=(i-1)/6.f;
            float arc=4*lift*(1-lift);
            Vec raised=blend(low[i],high[i],lift);
            // A separate arch keeps the tail long through the low gait.
            raised=raised+(stalking[i]-blend(low[i],high[i],.5f))*arc;
            knots[i]=blend(tucked[i],raised,ext);
            knots[i].x+=t*t*(drive*7*std::sin(phase-2*t)+breath*4);
            knots[i].y+=t*t*(drive*5*std::cos(phase-3*t)+breath*4);
        }
        // Parallel transport avoids a twist where the tip turns back.
        Vec axis=unit(Vec{-ext,0,1-ext});
        for(int i=0;i<=tailRows;i++){
            float t=float(i)/tailRows;
            Vec tangent=unit(tailPoint(t+.001f,knots)-tailPoint(t-.001f,knots));
            Vec x=unit(cross(tangent,axis));
            axis=cross(x,tangent);
            float r=tailRadius(t);
            rows[i]={tailPoint(t,knots),x*r,axis*r};
        }
    }
};

inline void deform(const Mesh& mesh,const Posture& pose,Surface& out) {
    out.resize(mesh.vertices.size());
    float phase=pose.phase*2*pi;
    float sway=pose.drive*5*std::sin(phase);
    float bob=pose.drive*3*std::cos(2*phase)+1.35f*pose.breath;
    float ext=pose.chest,lift=pose.hip;
    float raise=std::min(lift,ext);
    Pitch neck(.10f*pose.head-.16f*raise+.016f*bob);
    Vec skull={.55f*sway,229-146*ext+100*raise+22*(ext-pose.head)+bob,21+79*ext-3*raise};
    Trunk torso(ext,raise,sway,bob);
    auto front=[&](float side,int i) {
        return Leg(pose.paw[i],{side*(30-14*ext)+sway,166-84*ext+94*raise,20+29*ext},
                   {side*(5-2*raise),-10*ext,-3-13*ext+14*raise},true);
    };
    auto rear=[&](float side,int i) {
        return Leg(pose.paw[2+i],{side*(42-24*ext)-sway,
                   112-31*ext+90*raise,-25-53*ext},
                   {side*4,0,8-15*ext+12*raise},false);
    };
    Leg arms[]={front(-1,0),front(1,1)},hind[]={rear(-1,0),rear(1,1)};
    TailBend tail(pose.tail,lift,phase,pose.drive,pose.breath);
    for(size_t i=0;i<out.size();++i) {
        auto b=mesh.bindings[i];
        auto& v=mesh.vertices[i];
        Vec p=v.p;
        switch(b.part){
        case Part::Skull:
            p=skull+neck({.76f*p.x,.75f*(p.y-201),.68f*(p.z-21)});
            break;
        case Part::Torso: p=torso.rows[b.ring].point(v);break;
        case Part::Arm: p=arms[b.side].point(v,b.ring);break;
        case Part::Thigh: p=hind[b.side].point(v,b.ring);break;
        case Part::ForePaw: p=p+(pose.paw[b.side]-Posture{}.paw[b.side]); break;
        case Part::HindPaw: p=p+(pose.paw[2+b.side]-Posture{}.paw[2+b.side]); break;
        case Part::Curl:{
            const auto& r=tail.rows[b.ring];
            p=r.center+r.x*b.radial+r.z*v.v;
            break;
        }
        }
        out[i]={p,{}};
    }
    // Rebuild area-weighted normals for the bent sections and nonuniform
    // torso stretch. Reuse the immutable topology and the caller's storage.
    for(size_t j=0;j<mesh.indices.size();j+=3) {
        auto& a=out[mesh.indices[j]];
        auto& b=out[mesh.indices[j+1]];
        auto& c=out[mesh.indices[j+2]];
        Vec n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(auto& v:out) v.n=unit(v.n);
}
} // namespace paw::npr
