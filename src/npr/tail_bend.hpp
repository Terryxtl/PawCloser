#pragma once
#include "body_proxies.hpp"
#include "settle.hpp"

namespace paw::npr {
struct TailBend {
    Ring rows[tailRows+1];
    TailBend(const Posture& pose,Skeleton& rig,const Proxies* body=nullptr,const Settle* settled=nullptr) {
        layLinks(pose,rig,body,settled);
        sweepRings(pose.chest,rig);
    }
private:
    // Knot of a carriage between tucked, lowered and raised, or stalking.
    static Vec guide(int i,float ext,float lift) {
        constexpr Vec low[]={{-5,55,-63},{-15,51,-89},{-33,44,-111},
            {-57,34,-129},{-85,25,-135},{-110,20,-123},{-132,20,-101},
            {-146,25,-80},{-152,34,-59}};
        constexpr Vec high[]={{0,119,-65},{-6,130,-90},{-10,146,-120},
            {-25,173,-141},{-51,200,-147},{-76,222,-140},{-88,238,-126},
            {-81,244,-102},{-64,237,-80}};
        constexpr Vec stalking[]={{0,79,-70},{-7,83,-88},{-17,92,-117},
            {-32,108,-142},{-56,131,-151},{-78,154,-147},{-91,170,-133},
            {-83,175,-109},{-65,171,-84}};
        Vec raised=blend(low[i],high[i],lift);
        raised=raised+(stalking[i]-blend(low[i],high[i],.5f))*(4*lift*(1-lift));
        return blend(tucked[i],raised,ext);
    }
    // Direction of a link, curled, swept and laid on the floor when resting.
    static Vec heading(const Posture& pose,int i,float root,const Settle* settled) {
        // Link directions of the other carriages: along the floor beside the cat,
        // straight up with a hook, round the haunch to the paws, and hanging
        // behind a walking cat with the tip turned up.
        constexpr Vec laid[]={{-.80f,-.30f,-.50f},{-.92f,-.05f,-.30f},{-.92f,0,.35f},{-.62f,0,.78f},{-.25f,0,.97f},{.05f,.08f,1}};
        constexpr Vec raised[]={{-.90f,-.05f,-.30f},{-.80f,.60f,-.15f},{-.25f,.97f,0},{.04f,1,.03f},{-.08f,1,.05f},{-.55f,.80f,.15f}};
        constexpr Vec around[]={{-.96f,-.28f,.02f},{-.86f,-.08f,.50f},{-.28f,0,.96f},{.10f,0,1},{.50f,0,.86f},{.86f,.05f,.50f}};
        constexpr Vec hung[]={{-.06f,-.70f,-.71f},{-.08f,-.98f,-.18f},{-.08f,-1,-.02f},{-.10f,-.96f,-.25f},{-.15f,-.50f,-.85f},{-.20f,.80f,-.56f}};
        auto j=pose.tail[i];
        float t=(i+1)/6.f;
        Vec d=guide(i+2,j.unfold,j.lift)-guide(i+1,j.unfold,j.lift);
        // Bend in the plane of the curl, then sweep sideways. Integrate
        // directions instead of interpolating the tip in a straight line.
        const float sat=1-j.unfold,flat=(j.down+j.wrap)*sat;
        d=unit(d)*(1-flat-j.up*sat-j.down*j.unfold)+unit(laid[i])*(j.down*sat)+unit(raised[i])*(j.up*sat)+
          unit(around[i])*(j.wrap*sat)+unit(hung[i])*(j.down*j.unfold);
        // On the floor there is no plane to curl in. The tip just lifts.
        const float bow=j.curl*(.35f+.65f*t),angle=bow*(1-flat);
        float c=std::cos(angle),s=std::sin(angle);
        Vec axis=unit(Vec{j.unfold,0,j.unfold-1});
        d=d*c+cross(axis,d)*s+axis*(dot(axis,d)*(1-c));
        d.y+=.6f*bow*flat;
        float yaw=j.sweep*(.5f+t);
        c=std::cos(yaw);s=std::sin(yaw);
        d={c*d.x+s*d.z,d.y,c*d.z-s*d.x};
        if(settled) {
            Vec rest=settled->trail(i,root);
            rest={c*rest.x+s*rest.z,rest.y+.35f*bow,c*rest.z-s*rest.x};
            d=blend(settled->normal(unit(d),root),rest,settled->amount());
        }
        return d;
    }
    static void layLinks(const Posture& pose,Skeleton& rig,const Proxies* body,const Settle* settled) {
        auto knots=rig.joint+bones::tail;
        float ext=pose.chest;
        knots[1]=guide(1,ext,pose.hip)+Vec{pose.hipShift-pose.balance*.4f,0,-.32f*pose.lean};
        float root=knots[1].z;
        if(settled) knots[1]=settled->point(knots[1],root);
        for(int i=0;i<6;i++){
            const float t=(i+1)/6.f;
            const Vec d=heading(pose,i,root,settled);
            const float link=29-4*t;
            Vec next=knots[i+1]+unit(d)*link;
            if(body) next=avoid(*body,knots[i+1],next,link,i,tailRadius(t)*(1+.6f*pose.fluff)+1.5f);
            // Ease out near the ground and the rim of the turntable.
            // A thick or bristling tail rests on its own radius.
            const float rest=std::max(16.f,tailRadius(.9f*t)*(1+.6f*pose.fluff)+1);
            if(next.y<rest+13) next.y=rest+13*std::exp((next.y-rest-13)/13);
            float r=std::hypot(next.x,next.z);
            if(r>164 && !settled) {
                float scale=(164+17*(1-std::exp((164-r)/17)))/r;
                next.x*=scale;next.z*=scale;
            }
            knots[i+2]=next;
        }
        knots[0]=knots[1]*2-knots[2];
        knots[8]=knots[7]*2-knots[6];
    }
    void sweepRings(float ext,const Skeleton& rig) {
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
    // Bend a link around the haunches, the trunk, the forelegs and the face.
    // The root leaves through the rump between the hocks, so its first link
    // only minds the rest.
    static Vec avoid(const Proxies& body,Vec from,Vec to,float link,int index,float radius) {
        for(int pass=0;pass<4;pass++) {
            Vec push{};
            float sum=0;
            for(int k=0;k<Proxies::Tail;k++) {
                const bool rump=k==Proxies::Pelvis || k>=Proxies::Hind;
                if(index==0 && rump) continue;
                for(float t:{.5f,1.f}) {
                    if(t<1 && index==1 && rump) continue;
                    const auto hit=touch(body.part[k],blend(from,to,t),radius);
                    // A wide foot gives way early, so a falling tail does not whip.
                    const float depth=press(hit.depth,14);
                    if(depth<=0) continue;
                    push=push+hit.normal*(depth*depth/t);sum+=depth;
                }
            }
            if(sum<=0) break;
            to=to+push*(1/sum);
            to=from+unit(to-from)*link;
        }
        return to;
    }
};
} // namespace paw::npr
