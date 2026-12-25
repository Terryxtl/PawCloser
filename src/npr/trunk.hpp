#pragma once
#include "breeds.hpp"
#include "fillet.hpp"
#include "head_frame.hpp"
#include "skeleton.hpp"
#include "spine.hpp"

namespace paw::npr {
// Local axes are evaluated once per ring. Both legs and spine keep their
// original vertex order, so paint coordinates never slide across the skin.
struct Trunk {
    Ring rows[torsoRows+1];
    // The contact proxies only need every fourth section.
    static constexpr bool proxied(int row) {return row%4==0 && row>0 && row<torsoRows;}
    Trunk(Skeleton& rig,const Posture& pose,float sway,float bob,const Physique& shape={},bool sparse=false) {
        float ext=pose.chest;
        // Blend with the stance as the feet come under the trunk. The ribs
        // breathe less in a gait.
        float tuck=0;
        for(auto& paw:pose.articulation) tuck+=.25f*paw.tuck;
        float gait=std::max(tuck,pose.drive);
        Spine spine(pose);
        Pitch turn(ext*pi*.5f);
        for(int i=0;i<=torsoRows;i++){
            if(sparse && !proxied(i)) continue;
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
            // Off the floor the flanks and belly round out, so the cat keeps
            // the bulk it shows when seated. Nearly all of it hangs below, where
            // it also hides the upper legs.
            const float lift=pose.hip+(pose.shoulder-pose.hip)*shoulder;
            const float full=ext*ease(lift/.8f)*Spine::middle(station);
            // That part is soft. The contacts only see the firm trunk, or it
            // would push a passing paw out of its step.
            const float soft=sparse?0:full;
            center.y-=(.08f*full+.15f*soft)*depth;
            depth*=1+.15f*full+.17f*soft;
            w*=1+.13f*soft;
            // Ribs widen on an inhale, more to the sides than along the back.
            float ribs=.016f*pose.breath*Spine::middle(station)*(1-gait);
            w*=spine.width(station)*(1+ribs)*(1+shape.trunk);
            depth*=spine.width(station)*(1+.8f*ribs);
            rows[i]={center,{w,0,0},turn({0,0,depth})};
            spine.frame(rows[i].x,rows[i].z,station);
        }
        // Fold the neutral profile first. The sparse spine carries weight
        // shifts without flattening the waist in the four-legged pose.
        for(int j=0;j<bones::spineCount;j++) {
            int i=bones::spineRows[j];
            if(sparse && !proxied(i)) continue;
            float station=spineStation[i];
            float shoulder=ease((station-6)/11.f);
            float lift=pose.hip+(pose.shoulder-pose.hip)*shoulder;
            float lateral=sway*(station*.1f-1)+pose.hipShift*(1-shoulder);
            rig.joint[j]=rows[i].center+Vec{lateral,90*lift+bob*.45f,pose.lean*(shoulder-.32f)};
        }
        for(int j=0;j<bones::spineCount;j++) {
            int i=bones::spineRows[j];
            if(sparse && !proxied(i)) continue;
            rig.joint[j]=spine.point(rig.joint[j],spineStation[i]);
            if(sparse) rows[i].center=rig.joint[j];
        }
        if(sparse) return;
        rig.skin(0,bones::spineRows,rows,rows);
    }

    Tube tube(float puff=0) const {
        Tube t;
        for(auto& r:rows) t.add(r.center,r.x*(1+puff),r.z);
        return t;
    }
};
// Tufts fall over the breastbone and widen the neck. Fade before the
// belly so a folded cat keeps its clearance from the paws and floor.
inline float ruff(const Binding& b,const Vertex& v) {
    float station=spineStation[b.ring];
    float band=ease((station-9)/4)*(1-ease((station-17)/2.6f));
    return band*(.45f+.55f*ease((v.v+.2f)/1.1f))*(1+.22f*std::sin(9*b.radial+2.1f*station));
}
} // namespace paw::npr
