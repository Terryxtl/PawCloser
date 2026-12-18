#pragma once
#include "skeleton.hpp"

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
    Vec axis,front;
    Trunk(Skeleton& rig,float ext,float hip,float chest,float sway,float bob,float lean) {
        Pitch turn(ext*pi*.5f);
        axis=turn({0,1,0});
        front=turn({0,0,1});
        for(int i=0;i<=torsoRows;i++){
            auto a=seated[i],b=extended[i];
            float station=spineStation[i];
            float w=a.width+(b.width-a.width)*ext;
            float depth=((a.front-a.back)*(1-ext)+(b.back-b.front)*ext)*.5f;
            Vec base={0,a.along,(a.back+a.front)*.5f};
            Vec low={0,(b.front+b.back)*.5f,b.along};
            Vec center=blend(base,low,ext);
            // The upper spine follows the head, while the pelvis leads the fold.
            float shoulder=ease((station-6)/11.f);
            center.y+=(68-56*shoulder)*ext*(1-ext);
            rows[i]={center,{w,0,0},turn({0,0,depth})};
        }
        // Fold the neutral profile first. The sparse spine carries weight
        // shifts without flattening the waist in the four-legged pose.
        for(int j=0;j<bones::spineCount;j++) {
            int i=bones::spineRows[j];
            float station=spineStation[i];
            float shoulder=ease((station-6)/11.f);
            float lift=hip+(chest-hip)*shoulder;
            rig.joint[j]=rows[i].center+Vec{sway*(station*.1f-1),90*lift+bob*.45f,
                                            lean*(shoulder-.32f)};
        }
        rig.skin(0,bones::spineRows,rows,rows);
    }

    // Sample the posed trunk at the limb vertex's spine coordinate.
    // Fade the separate limb highlight into the coat over the last
    // few units before contact, leaving the lower leg normals intact.
    Vec joinNormal(Vec point,Vec n) const {
        float h=dot(point,axis);
        int i=1;
        while(i<torsoRows && dot(rows[i].center,axis)<h) ++i;
        if(i==1 || i==torsoRows) return n;
        auto& a=rows[i-1];
        auto& b=rows[i];
        float t=(h-dot(a.center,axis))/dot(b.center-a.center,axis);
        Vec d=point-blend(a.center,b.center,t);
        float w=a.x.x+(b.x.x-a.x.x)*t;
        float depth=dot(blend(a.z,b.z,t),front);
        float x=d.x/w,z=dot(d,front)/depth;
        float r=std::sqrt(x*x+z*z);
        float band=std::min(19.f,.55f*std::min(w,depth));
        float distance=std::abs(r-1)*std::min(w,depth);
        if(distance>=band) return n;
        float weight=1-ease(distance/band);
        if(i==2) weight*=ease(t);
        if(i==torsoRows-1) weight*=ease(1-t);
        Vec normal=unit(Vec{x/w,0,0}+front*(z/depth));
        return unit(blend(n,normal,.48f*weight*ease(dot(n,normal)+1)));
    }
};

struct TailBend {
    Ring rows[tailRows+1];
    TailBend(const Posture& pose,Skeleton& rig) {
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
        auto knots=rig.joint+bones::tail;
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
            return bones::curl(t).sample(rig.joint);
        };
        // Parallel transport avoids a twist where the tip turns back.
        Vec axis=unit(Vec{-ext,0,1-ext});
        for(int i=0;i<=tailRows;i++){
            float t=tailStation(float(i)/tailRows);
            Vec tangent=unit(spline(t+.001f)-spline(t-.001f));
            Vec x=unit(cross(tangent,axis));
            axis=cross(x,tangent);
            float r=tailRadius(t);
            rows[i]={spline(t),x*r,axis*r};
        }
    }
};

// The ear root rotates about the head. The second joint flexes the outer
// rim about the already-rotated root, with a soft blend into the cranium.
struct Ears {
    Vec origin[2],mid[2];
    float c[2],s[2],tipC[2],tipS[2];
    static Vec roll(Vec p,Vec pivot,float cosine,float sine) {
        Vec d=p-pivot;
        return pivot+Vec{cosine*d.x-sine*d.y,sine*d.x+cosine*d.y,d.z};
    }
    Ears(const Posture& pose) {
        for(int i=0;i<2;i++) {
            float side=i?1.f:-1.f;
            float a=side*.21f*pose.ears[i];
            c[i]=std::cos(a);s[i]=std::sin(a);
            tipC[i]=std::cos(a*.52f);tipS[i]=std::sin(a*.52f);
            origin[i]={side*46,238,6};
            mid[i]=roll({side*59,270,0},origin[i],c[i],s[i]);
        }
    }
    Vec point(Vec p,int side,int row) const {
        auto weights=bones::pinna(side,row);
        Vec base=roll(p,origin[side],c[side],s[side]);
        Vec tip=roll(base,mid[side],tipC[side],tipS[side]);
        return p*weights.w[0]+base*weights.w[1]+tip*weights.w[2];
    }
};

