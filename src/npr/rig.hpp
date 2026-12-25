#pragma once
#include "fillet.hpp"
#include "proxy.hpp"
#include "ik.hpp"
#include "breeds.hpp"
#include "muscle.hpp"

namespace paw::npr {
// Bind-space positions remain available for the coat shader. Only the
// deformed positions and normals are streamed to the second vertex slot, with
// the closeness of a seam between two shells.
struct SurfacePoint {Vec p,n;float seam=0;};
using Surface=std::vector<SurfacePoint>;

struct Pitch {
    float c,s;
    explicit Pitch(float angle):c(std::cos(angle)),s(std::sin(angle)){}
    Vec operator()(Vec p) const {return {p.x,c*p.y-s*p.z,s*p.y+c*p.z};}
};

// Carry of the skull. Leaves aim a grooming paw through the same map.
struct HeadFrame {
    float sway,bob;
    Vec origin;
    explicit HeadFrame(const Posture& pose):
        sway(pose.balance+pose.drive*2*std::sin(pose.phase*2*pi)),
        bob(pose.drive*3*std::cos(4*pi*pose.phase)+1.35f*pose.breath),
        neck(.10f*pose.head-.16f*pose.shoulder+.016f*bob+pose.nod),
        yawCos(std::cos(pose.yaw)),yawSin(std::sin(pose.yaw)),
        tiltCos(std::cos(pose.tilt)),tiltSin(std::sin(pose.tilt)) {
        float ext=pose.chest,raise=pose.shoulder;
        origin={.55f*sway,200-119*ext+100*raise+22*(ext-pose.head)+bob-54*pose.nod,21+79*ext-3*raise+pose.lean};
        origin=Spine(pose).point(origin,20)+pose.neck;
        // Roll around the neck so the cheeks travel with the top of the head.
        origin.x-=42*tiltSin;
    }
    Vec turn(Vec v) const {
        Vec q=neck(v);
        float x=tiltCos*q.x-tiltSin*q.y;
        return {yawCos*x+yawSin*q.z,tiltSin*q.x+tiltCos*q.y,yawCos*q.z-yawSin*x};
    }
    // Map a point of the skull in rest space.
    Vec point(Vec p) const {return origin+turn({.93f*p.x,.92f*(p.y-201),.80f*(p.z-21)});}
private:
    Pitch neck;
    float yawCos,yawSin,tiltCos,tiltSin;
};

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

// Contact proxies of the whole cat: 27 tapered capsules on the solved joints.
struct Proxies {
    enum : int {Pelvis,Belly,Chest,Skull,Muzzle,Fore,Hind=Fore+6,Tail=Hind+10,count=Tail+6};
    enum : int {Upper,Forearm,Palm};
    enum : int {Thigh,Ham,Shin,Instep,Sole};
    std::array<Proxy,count> part;
    static constexpr int arm(int side,int j) {return Fore+3*side+j;}
    static constexpr int leg(int side,int j) {return Hind+5*side+j;}
    static float fold(const LegIK& ik) {
        const Vec chord=ik.lower-ik.root;
        return ease((92-std::sqrt(dot(chord,chord)))/44);
    }
    // The first rows of the trunk close the rump and the last ones the neck.
    void trunk(const Trunk& torso) {
        constexpr int from[]={4,8,12},to[]={8,12,16};
        for(int k=0;k<3;k++) {
            const auto &a=torso.rows[from[k]],&b=torso.rows[to[k]];
            const float wa=std::sqrt(dot(a.x,a.x)),wb=std::sqrt(dot(b.x,b.x));
            const float da=std::sqrt(dot(a.z,a.z)),db=std::sqrt(dot(b.z,b.z));
            part[Pelvis+k]={a.center,b.center,da,db,unit(a.x+b.x),(wa+wb)/(da+db)};
        }
    }
    void head(const HeadFrame& frame) {
        const Vec side=frame.turn({1,0,0}),middle=frame.origin+frame.turn({0,4,5});
        part[Skull]={middle,middle,65,65,side,1.24f};
        part[Muzzle]={frame.origin+frame.turn({0,-22,20}),frame.origin+frame.turn({0,-22,46}),36,27,side,1.3f};
    }
    void limb(const LegIK& ik,int i) {
        if(i<2) {
            part[arm(i,Upper)]={ik.root,ik.bend,22,14};
            part[arm(i,Forearm)]={ik.bend,ik.wrist,14,11.8f};
            part[arm(i,Palm)]={ik.wrist,ik.sole+ik.frame.rotate({0,9,3}),11.8f,11};
            return;
        }
        const float k=fold(ik);
        part[leg(i-2,Thigh)]={ik.root,ik.bend,24*(1+.26f*k),18*(1+.12f*k)};
        part[leg(i-2,Ham)]={ik.root+Vec{0,-5-19*k,-12+3*k},blend(ik.bend,ik.lower,.34f+.16f*k),17+9*k,11+5*k};
        part[leg(i-2,Shin)]={ik.bend,ik.lower,16,8.8f};
        part[leg(i-2,Instep)]={ik.lower,ik.wrist,8.8f,10};
        part[leg(i-2,Sole)]={ik.wrist,ik.sole+ik.frame.rotate({0,9,4}),10,10};
    }
    // Every proxy of a solved pose, for tests and the debug view.
    static Proxies of(const Posture& pose,const Skeleton& solved) {
        Proxies body;
        Skeleton rig;
        const HeadFrame frame(pose);
        body.trunk(Trunk(rig,pose,frame.sway,frame.bob,{},true));
        body.head(frame);
        for(int i=0;i<4;i++) body.limb(LegIK(pose,i),i);
        body.tail(solved.joint+bones::tail);
        return body;
    }
    void tail(const Vec* knots) {
        for(int k=0;k<6;k++) part[Tail+k]={knots[k+1],knots[k+2],tailRadius((k+.5f)/6),tailRadius((k+1.5f)/6)};
    }
};

// Lying on one side or curled up is a second deformation of the prone cat.
// Close the trunk around a vertical axis first, then roll it over its flank.
struct Settle {
    static constexpr float hub=58,mid=-12;
    float coil,curve,yaw,cy,sy,c,s,shift,floor=0;
    explicit Settle(const Posture& p):coil(p.coil),curve(p.coil/hub),yaw(-.70f*p.coil),
        cy(std::cos(yaw)),sy(std::sin(yaw)),c(std::cos(p.bodyRoll)),s(std::sin(p.bodyRoll)),shift(-28*p.bodyRoll) {}
    static bool active(const Posture& p) {return p.coil>0 || p.bodyRoll!=0;}
    float amount() const {return std::max(coil,std::min(1.f,std::abs(shift)/33));}
    float turn(float z) const {return curve*(z-mid);}
    static Vec spin(Vec p,float angle) {
        float c=std::cos(angle),s=std::sin(angle);
        return {c*p.x-s*p.z,p.y,s*p.x+c*p.z};
    }
    // Bend about the station of a given depth, so a rigid part stays rigid. The
    // whole coat goes through here, so a station takes one sine and one cosine.
    struct Station {float depth,c,s;Vec at;};
    Station station(float depth) const {
        if(!coil) return {depth,1,0,{0,0,depth}};
        const float a=.5f*turn(depth),half=std::sin(a),rest=std::cos(a);
        const float sine=2*half*rest,cosine=1-2*half*half;
        // Turn the opening of the ring towards the viewer and keep it centred.
        const Vec d{.8f*hub*coil-2*half*half/curve,0,sine/curve};
        return {depth,cy*cosine-sy*sine,sy*cosine+cy*sine,
                {cy*d.x-sy*d.z-.12f*hub*coil,0,sy*d.x+cy*d.z+mid}};
    }
    Vec tilt(Vec p) const {return {c*p.x-s*(p.y-52)+shift,s*p.x+c*p.y-floor,p.z};}
    Vec point(Vec p,const Station& q) const {
        p.z-=q.depth;
        return tilt(Vec{q.c*p.x-q.s*p.z,p.y,q.s*p.x+q.c*p.z}+q.at);
    }
    Vec point(Vec p,float depth) const {return point(p,station(depth));}
    Vec normal(Vec n,const Station& q) const {
        n={q.c*n.x-q.s*n.z,n.y,q.s*n.x+q.c*n.z};
        return {c*n.x-s*n.y,s*n.x+c*n.y,n.z};
    }
    Vec normal(Vec n,float depth) const {return normal(n,station(depth));}
    // Direction of each tail link once it lies on the floor.
    Vec trail(int i,float depth) const {
        constexpr Vec side[]={{-.25f,-.55f,-.80f},{-.45f,-.60f,-.65f},{-.75f,-.20f,-.60f},
                              {-1,0,-.10f},{-.90f,0,.40f},{-.70f,0,.70f}};
        float a=turn(depth)-(i+.5f)*.30f,out=.55f*(1-i/3.f);
        Vec wrap=Vec{std::sin(a),-.5f*std::max(0.f,1-i/3.f),-std::cos(a)}+
                 Vec{std::cos(a),0,std::sin(a)}*std::max(0.f,out);
        return blend(unit(side[i]),unit(spin(wrap,yaw)),coil);
    }
};

struct TailBend {
    Ring rows[tailRows+1];
    TailBend(const Posture& pose,Skeleton& rig,const Proxies* body=nullptr,const Settle* settled=nullptr) {
        constexpr Vec low[]={{-5,55,-63},{-15,51,-89},{-33,44,-111},
            {-57,34,-129},{-85,25,-135},{-110,20,-123},{-132,20,-101},
            {-146,25,-80},{-152,34,-59}};
        constexpr Vec high[]={{0,119,-65},{-6,130,-90},{-10,146,-120},
            {-25,173,-141},{-51,200,-147},{-76,222,-140},{-88,238,-126},
            {-81,244,-102},{-64,237,-80}};
        constexpr Vec stalking[]={{0,79,-70},{-7,83,-88},{-17,92,-117},
            {-32,108,-142},{-56,131,-151},{-78,154,-147},{-91,170,-133},
            {-83,175,-109},{-65,171,-84}};
        // Link directions of the other carriages: along the floor beside the cat,
        // straight up with a hook, round the haunch to the paws, and hanging
        // behind a walking cat with the tip turned up.
        constexpr Vec laid[]={{-.80f,-.30f,-.50f},{-.92f,-.05f,-.30f},{-.92f,0,.35f},{-.62f,0,.78f},{-.25f,0,.97f},{.05f,.08f,1}};
        constexpr Vec raised[]={{-.90f,-.05f,-.30f},{-.80f,.60f,-.15f},{-.25f,.97f,0},{.04f,1,.03f},{-.08f,1,.05f},{-.55f,.80f,.15f}};
        constexpr Vec around[]={{-.96f,-.28f,.02f},{-.86f,-.08f,.50f},{-.28f,0,.96f},{.10f,0,1},{.50f,0,.86f},{.86f,.05f,.50f}};
        constexpr Vec hung[]={{-.06f,-.70f,-.71f},{-.08f,-.98f,-.18f},{-.08f,-1,-.02f},{-.10f,-.96f,-.25f},{-.15f,-.50f,-.85f},{-.20f,.80f,-.56f}};
        auto guide=[&](int i,float ext,float lift) {
            Vec raised=blend(low[i],high[i],lift);
            raised=raised+(stalking[i]-blend(low[i],high[i],.5f))*(4*lift*(1-lift));
            return blend(tucked[i],raised,ext);
        };
        auto knots=rig.joint+bones::tail;
        float ext=pose.chest;
        knots[1]=guide(1,ext,pose.hip)+Vec{pose.hipShift-pose.balance*.4f,0,-.32f*pose.lean};
        float root=knots[1].z;
        if(settled) knots[1]=settled->point(knots[1],root);
        for(int i=0;i<6;i++){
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
private:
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
        joints[0]=ik.cap;
        joints[1]=ik.root;
        joints[2]=ik.bend;
        joints[3]=ik.lower;
        joints[4]=ik.wrist;
        joints[5]=ik.sole+ik.frame.rotate({0,7.5f*scale,0});
        joints[6]=ik.sole;

        // A forearm, metatarsus or stifle down at the paw keeps the paw level.
        auto beside=[&](Vec p) {
            Vec d=p-ik.wrist;
            return (1-ease((d.y-4)/24))*ease((std::hypot(d.x,d.z)-12)/26);
        };
        const float resting=std::max(.92f*beside(ik.bend),i<2?0.f:(.15f+.7f*load)*beside(ik.lower));
        pad=ik.frame.level(resting*(1-raised));
        constexpr int stop=bones::legRows[3];
        for(int j=0;j<=stop;j++) turn[j]=1-ease(float(j-6)/(stop-6));
        if(raised>0) sleeve=profile;
        if(i>=2) shapeHind();
        else shapeArm();
        // The per-paw tuck changes only in swing, preserving planted toes.
        for(int j=0;j<=limbRows;j++)
            rows[j].width*=1-.10f*pose.articulation[i].tuck*(1-ease(float(j-wrist)/4));
        if(raised>0) {
            for(int j=1;j<=wrist;j++) {
                float spread=raised*(1-ease((j-4)/5.f));
                rows[j].width*=1+.15f*spread;
                rows[j].depth*=1+.10f*spread;
                rows[j].heel*=1-raised;
            }
            raisedArm(joints);
        }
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
            rig.joint[bones::toe(i,j)]=ik.sole+pad.rotate(tip+toeDelta[j]);
        }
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
        auto& rows=profile.rows;
        constexpr int stop=bones::legRows[3];
        // Undo the turn of the pad for the sections which point() rotates with it.
        auto shape=[&](int row,float y) {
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
        };
        for(int j=1;j<=wrist;j++) {
            auto s=shape(j,rows[j].center.y);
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
        // The heel rounds up from the floor or from the underside of the limb.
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
        const float y0=rows[wrist].center.y,y1=std::max(top,y0+30)-.2f;
        const float dome=std::min(22.f,.4f*(y1-y0)),shaft=y1-dome-y0;
        constexpr float knee=.70f;
        // Hold the middle section at the elbow, where the raised sleeve bends too.
        constexpr float at=float(bones::legRows[2]-wrist)/(limbRows-wrist)/knee;
        float skew=middle>0?std::clamp(((middle-y0)/shaft-at)/(at*(1-at)),-.5f,.5f):0;
        for(int j=wrist+1;j<=limbRows;j++) {
            float t=float(j-wrist)/(limbRows-wrist),u=t/knee;
            float y=t<knee?y0+shaft*(u+skew*u*(1-u)):y1-dome*(1-std::sin(.5f*pi*(t-knee)/(1-knee)));
            auto s=shape(j,y);
            // Nothing reaches the tip itself, nor above a paw held high.
            if(s.width<=.5f) {
                const auto& below=rows[j-1];
                rows[j]={{below.center.x,y,below.center.z},below.width*.5f,below.depth*.5f,0,0,below.full};
                continue;
            }
            float half=.5f*(s.front+s.back);
            rows[j]={{s.x,y,s.z+.5f*(s.front-s.back)},s.width,half,0,0,ease(1.4f-1.4f*s.width/std::max(half,1.f)),s.fore,s.aft};
        }
        // Blend the top of the pad into the ankle without moving the toes.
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
        // Level out the hollow between two muscles on the side of the limb,
        // and any lean of the cap, which the trunk covers.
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
        // Tilted sections keep their order behind a long heel.
        const float tilt=std::hypot(pad.x.y,pad.z.y);
        for(int j=stop-1;j>=0;j--) {
            auto length=[&](int k) {return rows[k].depth+rows[k].heel;};
            float step=.45f*(rows[j+1].center.y-rows[j].center.y)/std::max(.01f,tilt);
            turn[j]=j<6?turn[6]:std::min(turn[j],(turn[j+1]*length(j+1)+step)/length(j));
        }
        rows[limbRows]=rows[limbRows-1];
        rows[limbRows].center.y=y1;
        rows[limbRows].width=rows[limbRows].depth=rows[limbRows].heel=0;
        rows[limbRows].fore=rows[limbRows].aft=0;
    }
    Vec point(const Binding& b,const Vertex& v) const {
        Vec p=profile.point(b.ring,v.u,v.v);
        constexpr int stop=bones::legRows[3];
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
};

// Breed features are offsets from the shared surface, in rest space.
inline Vec sculpt(Vec p,const Vertex& v,const Physique& shape) {
    if(v.paint==Ear) {
        float side=p.x<0?-1.f:1.f;
        float h=std::max(0.f,p.y-226)*shape.ear;
        return p+Vec{side*.30f*h,h,0};
    }
    if(shape.cheek) p.x*=1+shape.cheek*(1-ease((p.y-172)/80))*ease((p.y-126)/24);
    return p;
}
// Tufts fall over the breastbone and widen the neck. Fade before the
// belly so a folded cat keeps its clearance from the paws and floor.
inline float ruff(const Binding& b,const Vertex& v) {
    float station=spineStation[b.ring];
    float band=ease((station-9)/4)*(1-ease((station-17)/2.6f));
    return band*(.45f+.55f*ease((v.v+.2f)/1.1f))*(1+.22f*std::sin(9*b.radial+2.1f*station));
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
    auto dressTail=[&](const TailBend& tail) {
        for(size_t i=0;i<out.size();++i) {
            auto b=mesh.bindings[i];
            if(b.part!=Part::Curl) continue;
            const auto& r=tail.rows[b.ring];
            Vec p=r.center+r.x*b.radial+r.z*mesh.vertices[i].v;
            out[i]={p+(p-r.center)*(.6f*pose.fluff+shape.tail*ease(b.ring/9.f)),{}};
        }
    };
    Fillet fillet;
    fillet.solve(mesh,out,torso.tube(.22f*pose.fluff),{limbs[0].root,limbs[1].root,limbs[2].root,limbs[3].root});
    Proxies body;
    body.trunk(torso);
    body.head(head);
    for(int i=0;i<4;i++) body.limb(limbs[i].ik,i);
    if(!settled) dressTail(TailBend(pose,rig,&body));
    // Rebuild smooth normals for the bent sections and nonuniform
    // torso stretch. Reuse the immutable topology and the caller's storage.
    for(size_t j=0;j<mesh.indices.size();j+=3) {
        auto& a=out[mesh.indices[j]];
        auto& b=out[mesh.indices[j+1]];
        auto& c=out[mesh.indices[j+2]];
        addNormals(a,b,c);
    }
    // A paw hooked over a ledge folds within a single ring above the wrist.
    // Light it by its own surface. Averaged with the forearm behind it, the
    // normals face away from the viewer and ink the whole fold as an outline.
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
    for(size_t i=0;i<out.size();++i) {
        auto& v=out[i];
        auto b=mesh.bindings[i];
        if(settled && b.part==Part::Curl) continue;
        v.n=unit(v.n);
        bool limb=b.part==Part::Arm || b.part==Part::Thigh;
        if((b.part==Part::Torso && b.ring>0 && b.ring<torsoRows) || (limb && b.ring>Fillet::start && b.ring<limbRows))
            v.seam=fillet.shade(i,v.n);
    }
    if(contacts) *contacts=body;
    if(!settled) return;
    // A resting roll changes which surface supports the body. Ground the
    // actual silhouette and carry the joint palette through the same motion.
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
    if(contacts) *contacts=body;
    dressTail(TailBend(pose,rig,&body,&rest));
    auto isTail=[&](size_t j) {return mesh.bindings[mesh.indices[j]].part==Part::Curl;};
    for(size_t j=0;j<mesh.indices.size();j+=3)
        if(isTail(j)) addNormals(out[mesh.indices[j]],out[mesh.indices[j+1]],out[mesh.indices[j+2]]);
    for(size_t i=0;i<out.size();++i)
        if(mesh.bindings[i].part==Part::Curl) out[i].n=unit(out[i].n);
}
inline void deform(const Mesh& mesh,const Posture& pose,Surface& out) {
    Skeleton rig;
    deform(mesh,pose,out,rig);
}
} // namespace paw::npr
