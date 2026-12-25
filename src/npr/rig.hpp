#pragma once
#include "body_proxies.hpp"
#include "breeds.hpp"
#include "fillet.hpp"
#include "head_frame.hpp"
#include "ik.hpp"
#include "muscle.hpp"
#include "posed_limb.hpp"
#include "proxy.hpp"
#include "settle.hpp"
#include "tail_bend.hpp"
#include "trunk.hpp"

namespace paw::npr {
// Bind-space positions remain available for the coat shader. Only the
// deformed positions and normals are streamed to the second vertex slot, with
// the closeness of a seam between two shells.
struct SurfacePoint {Vec p,n;float seam=0;};
using Surface=std::vector<SurfacePoint>;

// Carry every vertex of the trunk, head and limbs. The tail stays in rest
// space until it has something to bend around.
inline void skinParts(const Mesh& mesh,const Posture& pose,const Physique& shape,const HeadFrame& head,const Trunk& torso,
                      const PosedLimb (&limbs)[4],const Ears& ears,const TongueShape& tongue,Surface& out) {
    for(size_t i=0;i<out.size();++i) {
        auto b=mesh.bindings[i];
        auto& v=mesh.vertices[i];
        Vec p=v.p;
        switch(b.part){
        case Part::Skull:
            if(pose.jaw && v.paint==Head)
                p.y-=pose.jaw*24*ease((173-p.y)/22)*ease((p.z-21)/35);
            if(v.paint==Tongue) p=tongue.point(b.ring,b.radial,b.forward);
            p=sculpt(p,v,shape);
            if(v.paint==Ear) p=ears.point(p,b.side,b.ring);
            p=head.point(p);
            break;
        case Part::Torso:
            p=torso.rows[b.ring].point(v);
            p.x+=pose.fluff*.22f*(p.x-torso.rows[b.ring].center.x);
            if(shape.ruff) p=p+unit(p-torso.rows[b.ring].center+Vec{0,0,.01f})*(13*shape.ruff*ruff(b,v));
            break;
        case Part::Arm: p=limbs[b.side].point(b,v);break;
        case Part::Thigh: p=limbs[2+b.side].point(b,v);break;
        case Part::Curl: break;
        }
        out[i]={p,{}};
    }
}
inline void dressTail(const Mesh& mesh,const Posture& pose,const Physique& shape,const TailBend& tail,Surface& out) {
    for(size_t i=0;i<out.size();++i) {
        auto b=mesh.bindings[i];
        if(b.part!=Part::Curl) continue;
        const auto& r=tail.rows[b.ring];
        Vec p=r.center+r.x*b.radial+r.z*mesh.vertices[i].v;
        out[i]={p+(p-r.center)*(.6f*pose.fluff+shape.tail*ease(b.ring/9.f)),{}};
    }
}
// Rebuild smooth normals for the bent sections and nonuniform
// torso stretch. Reuse the immutable topology and the caller's storage.
inline void smoothNormals(const Mesh& mesh,Surface& out) {
    for(size_t j=0;j<mesh.indices.size();j+=3) {
        auto& a=out[mesh.indices[j]];
        auto& b=out[mesh.indices[j+1]];
        auto& c=out[mesh.indices[j+2]];
        addNormals(a,b,c);
    }
}
// A paw hooked over a ledge folds within a single ring above the wrist.
// Light it by its own surface. Averaged with the forearm behind it, the
// normals face away from the viewer and ink the whole fold as an outline.
inline void lightHookedPaws(const Mesh& mesh,const Posture& pose,Surface& out) {
    for(int i=0;i<2;i++) if(const float hang=pose.articulation[i].hang;hang>0) {
        const auto& sheet=mesh.limb[i];
        auto at=[&](int row,int k) {return out[sheet.at(row,k)].p;};
        for(int k=0;k<sheet.sides;k++) {
            const int next=k+1,last=k+sheet.sides-1;
            const Vec around=at(wrist,next)-at(wrist,last)+at(wrist+1,next)-at(wrist+1,last);
            const Vec fold=unit(cross(around,at(wrist+1,k)-at(wrist,k)));
            Vec& low=out[sheet.at(wrist,k)].n;
            Vec& high=out[sheet.at(wrist+1,k)].n;
            low=unit(low);
            low=blend(low,fold,hang*ease(.5f-dot(low,fold)));
            high=blend(unit(high),fold,hang);
        }
    }
}
// Normalize the summed normals and measure how close each seam is.
inline void shadeSeams(const Mesh& mesh,const Fillet& fillet,bool settled,Surface& out) {
    for(size_t i=0;i<out.size();++i) {
        auto& v=out[i];
        auto b=mesh.bindings[i];
        if(settled && b.part==Part::Curl) continue;
        v.n=unit(v.n);
        bool limb=b.part==Part::Arm || b.part==Part::Thigh;
        if((b.part==Part::Torso && b.ring>0 && b.ring<torsoRows) || (limb && b.ring>Fillet::start && b.ring<limbRows))
            v.seam=fillet.shade(i,v.n);
    }
}
// A resting roll changes which surface supports the body. Ground the
// actual silhouette and carry the joint palette through the same motion.
inline void settleOnFloor(const Mesh& mesh,const Posture& pose,const Physique& shape,Vec skull,Surface& out,
                          Skeleton& rig,Proxies& body) {
    Settle rest(pose);
    float low=1e6f,chin=1e6f;
    const auto still=rest.station(skull.z);
    for(size_t i=0;i<out.size();++i) {
        auto& v=out[i];
        auto part=mesh.bindings[i].part;
        if(part==Part::Curl) continue;
        const auto at=part==Part::Skull?still:rest.station(v.p.z);
        v.p=rest.point(v.p,at);v.n=rest.normal(v.n,at);
        // The trunk bears the weight. Limbs underneath flatten on the floor.
        if(part==Part::Torso) low=std::min(low,v.p.y);
        if(part==Part::Skull && mesh.vertices[i].paint!=Whisker) chin=std::min(chin,v.p.y);
    }
    // The skull is wider than the chest. Let the neck carry it clear.
    low+=2.5f*rest.amount();
    rest.floor=low;
    float prop=std::max(0.f,low-chin);
    for(size_t i=0;i<out.size();++i) {
        auto part=mesh.bindings[i].part;
        if(part==Part::Curl) continue;
        auto& y=out[i].p.y;
        y+=(part==Part::Skull?prop:0)-low;
        if(y<0) y=0;
    }
    for(int i=0;i<bones::tail;i++) {
        bool face=i==bones::head || (i>=bones::ear(0) && i<bones::ear(2));
        rig.joint[i]=rest.point(rig.joint[i],face?skull.z:rig.joint[i].z)+Vec{0,face?prop:0,0};
    }
    // The proxies follow the coat onto the floor.
    for(int i=0;i<Proxies::Tail;i++) {
        auto& q=body.part[i];
        const bool face=i==Proxies::Skull || i==Proxies::Muzzle;
        const Vec up{0,face?prop:0,0};
        q.x=rest.normal(q.x,face?skull.z:q.a.z);
        q.a=rest.point(q.a,face?skull.z:q.a.z)+up;
        q.b=rest.point(q.b,face?skull.z:q.b.z)+up;
    }
    dressTail(mesh,pose,shape,TailBend(pose,rig,&body,&rest),out);
    auto isTail=[&](size_t j) {return mesh.bindings[mesh.indices[j]].part==Part::Curl;};
    for(size_t j=0;j<mesh.indices.size();j+=3)
        if(isTail(j)) addNormals(out[mesh.indices[j]],out[mesh.indices[j+1]],out[mesh.indices[j+2]]);
    for(size_t i=0;i<out.size();++i)
        if(mesh.bindings[i].part==Part::Curl) out[i].n=unit(out[i].n);
}

inline void deform(const Mesh& mesh,const Posture& pose,Surface& out,Skeleton& rig,const Physique& shape={},
                   Proxies* contacts=nullptr) {
    out.resize(mesh.vertices.size());
    HeadFrame head(pose);
    const Vec skull=head.origin;
    Trunk torso(rig,pose,head.sway,head.bob,shape);
    PosedLimb limbs[]={{pose,0,rig},{pose,1,rig},{pose,2,rig},{pose,3,rig}};
    bool settled=Settle::active(pose);
    Ears ears(pose);
    TongueShape tongue(pose.tongue,pose.lick,pose.jaw);
    rig.joint[bones::head]=skull;
    for(int i=0;i<2;i++){
        rig.joint[bones::ear(i)]=head.point(ears.origin[i]);
        rig.joint[bones::ear(i)+1]=head.point(ears.mid[i]);
    }
    skinParts(mesh,pose,shape,head,torso,limbs,ears,tongue,out);
    Fillet fillet;
    fillet.solve(mesh,out,torso.tube(.22f*pose.fluff),{limbs[0].root,limbs[1].root,limbs[2].root,limbs[3].root});
    Proxies body;
    body.trunk(torso);
    body.head(head);
    for(int i=0;i<4;i++) body.limb(limbs[i].ik,i);
    if(!settled) dressTail(mesh,pose,shape,TailBend(pose,rig,&body),out);
    smoothNormals(mesh,out);
    lightHookedPaws(mesh,pose,out);
    shadeSeams(mesh,fillet,settled,out);
    if(contacts) *contacts=body;
    if(!settled) return;
    settleOnFloor(mesh,pose,shape,skull,out,rig,body);
    if(contacts) *contacts=body;
}
inline void deform(const Mesh& mesh,const Posture& pose,Surface& out) {
    Skeleton rig;
    deform(mesh,pose,out,rig);
}
} // namespace paw::npr