inline void deform(const Mesh& mesh,const Posture& pose,Surface& out,Skeleton& rig) {
    out.resize(mesh.vertices.size());
    float phase=pose.phase*2*pi;
    float sway=pose.balance+pose.drive*2*std::sin(phase);
    float bob=pose.drive*3*std::cos(2*phase)+1.35f*pose.breath;
    float ext=pose.chest,raise=pose.shoulder;
    Pitch neck(.10f*pose.head-.16f*raise+.016f*bob+pose.nod);
    Vec skull={.55f*sway,229-146*ext+100*raise+22*(ext-pose.head)+bob-54*pose.nod,21+79*ext-3*raise+pose.lean};
    Trunk torso(rig,ext,pose.hip,raise,sway,bob,pose.lean);
    auto front=[&](float side,int i) {
        return Limb(true,pose.paw[i],{side*(30-8*ext)+sway,166-84*ext+94*raise,20+29*ext+.65f*pose.lean},
                   {side*(5-2*raise),0,-3-6*ext+7*raise});
    };
    auto rear=[&](float side,int i) {
        return Limb(false,pose.paw[2+i],{side*(42-21*ext)-sway,
                   112-31*ext+90*pose.hip,-25-53*ext-.32f*pose.lean},
                   {side*4,0,8-12*ext+10*pose.hip});
    };
    Limb arms[]={front(-1,0),front(1,1)},hind[]={rear(-1,0),rear(1,1)};
    static const Limb limbBind[]={Limb::bind(true,-1),Limb::bind(true,1),
                                  Limb::bind(false,-1),Limb::bind(false,1)};
    for(int i=0;i<4;i++) {
        auto& limb=i<2?arms[i]:hind[i-2];
        rig.capture(bones::leg(i),bones::legRows,limb.rows);
        rig.skin(bones::leg(i),bones::legRows,limb.rows,limbBind[i].rows);
        // Spread the loaded toe pads without displacing the contact pole.
        float load=1-ease(clearance(pose,i)/6);
        for(int j=1;j<8;j++) {
            auto& padRow=limb.rows[j];
            float amount=load*std::sin(pi*j/8);
            padRow.width*=1+.07f*amount;
            padRow.depth*=1+.035f*amount;
            padRow.center.y-=.65f*amount*amount;
        }
    }
    TailBend tail(pose,rig);
    Ears ears(pose);
    auto face=[&](Vec p) {
        return skull+neck({.76f*p.x,.75f*(p.y-201),.68f*(p.z-21)});
    };
    rig.joint[bones::head]=skull;
    for(int i=0;i<2;i++){
        rig.joint[bones::ear(i)]=face(ears.origin[i]);
        rig.joint[bones::ear(i)+1]=face(ears.mid[i]);
    }
    for(size_t i=0;i<out.size();++i) {
        auto b=mesh.bindings[i];
        auto& v=mesh.vertices[i];
        Vec p=v.p;
        switch(b.part){
        case Part::Skull:
            if(v.paint==Ear) p=ears.point(p,b.side,b.ring);
            p=face(p);
            break;
        case Part::Torso: p=torso.rows[b.ring].point(v);break;
        case Part::Arm: p=arms[b.side].point(b.ring,v.u,v.v);break;
        case Part::Thigh: p=hind[b.side].point(b.ring,v.u,v.v);break;
        case Part::Curl:{
            const auto& r=tail.rows[b.ring];
            p=r.center+r.x*b.radial+r.z*v.v;
            break;
        }
        }
        out[i]={p,{}};
    }
    // Rebuild smooth normals for the bent sections and nonuniform
    // torso stretch. Reuse the immutable topology and the caller's storage.
    for(size_t j=0;j<mesh.indices.size();j+=3) {
        auto& a=out[mesh.indices[j]];
        auto& b=out[mesh.indices[j+1]];
        auto& c=out[mesh.indices[j+2]];
        addNormals(a,b,c);
    }
    for(size_t i=0;i<out.size();++i) {
        auto& v=out[i];
        auto b=mesh.bindings[i];
        v.n=unit(v.n);
        if((b.part==Part::Arm || b.part==Part::Thigh) && b.ring>wrist+3)
            v.n=torso.joinNormal(v.p,v.n);
    }
}
inline void deform(const Mesh& mesh,const Posture& pose,Surface& out) {
    Skeleton rig;
    deform(mesh,pose,out,rig);
}
} // namespace paw::npr
