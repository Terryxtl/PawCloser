#pragma once
#include "fillet.hpp"
#include "ik.hpp"
#include "muscle.hpp"
#include "skeleton.hpp"

namespace paw::npr {
// Shape the muscle envelope around solved joints, including their height.
// The sole and toes retain their own frame below the wrist.
struct PosedLimb {
    LegIK ik;
    float raised;
    Limb profile,sleeve{};
    Root root;
    Vec toeDelta[4];
    int foot;
    float travel;
    Ring arm[limbRows-wrist];
    // The paw frame of the skin, and how far each section turns with it.
    PawFrame pad;
    float turn[bones::legRows[3]+1];

    PosedLimb(const Posture& pose,int i,Skeleton& rig):
        // A grooming arm folds in front of the face and needs its slimmer sections longer.
        ik(pose,i),raised(ease(std::max(pose.articulation[i].presentPad,pose.articulation[i].hang)/(.05f+.40f*pose.articulation[i].groom))),
        // Start from a vertical profile. The muscles and the paw frame bend it.
        profile(i<2,ik.sole+Vec{0,i<2?12.f:11.f,0},ik.sole+Vec{0,160,0}),
        foot(i),travel(pose.articulation[i].travel) {
        auto& rows=profile.rows;
        float scale=i<2?1.f:11.f/12;
        float load=1-ease((ik.sole.y-pose.articulation[i].support)/6);
        auto joints=rig.joint+bones::leg(i);
        placeJoints(joints,scale);
        levelPad(load);
        if(raised>0) sleeve=profile;
        if(i>=2) shapeHind();
        else shapeArm();
        // The per-paw tuck changes only in swing, preserving planted toes.
        for(int j=0;j<=limbRows;j++)
            rows[j].width*=1-.10f*pose.articulation[i].tuck*(1-ease(float(j-wrist)/4));
        if(raised>0) {
            widenRaised();
            raisedArm(joints);
        }
        pressPad(load);
        placeToes(pose.articulation[i],load,scale,rig);
    }
    // The floor rig uses horizontal sections and requires the wrist below
    // the elbow. Sweep the lifted sleeve along the solved bones instead.
    void raisedArm(const Vec* joints) {
        Vec centers[limbRows+1];
        for(int j=wrist;j<=limbRows;j++)
            centers[j]=bones::chain(0,bones::legRows,j).sample(joints);
        // Leave the paw along its own axis. A sharp bend at the wrist would
        // turn the first rings of the sleeve inside out.
        constexpr int span=4;
        Vec end=centers[wrist+span],arc=end-centers[wrist];
        Vec corner=centers[wrist]+ik.frame.y*(.46f*std::sqrt(dot(arc,arc)));
        for(int j=1;j<span;j++) {
            float t=float(j)/span;
            centers[wrist+j]=blend(blend(centers[wrist],corner,t),blend(corner,end,t),t);
        }
        for(int pass=0;pass<6;pass++) {
            Vec prev=centers[wrist];
            for(int j=wrist+1;j<limbRows;j++) {
                Vec cur=centers[j];
                centers[j]=(prev+cur*2+centers[j+1])*.25f;
                prev=cur;
            }
        }
        Vec right=ik.frame.x;
        for(int j=wrist+1;j<=limbRows;j++) {
            auto& row=sleeve.rows[j];
            Vec tangent=unit(centers[std::min(j+1,limbRows)]-centers[j-1]);
            Vec front=unit(cross(right,tangent));
            right=cross(tangent,front);
            arm[j-wrist-1]={centers[j],right*row.width,front*row.depth};
        }
    }
    // Shoulder, triceps, forearm and elbow.
    void shapeArm() {
        const Vec palm=ik.wrist;
        const Vec half=blend(ik.bend,ik.wrist,.45f);
        const Muscle muscles[]={
            {ik.root,ik.bend,23.5f,14,.86f},
            {ik.root+Vec{0,-8,-8},ik.bend,16,12.5f,.80f},
            {ik.bend,half,14,12.8f,.86f},
            {half,palm,12.8f,11,.86f},
            {palm,ik.sole+ik.frame.rotate({0,9,-2}),11,10.6f,.86f},
        };
        root={{muscles[0],muscles[1]},{muscles[2],muscles[3]}};
        if(raised<1) wrap(muscles,std::max(ik.root.y+23.5f,ik.bend.y+14.5f),ik.bend.y);
    }
    // Thigh, hamstring, calf, instep and heel. A folded thigh shortens and
    // swells, and the hamstring settles on the floor to form the haunch.
    void shapeHind() {
        const Vec toe=ik.wrist;
        const Vec aft=unit(Vec{ik.lower.x-ik.wrist.x,0,ik.lower.z-ik.wrist.z-.01f});
        const Vec chord=ik.lower-ik.root,calf=blend(ik.bend,ik.lower,.52f);
        const float fold=ease((92-std::sqrt(dot(chord,chord)))/44),thigh=25*(1+.26f*fold),knee=18.5f*(1+.12f*fold);
        const Muscle muscles[]={
            {ik.root,ik.bend,thigh,knee,.84f},
            {ik.root+Vec{0,-5-19*fold,-12+3*fold},blend(ik.bend,ik.lower,.34f+.16f*fold),18+9*fold,11.5f+5*fold,.80f},
            {ik.bend,calf,17,12.5f,.80f},
            {calf,ik.lower,12.5f,8.8f,.84f},
            {ik.lower,toe,8.8f,10,.88f},
            {toe,ik.sole+ik.frame.rotate({0,9,-1}),10,10,.88f},
            {ik.lower,ik.lower+aft*6+Vec{0,3,0},9.4f,7,.8f},
        };
        root={{muscles[0],muscles[1]},{muscles[3],muscles[4]}};
        wrap(muscles,std::max(ik.root.y+thigh,ik.bend.y+knee),0);
    }
    // Fit the level sections above the pad to the muscles. The pad itself only
    // grows backwards, along a heel or a forearm which rests on the floor.
    template<size_t N>
    void wrap(const Muscle (&muscles)[N],float top,float middle) {
        fitPad(muscles);
        roundHeel();
        const float y1=buildShaft(muscles,top,middle);
        blendAnkle();
        levelShaft();
        orderTilted();
        closeCap(y1);
    }
    Vec point(const Binding& b,const Vertex& v) const {
        Vec p=profile.point(b.ring,v.u,v.v);
        if(b.ring>=stop && !raised) return p;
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
        if(b.ring<stop) {
            float k=turn[b.ring];
            if(b.ring<=wrist) k+=(1-k)*raised;
            p=blend(p,ik.sole+pad.rotate(local),k);
        }
        if(raised>0 && b.ring>wrist) p=blend(p,arm[b.ring-wrist-1].point(v),raised);
        return p;
    }
private:
    // The pad turns with its sections up to this ring.
    static constexpr int stop=bones::legRows[3];
    void placeJoints(Vec* joints,float scale) const {
        joints[0]=ik.cap;
        joints[1]=ik.root;
        joints[2]=ik.bend;
        joints[3]=ik.lower;
        joints[4]=ik.wrist;
        joints[5]=ik.sole+ik.frame.rotate({0,7.5f*scale,0});
        joints[6]=ik.sole;
    }
    void levelPad(float load) {
        // A forearm, metatarsus or stifle down at the paw keeps the paw level.
        auto beside=[&](Vec p) {
            Vec d=p-ik.wrist;
            return (1-ease((d.y-4)/24))*ease((std::hypot(d.x,d.z)-12)/26);
        };
        const float resting=std::max(.92f*beside(ik.bend),foot<2?0.f:(.15f+.7f*load)*beside(ik.lower));
        pad=ik.frame.level(resting*(1-raised));
        for(int j=0;j<=stop;j++) turn[j]=1-ease(float(j-6)/(stop-6));
    }
    void widenRaised() {
        auto& rows=profile.rows;
        for(int j=1;j<=wrist;j++) {
            float spread=raised*(1-ease((j-4)/5.f));
            rows[j].width*=1+.15f*spread;
            rows[j].depth*=1+.10f*spread;
            rows[j].heel*=1-raised;
        }
    }
    // Weight spreads the paw and flattens it against its support.
    void pressPad(float load) {
        auto& rows=profile.rows;
        for(int j=1;j<8;j++) {
            auto& row=rows[j];
            float amount=load*std::sin(pi*j/8);
            row.width*=1+.07f*amount;
            row.depth*=1+.035f*amount;
            row.center.y-=.65f*amount*amount;
        }
    }
    void placeToes(const PawControl& paw,float load,float scale,Skeleton& rig) {
        for(int j=0;j<4;j++) {
            float lane=(j-1.5f)*.39f;
            auto control=paw.toe[j];
            float curl=std::clamp(control.curl,-.38f,.55f);
            float spread=std::clamp(control.splay+load*.14f*lane,-.22f,.22f);
            float lever=6*scale;
            Vec tip=profile.point(4,lane,std::sqrt(1-lane*lane))-ik.sole;
            Vec arc{std::sin(spread)*std::cos(curl),-std::sin(curl),std::cos(spread)*std::cos(curl)};
            toeDelta[j]=(arc-Vec{0,0,1})*lever;
            rig.joint[bones::toe(foot,j)]=ik.sole+pad.rotate(tip+toeDelta[j]);
        }
    }
    // The muscle silhouette which one row is fitted to.
    template<size_t N>
    auto silhouette(const Muscle (&muscles)[N],int row,float y) const {
        // Undo the turn of the pad for the sections which point() rotates with it.
        float hold=row<stop?turn[row]:0;
        if(!hold) return slice(muscles,y);
        auto place=[&](Vec p) {
            Vec d=p-ik.sole;
            return ik.sole+blend(d,{dot(d,pad.x),dot(d,pad.y),dot(d,pad.z)},hold);
        };
        Muscle turned[N];
        for(size_t i=0;i<N;i++) {
            turned[i]=muscles[i];
            turned[i].a=place(muscles[i].a);turned[i].b=place(muscles[i].b);
        }
        return slice(turned,y);
    }
    template<size_t N>
    void fitPad(const Muscle (&muscles)[N]) {
        auto& rows=profile.rows;
        for(int j=1;j<=wrist;j++) {
            auto s=silhouette(muscles,j,rows[j].center.y);
            if(s.width<=0) continue;
            // A knee may hang in front of the ankle, but never moves the toes.
            if(j>wrist-3) {
                const float share=float(j-wrist+3)/3;
                float knee=.5f*share*std::max(0.f,s.z+s.front-rows[j].center.z-rows[j].depth);
                float spread=.5f*std::max(0,j-wrist+2)*ease((s.width-rows[j].width-2)/8);
                rows[j].center.x+=(s.x-rows[j].center.x)*spread;
                rows[j].width+=(s.width-rows[j].width)*spread;
                rows[j].center.z+=knee;rows[j].depth+=knee;
                rows[j].fore=(s.x+s.fore-rows[j].center.x)*std::min(1.f,knee/6);
            }
            rows[j].heel=std::max(0.f,rows[j].center.z-rows[j].depth-(s.z-s.back));
            rows[j].full=2*rows[j].heel/(rows[j].heel+rows[j].depth);
            rows[j].aft=(s.x+s.aft-rows[j].center.x)*std::min(1.f,rows[j].heel/12);
        }
    }
    // The heel rounds up from the floor or from the underside of the limb.
    void roundHeel() {
        auto& rows=profile.rows;
        for(int j=wrist-1;j>0;j--) {
            const auto& next=rows[j+1];
            auto& row=rows[j];
            const float end=next.depth+next.heel-row.depth,rise=next.center.y-row.center.y;
            const float heel=std::max(std::min(row.heel,j<5?end-1.4f*rise:1000.f),end-4*rise);
            if(heel>row.heel) {
                float k=(heel-row.heel)/heel;
                row.aft+=(next.aft-row.aft)*k;row.full+=(next.full-row.full)*k;
            }
            row.heel=std::max(0.f,heel);
        }
        for(int pass=0;pass<2;pass++) for(int j=wrist-1;j>1;j--) {
            rows[j].heel=.25f*(rows[j-1].heel+2*rows[j].heel+rows[j+1].heel);
            rows[j].aft=.25f*(rows[j-1].aft+2*rows[j].aft+rows[j+1].aft);
        }
        for(int j=1;j<=wrist;j++) rows[j].aft=std::clamp(rows[j].aft,-.7f*rows[j].heel,.7f*rows[j].heel);
    }
    // Sections from the wrist to the rounded cap. Returns the height of its tip.
    template<size_t N>
    float buildShaft(const Muscle (&muscles)[N],float top,float middle) {
        auto& rows=profile.rows;
        const float y0=rows[wrist].center.y,y1=std::max(top,y0+30)-.2f;
        const float dome=std::min(22.f,.4f*(y1-y0)),shaft=y1-dome-y0;
        constexpr float knee=.70f;
        // Hold the middle section at the elbow, where the raised sleeve bends too.
        constexpr float at=float(bones::legRows[2]-wrist)/(limbRows-wrist)/knee;
        float skew=middle>0?std::clamp(((middle-y0)/shaft-at)/(at*(1-at)),-.5f,.5f):0;
        for(int j=wrist+1;j<=limbRows;j++) {
            float t=float(j-wrist)/(limbRows-wrist),u=t/knee;
            float y=t<knee?y0+shaft*(u+skew*u*(1-u)):y1-dome*(1-std::sin(.5f*pi*(t-knee)/(1-knee)));
            auto s=silhouette(muscles,j,y);
            // Nothing reaches the tip itself, nor above a paw held high.
            if(s.width<=.5f) {
                const auto& below=rows[j-1];
                rows[j]={{below.center.x,y,below.center.z},below.width*.5f,below.depth*.5f,0,0,below.full};
                continue;
            }
            float half=.5f*(s.front+s.back);
            rows[j]={{s.x,y,s.z+.5f*(s.front-s.back)},s.width,half,0,0,ease(1.4f-1.4f*s.width/std::max(half,1.f)),s.fore,s.aft};
        }
        return y1;
    }
    // Blend the top of the pad into the ankle without moving the toes.
    void blendAnkle() {
        auto& rows=profile.rows;
        for(int pass=0;pass<2;pass++) {
            auto prev=rows[wrist-3];
            for(int j=wrist-2;j<limbRows;j++) {
                auto cur=rows[j];
                auto& next=rows[j+1];
                auto mix=[](float a,float b,float c) {return (a+2*b+c)*.25f;};
                auto front=[](const Limb::Row& r) {return r.center.z+r.depth;};
                auto back=[](const Limb::Row& r) {return r.center.z-r.depth-r.heel;};
                float f=mix(front(prev),front(cur),front(next)),b=mix(back(prev),back(cur),back(next));
                auto& row=rows[j];
                row.center.x=mix(prev.center.x,cur.center.x,next.center.x);
                row.center.z=mix(prev.center.z,cur.center.z,next.center.z);
                row.width=mix(prev.width,cur.width,next.width);
                row.full=mix(prev.full,cur.full,next.full);
                row.fore=mix(prev.fore,cur.fore,next.fore);
                row.aft=mix(prev.aft,cur.aft,next.aft);
                row.depth=f-row.center.z;row.heel=row.center.z-b-row.depth;
                prev=cur;
            }
        }
    }
    // Level out the hollow between two muscles on the side of the limb,
    // and any lean of the cap, which the trunk covers.
    void levelShaft() {
        auto& rows=profile.rows;
        for(int pass=0;pass<4;pass++) {
            auto prev=rows[wrist];
            for(int j=wrist+1;j<limbRows;j++) {
                auto cur=rows[j];
                const auto& next=rows[j+1];
                rows[j].center.x=.25f*(prev.center.x+2*cur.center.x+next.center.x);
                if(j>=limbRows-3) rows[j].center.z=.25f*(prev.center.z+2*cur.center.z+next.center.z);
                else {
                    rows[j].width=.25f*(prev.width+2*cur.width+next.width);
                    rows[j].full=.25f*(prev.full+2*cur.full+next.full);
                }
                prev=cur;
            }
        }
        for(int j=wrist-2;j<=limbRows;j++) {
            const float most=.55f*rows[j].width;
            rows[j].fore=std::clamp(rows[j].fore,-most,most);
            if(j>wrist) rows[j].aft=std::clamp(rows[j].aft,-most,most);
        }
    }
    // Tilted sections keep their order behind a long heel.
    void orderTilted() {
        auto& rows=profile.rows;
        const float tilt=std::hypot(pad.x.y,pad.z.y);
        for(int j=stop-1;j>=0;j--) {
            auto length=[&](int k) {return rows[k].depth+rows[k].heel;};
            float step=.45f*(rows[j+1].center.y-rows[j].center.y)/std::max(.01f,tilt);
            turn[j]=j<6?turn[6]:std::min(turn[j],(turn[j+1]*length(j+1)+step)/length(j));
        }
    }
    void closeCap(float y1) {
        auto& rows=profile.rows;
        rows[limbRows]=rows[limbRows-1];
        rows[limbRows].center.y=y1;
        rows[limbRows].width=rows[limbRows].depth=rows[limbRows].heel=0;
        rows[limbRows].fore=rows[limbRows].aft=0;
    }
};
} // namespace paw::npr
