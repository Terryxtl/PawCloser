#pragma once
#include "workbench.hpp"
#include "contact.hpp"
#include "rig.hpp"

namespace paw::npr {
// Rigid props share the cat's depth buffer and immutable index stream.
// The prop vertices store pigment in the rest slot and position in the
// dynamic slot. Only the key caps and mouse translate relative to the desk.
class Stage {
    struct Group {size_t first,last; Key key;};
    Surface props;
    std::vector<Group> groups;
    void face(Vec a,Vec b,Vec c,Vec d,Vec pigment) {
        Vec n=unit(cross(b-a,c-a));
        auto i=uint32_t(batch.vertices.size());
        for(Vec p:{a,b,c,d}) {
            batch.vertices.push_back({pigment,{},0,0,Prop});
            props.push_back({p,n});
        }
        batch.indices.insert(batch.indices.end(),{i,i+1,i+2,i,i+2,i+3});
    }
    // Octagonal footprint with a bevel at the upper edge.
    void block(Vec top,float x,float z,float height,float corner,float bevel,Vec pigment) {
        auto ring=[&](float down,float inset) {
            float w=x-inset,d=z-inset,c=corner-inset*.5f;
            std::array<Vec,8> r={Vec{-w+c,0,d},{w-c,0,d},{w,0,d-c},{w,0,-d+c},
                {w-c,0,-d},{-w+c,0,-d},{-w,0,-d+c},{-w,0,d-c}};
            for(auto& v:r) v=v+top-Vec{0,down,0};
            return r;
        };
        auto base=ring(height,0),rim=ring(bevel,0),cap=ring(0,bevel);
        for(int i=0;i<8;i++) {
            int j=(i+1)%8;
            face(base[i],base[j],rim[j],rim[i],pigment*.82f);
            face(rim[i],rim[j],cap[j],cap[i],pigment*.96f);
        }
        for(int i=1;i<7;i+=2) face(cap[0],cap[i],cap[i+1],cap[i+2],pigment);
    }
public:
    Mesh cat=Sculpt{}.build();
    Mesh batch=cat;
    Stage() {
        Vec cream{1,.94f,.82f},orange{1,.51f,.14f},mocha{.40f,.26f,.21f};
        block({-5,7,106},82,29,7,4,2,{.92f,.74f,.55f});
        block({-5,8,106},79.5f,27,1.2f,2,.4f,mocha);
        for(int r=0;r<5;r++) for(int c=0;c<deck[r].count;c++) {
            Key key{r,c};
            auto start=props.size();
            float w=Bench::pitch*.5f;
            block(Bench::key(key),w*float(deck[r].widths[c])-.48f,w-.48f,6.5f,
                  1.4f,.85f,r==0 && c==0?orange:cream);
            groups.push_back({start,props.size(),key});
        }
        size_t start=props.size();
        Vec m=Bench::mouseRest;
        block(m-Vec{0,14,0},14,22,5,10,1,mocha);
        block(m,15,23,15,11,5.5f,cream);
        block(m+Vec{0,.1f,9},.45f,8,.35f,.24f,.1f,mocha);
        block(m+Vec{0,.2f,13},2.1f,4,2,1.6f,.8f,orange);
        groups.push_back({start,props.size(),{-1,-1}});
        block(Bench::rim,119,16,32,6,2,{.28f,.32f,.39f});
        block(Bench::rim+Vec{0,-4,15},114,1.2f,1.6f,1,.4f,{.70f,.78f,.80f});
        block(Bench::rim+Vec{0,-15,16},4,1,2,.65f,.4f,orange);
    }
    static View camera(float angle,const Scene& s) {
        return View(angle,.30f-.11f*s.depart-.12f*s.close);
    }
    Shadows compose(const View& view,const Scene& s,Surface& out) const {
        deform(cat,s.pose,out);
        // Keep the tail visible in profile. Reserve the close-up for front views.
        float portrait=s.close*ease((view.cosine-.45f)/.55f);
        float zoom=.91f-.09f*s.depart+.39f*portrait;
        Vec focus=s.root.origin+Vec{0,144-13*s.depart,25-25*s.depart+70*portrait};
        auto frame=[&](Vec world){return Vec{0,150,0}+(world-focus)*zoom;};
        for(auto& v:out) {
            v.p=frame(s.root.world(v.p));
            v.n=turn(v.n,s.root.heading);
        }
        size_t offset=out.size();
        out.insert(out.end(),props.begin(),props.end());
        for(auto group:groups) {
            Vec delta=group.key.row<0?s.bench.mouse-Bench::mouseRest:
                      Vec{0,-s.bench.drop(group.key),0};
            for(size_t i=group.first;i<group.last;i++) out[offset+i].p=props[i].p+delta;
        }
        for(size_t i=offset;i<out.size();i++) out[i].p=frame(out[i].p);
        Shadows shadows(view,s.pose);
        for(int i=0;i<5;i++) {
            Vec anchor=i==4?Vec{s.pose.balance,0,s.pose.lean}:LegIK(s.pose,i).sole;
            anchor.y=0;
            Vec q=view.project(frame(s.root.world(anchor)));
            auto& spot=shadows.spot[i];
            spot.x=q.x;spot.y=q.y;spot.radius*=zoom;
        }
        return shadows;
    }
};
} // namespace paw::npr
