#pragma once
#include "skeleton.hpp"
#include "ik.hpp"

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
    Trunk(Skeleton& rig,const Posture& pose,float sway,float bob) {
        float ext=pose.chest;
        // Blend with the stance as the feet come under the trunk. Preserve
        // the spine length and vertical profile when narrowing the ribs.
        float tuck=0;
        for(auto& paw:pose.articulation) tuck+=.25f*paw.tuck;
        float gait=std::max(tuck,pose.drive);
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
            w*=1-gait*(.10f+.04f*shoulder);
            rows[i]={center,{w,0,0},turn({0,0,depth})};
        }
        // Fold the neutral profile first. The sparse spine carries weight
        // shifts without flattening the waist in the four-legged pose.
        for(int j=0;j<bones::spineCount;j++) {
            int i=bones::spineRows[j];
            float station=spineStation[i];
            float shoulder=ease((station-6)/11.f);
            float lift=pose.hip+(pose.shoulder-pose.hip)*shoulder;
            rig.joint[j]=rows[i].center+Vec{sway*(station*.1f-1),90*lift+bob*.45f,
                                            pose.lean*(shoulder-.32f)};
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

// Shape the muscle envelope around solved joints, including their height.
// The sole and toes retain their own frame below the wrist.
struct PosedLimb {
    LegIK ik;
    Limb profile;
    Vec toeDelta[4];
    int foot;
    float travel;

    PosedLimb(const Posture& pose,int i,Skeleton& rig):
        ik(pose,i),profile(i<2,ik.sole+Vec{0,i<2?12.f:11.f,0},ik.cap),foot(i),travel(pose.articulation[i].travel) {
        auto& rows=profile.rows;
        float scale=i<2?1.f:11.f/12;
        float load=1-ease((ik.sole.y-pose.articulation[i].support)/6);
        auto joints=rig.joint+bones::leg(i);
        joints[0]=ik.cap;
        joints[1]=ik.root;
        joints[2]=ik.bend;
        joints[3]=ik.lower;
        joints[4]=ik.wrist;
        joints[5]=ik.sole+ik.frame.rotate({0,7.5f*scale,0});
        joints[6]=ik.sole;

        shapeLeg(i<2);
        // The per-paw tuck changes only in swing, preserving planted toes.
        for(auto& row:rows) row.width*=1-.19f*pose.articulation[i].tuck;
        for(int j=1;j<8;j++) {
            auto& row=rows[j];
            float amount=load*std::sin(pi*j/8);
            row.width*=1+.07f*amount;
            row.depth*=1+.035f*amount;
            row.center.y-=.65f*amount*amount;
        }
        for(int j=0;j<4;j++) {
            float lane=(j-1.5f)*.39f;
            auto control=pose.articulation[i].toe[j];
            float curl=std::clamp(control.curl,-.38f,.55f);
            float spread=std::clamp(control.splay+load*.14f*lane,-.22f,.22f);
            float lever=6*scale;
            Vec tip=profile.point(4,lane,std::sqrt(1-lane*lane))-ik.sole;
            Vec arc{std::sin(spread)*std::cos(curl),-std::sin(curl),std::cos(spread)*std::cos(curl)};
            toeDelta[j]=(arc-Vec{0,0,1})*lever;
            rig.joint[bones::toe(i,j)]=ik.sole+ik.frame.rotate(tip+toeDelta[j]);
        }
    }
    void shapeLeg(bool fore) {
        auto& rows=profile.rows;
        // Interpolate in joint space first. Reserve a little height between
        // sections at deep flexion so that the two sides cannot turn inside out.
        Vec anchors[bones::legCount]{};
        anchors[0]=ik.cap;
        anchors[4]=rows[wrist].center;
        float y0=anchors[4].y;
        float y1=ik.cap.y;
        constexpr int socket=bones::legRows[1],bend=bones::legRows[2],hock=bones::legRows[3];
        anchors[2]=ik.bend;
        if(!fore) {
            // In a sitting cat the stifle is near the front of the thigh.
            float tuck=ease((ik.bend.y-ik.lower.y-28)/32);
            anchors[2].z-=11*tuck;
        }
        anchors[2].y=std::clamp(ik.bend.y,y0+(fore?18.f:21.f),y1-16);
        anchors[1]=blend(ik.root,blend(anchors[0],anchors[2],.5f),.07f);
        anchors[1].y=std::clamp(anchors[1].y,anchors[2].y+8,y1-8);
        anchors[3]=fore?blend(anchors[4],anchors[2],.5f):ik.lower;
        anchors[3].y=std::clamp(anchors[3].y,y0+8,anchors[2].y-6);
        for(int j=wrist+1;j<limbRows;j++) {
            auto& row=rows[j];
            row.center=bones::chain(0,bones::legRows,j).sample(anchors);
            if(j>socket) {
                float cap=float(j-socket)/(limbRows-socket);
                row.center=blend(row.center,ik.cap,.80f*cap);
            }
            if(!fore) {
                row.depth+=2*ease(1-std::abs(j-hock)/3.f);
                float round=ease(float(j-bend)/(limbRows-bend));
                row.width*=1-.19f*round;
                row.depth*=1-.20f*round;
            } else {
                // Let the underside reach the elbow even in a horizontal forearm.
                float t=std::max(0.f,1-float(std::abs(j-bend))/(bend-wrist));
                row.drop+=(.65f*t+.35f*t*t)*std::clamp(anchors[2].y-ik.bend.y,0.f,18.f);
            }
        }
        for(int pass=0;pass<3;pass++) {
            auto prev=rows[wrist-2];
            for(int j=wrist-1;j<limbRows;j++) {
                auto cur=rows[j];
                rows[j].center=(prev.center+cur.center*2+rows[j+1].center)*.25f;
                rows[j].drop=(prev.drop+cur.drop*2+rows[j+1].drop)*.25f;
                prev=cur;
            }
        }
    }
    Vec point(const Binding& b,const Vertex& v) const {
        Vec p=profile.point(b.ring,v.u,v.v);
        constexpr int stop=bones::legRows[3];
        if(b.ring>=stop) return p;
        // A single cap sinks under the pad centre. Support the wider rim
        // on the surrounding deck, leaving the toe controls free to flex.
        if(travel>0 && b.ring>0 && b.ring<4)
            p.y=std::max(p.y,ik.sole.y+travel+.1f*b.ring);
        Vec local=p-ik.sole;
        if(b.ring<8 && b.forward>.5f && b.ring>0) {
            auto w=bones::limb(foot,b);
            for(int j=2;j<4;j++) local=local+toeDelta[w.id[j]-bones::toe(foot)]*w.w[j];
        }
        // Rotate about the sole. Fade the rotation up the forearm/pastern.
        return blend(p,ik.sole+ik.frame.rotate(local),1-ease(float(b.ring-6)/(stop-6)));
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
    Trunk torso(rig,pose,sway,bob);
    PosedLimb limbs[]={{pose,0,rig},{pose,1,rig},{pose,2,rig},{pose,3,rig}};
    TailBend tail(pose,rig);
    Ears ears(pose);
    float yawCos=std::cos(pose.yaw),yawSin=std::sin(pose.yaw);
    auto face=[&](Vec p) {
        Vec q=neck({.76f*p.x,.75f*(p.y-201),.68f*(p.z-21)});
        return skull+Vec{yawCos*q.x+yawSin*q.z,q.y,yawCos*q.z-yawSin*q.x};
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
        case Part::Arm: p=limbs[b.side].point(b,v);break;
        case Part::Thigh: p=limbs[2+b.side].point(b,v);break;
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
