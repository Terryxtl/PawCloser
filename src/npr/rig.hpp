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
    Trunk(float ext,float hip,float chest,float sway,float bob,float lean) {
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
            float lift=hip+(chest-hip)*shoulder;
            center.z+=lean*(shoulder-.32f);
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
    explicit TailBend(const Posture& pose) {
        constexpr Vec low[]={{-5,55,-63},{-15,51,-89},{-33,44,-111},
            {-57,34,-129},{-85,25,-135},{-110,20,-123},{-132,20,-101},
            {-146,25,-80},{-152,34,-59}};
        constexpr Vec high[]={{0,119,-65},{-6,130,-90},{-10,146,-120},
            {-25,173,-141},{-51,200,-147},{-76,222,-140},{-88,238,-126},
            {-81,244,-102},{-64,237,-80}};
        constexpr Vec stalking[]={{0,79,-70},{-7,83,-88},{-17,92,-117},
            {-32,108,-142},{-56,131,-151},{-78,154,-147},{-91,170,-133},
            {-83,175,-109},{-65,171,-84}};
        auto guide=[&](int i,float ext,float lift) {
            Vec raised=blend(low[i],high[i],lift);
            raised=raised+(stalking[i]-blend(low[i],high[i],.5f))*(4*lift*(1-lift));
            return blend(tucked[i],raised,ext);
        };
        Vec knots[9];
        float ext=pose.chest;
        knots[1]=guide(1,ext,pose.hip)+Vec{-pose.balance*.4f,0,-.32f*pose.lean};
        for(int i=0;i<6;i++){
            auto j=pose.tail[i];
            float t=(i+1)/6.f;
            Vec d=guide(i+2,j.unfold,j.lift)-guide(i+1,j.unfold,j.lift);
            // Bend in the plane of the curl, then sweep sideways. Integrate
            // directions instead of interpolating the tip in a straight line.
            float angle=j.curl*(.35f+.65f*t);
            float c=std::cos(angle),s=std::sin(angle);
            Vec axis=unit(Vec{j.unfold,0,j.unfold-1});
            d=d*c+cross(axis,d)*s+axis*(dot(axis,d)*(1-c));
            float yaw=j.sweep*(.5f+t);
            c=std::cos(yaw);s=std::sin(yaw);
            d={c*d.x+s*d.z,d.y,c*d.z-s*d.x};
            Vec next=knots[i+1]+unit(d)*(29-4*t);
            // Ease out near the ground and the rim of the turntable.
            if(next.y<29) next.y=16+13*std::exp((next.y-29)/13);
            float r=std::hypot(next.x,next.z);
            if(r>164) {
                float scale=(164+17*(1-std::exp((164-r)/17)))/r;
                next.x*=scale;next.z*=scale;
            }
            knots[i+2]=next;
        }
        knots[0]=knots[1]*2-knots[2];
        knots[8]=knots[7]*2-knots[6];
        // A uniform cubic B-spline rounds even the tightest curl. Linear
        // end extensions keep both the root and tip on the solved joints.
        auto spline=[&](float t) {
            float f=t*6;
            int k=std::clamp(int(f),0,5);
            float a=f-k,b=1-a;
            return (knots[k]*(b*b*b)+knots[k+1]*(4-6*a*a+3*a*a*a)+
                    knots[k+2]*(4-6*b*b+3*b*b*b)+knots[k+3]*(a*a*a))*(1.f/6);
        };
        // Parallel transport avoids a twist where the tip turns back.
        Vec axis=unit(Vec{-ext,0,1-ext});
        for(int i=0;i<=tailRows;i++){
            float t=float(i)/tailRows;
            Vec tangent=unit(spline(t+.001f)-spline(t-.001f));
            Vec x=unit(cross(tangent,axis));
            axis=cross(x,tangent);
            float r=tailRadius(t);
            rows[i]={spline(t),x*r,axis*r};
        }
    }
};

inline void deform(const Mesh& mesh,const Posture& pose,Surface& out) {
    out.resize(mesh.vertices.size());
    float phase=pose.phase*2*pi;
    float sway=pose.balance+pose.drive*2*std::sin(phase);
    float bob=pose.drive*3*std::cos(2*phase)+1.35f*pose.breath;
    float ext=pose.chest,raise=pose.shoulder;
    Pitch neck(.10f*pose.head-.16f*raise+.016f*bob+pose.nod);
    Vec skull={.55f*sway,229-146*ext+100*raise+22*(ext-pose.head)+bob-54*pose.nod,21+79*ext-3*raise+pose.lean};
    Trunk torso(ext,pose.hip,raise,sway,bob,pose.lean);
    auto front=[&](float side,int i) {
        return Leg(pose.paw[i],{side*(30-14*ext)+sway,166-84*ext+94*raise,20+29*ext+.65f*pose.lean},
                   {side*(5-2*raise),-10*ext,-3-13*ext+14*raise},true);
    };
    auto rear=[&](float side,int i) {
        return Leg(pose.paw[2+i],{side*(42-24*ext)-sway,
                   112-31*ext+90*pose.hip,-25-53*ext-.32f*pose.lean},
                   {side*4,0,8-15*ext+12*pose.hip},false);
    };
    Leg arms[]={front(-1,0),front(1,1)},hind[]={rear(-1,0),rear(1,1)};
    TailBend tail(pose);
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
