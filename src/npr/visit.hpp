#pragma once
#include "route.hpp"

namespace paw::npr {
// The way between the desk and the taskbar. The cat hops off the side of the
// desk and drops out of sight behind the bar. One paw after the other hooks
// over its edge and the head comes up between them. Going home it lets go,
// sinks and springs back up to the desk.
// Distances are rig units and clocks are 240 Hz ticks.
class Visit : Route {
    static constexpr float gravity=.0625f,lift=1.25f,speed=.95f;
    static constexpr float apex=14;  // clearance over the landing
    static constexpr float glide=10; // carried on after the forepaws touch down
    static constexpr int lead=0; // the paw that arrives first and leaves last
    static constexpr int crouch=78,push=22,land=62,gone=44,hidden=14,settle=38;
    static float window(float t,float a,float b,float c,float d) {
        return ease((t-a)/(b-a))*ease((d-t)/(d-c));
    }
    static int air(float drop) {
        return int(std::ceil((lift+std::sqrt(lift*lift+2*gravity*(drop+height)))/gravity));
    }
    static int rise(float drop) {return int(std::ceil(std::sqrt(2*(drop+height+apex)/gravity)));}
    static int fall() {return int(std::sqrt(2*apex/gravity)+.5f);}
    // The way back up, rising until `top` and touching the desk at `touch`.
    static Placement flight(float t,int top,int touch) {
        const auto spot=track(0,true);
        float along,y=0;
        if(t<touch) {
            along=-(glide+speed*(touch-t));
            y=apex-.5f*gravity*(t-top)*(t-top);
        } else {
            float left=std::max(0.f,1-(t-touch)*speed/(3*glide));
            along=-glide*left*left*left;
        }
        return {spot.origin+turn({0,0,along},spot.heading)+Vec{0,y,0},spot.heading};
    }
    static void stretch(Posture& p) {
        p.chest=p.head=p.reach=1;
        for(auto& a:p.articulation) a.tuck=1;
    }
    // Everything below the edge is out of sight, so the body sits upright
    // behind the bar and only rises and sinks. A grip of one holds the edge.
    static void hold(Scene& scene,float sink,const float (&grip)[2],const Vec (&off)[2]) {
        auto& p=scene.pose;
        scene.depart=scene.follow=1;
        scene.perched=true;
        scene.root={stand-Vec{0,sink,0},0};
        // Crane the neck. The shoulders stay below the edge.
        p.neck.y+=24;
        for(int i=0;i<2;i++) {
            Vec edge=Bench::ledge(i);
            Vec at=blend(off[i],edge,grip[i]);
            p.paw[i]=scene.root.local(at)+Vec{0,12,0};
            auto& a=p.articulation[i];
            a.hang=1;
            a.support=edge.y-scene.root.origin.y;
        }
    }
public:
    // From the floor of the desk down to the edge of the bar.
    static constexpr float usual=280,shortest=20,longest=4000;
    // Reach of the raised tail and ears above the floor the cat stands on.
    static constexpr float height=262;
    // The body behind the bar once the chin is level with the edge.
    static constexpr Vec stand{0,Bench::rim.y-182,Bench::rim.z-116};
    static constexpr int climbTicks=300,dropTicks=130;
    static int leapTicks(float drop) {return crouch+push+air(drop)+gone;}
    static int boundTicks(float drop) {return settle+rise(drop)+fall()+land;}
    // Where a single picture looks. It follows the walk along the desk with a
    // little slack and keeps up with a jump.
    static float view(float x) {
        float desk=std::clamp(x,-167.f,167.f);
        return .96f*desk+x-desk;
    }
    // Nothing of the cat shows, so its picture may move without being seen.
    static bool unseen(const Scene& s,float drop) {
        return s.perched?s.root.origin.y<stand.y-168:s.root.origin.y<-drop-height+24;
    }

    static void leap(Scene& scene,float t,float drop) {
        auto& p=scene.pose;
        stretch(p);
        scene.depart=1;
        const auto brink=track(float(count));
        const Vec ahead=turn({0,0,1},brink.heading);
        const float u=std::max(0.f,t-crouch),a=std::clamp(u-push,0.f,float(air(drop)));
        float along=speed*(u<push?.5f*u*u/push:.5f*push+a);
        scene.root={brink.origin+ahead*along+Vec{0,lift*a-.5f*gravity*a*a,0},brink.heading};
        // Fold over the haunches, take aim with a small wiggle and let go.
        float low=ease(t/48)*(1-ease((t-crouch+6)/(push+4.f))),out=ease((t-crouch)/(push+8.f)),free=ease(a/44);
        p.shoulder=.82f-.40f*low-.06f*out-.22f*free;
        p.hip=.82f-.24f*low+.20f*out-.06f*free;
        p.lean+=-13*low+15*out-4*free;
        p.squash+=.05f*low-.03f*out;
        p.nod+=.30f*low+.06f*out-.04f*free;
        p.hipShift+=4.5f*std::sin(2*pi*(t-26)/20)*window(t,24,36,58,74);
        for(auto& ear:p.ears) ear+=.35f*low-1.1f*out;
        // The camera falls with the cat, then settles on the bar.
        scene.follow=ease((t-crouch-push-.35f*air(drop))/(.65f*air(drop)+gone));
        scene.line=view(scene.root.origin.x)*(1-ease((t-crouch-push-air(drop))/gone));
        for(int i=0;i<4;i++) {
            auto print=footprint(i,count,false);
            float side=i%2?1.f:-1.f,start=i<2?crouch-10+5.f*i:crouch+push-3.f+3*(i%2);
            float k=ease((t-start)/26),late=ease((a-20)/50);
            Vec planted=scene.root.local(print.point);
            planted.y=std::max(planted.y,i<2?12.f:11.f);
            Vec reach=i<2?Vec{side*16,36-10*late,106-6*late}:Vec{side*17,26+14*late,-134+18*late};
            p.paw[i]=blend(planted,reach,k);
            p.paw[i].y+=(i<2?12:4)*4*k*(1-k);
            auto& paw=p.articulation[i];
            paw.anchorYaw=(print.yaw-brink.heading)*(1-k);
            paw.pitch=.36f*k*(1-late);
            for(auto& toe:paw.toe) toe.splay=0;
        }
    }
    // Lead with one paw, look over the edge, then come all the way up.
    static void climb(Scene& scene,float t) {
        auto& p=scene.pose;
        // High enough for the paws to pass over the edge, with the head tucked.
        float sink=180-106*ease(t/46)-48*ease((t-76)/62)-26*ease((t-196)/88);
        // A little too far, then settle on the paws.
        sink-=5*window(t,236,272,274,climbTicks);
        float grip[2];
        Vec off[2];
        for(int i=0;i<2;i++) {
            float start=i==lead?14.f:48.f,side=i?1.f:-1.f;
            // Up behind the bar, over the edge and down on it.
            float up=ease((t-start)/34);
            grip[i]=ease((t-start-22)/28);
            off[i]=Bench::ledge(i)+Vec{-side*8,-96+114*up,-34};
            auto& paw=p.articulation[i];
            float reach=window(t,start,start+30,start+34,start+54);
            paw.pitch=-.42f*reach;
            for(int j=0;j<4;j++) {
                paw.toe[j].splay=.13f*(j-1.5f)*reach;
                // Take hold with the toes and press once the head follows.
                paw.toe[j].curl=.30f*window(t,start+44,start+58,start+66,start+92)+.16f*window(t,196,226,250,climbTicks);
            }
        }
        hold(scene,sink,grip,off);
        // The ears and the eyes come first. Look along the desktop both ways.
        float peep=window(t,92,132,196,240);
        p.neck.y-=9*(1-ease((t-196)/84))+54*(1-ease((t-62)/64));
        p.nod+=.10f*(1-ease((t-70)/60))-.05f*window(t,204,244,256,climbTicks);
        float scan=ease((t-118)/26)-2*ease((t-158)/36)+ease((t-214)/50);
        p.yaw-=.26f*scan;
        p.tilt-=.10f*peep-.11f*window(t,214,250,262,climbTicks);
        for(int i=0;i<2;i++) p.ears[i]+=-.7f*window(t,40,70,84,112)+.55f*window(t,96,120,220,climbTicks);
        scene.close=ease((t-210)/(climbTicks-210.f));
    }
    static void rim(Scene& scene) {climb(scene,climbTicks);}
    // Duck, let one paw slip off after the other and sink behind the bar.
    static void drop(Scene& scene,float t) {
        auto& p=scene.pose;
        float sink=-6*window(t,0,18,20,44)+196*std::pow(std::clamp((t-16)/(dropTicks-hidden-16.f),0.f,1.f),1.7f);
        float grip[2];
        Vec off[2];
        for(int i=0;i<2;i++) {
            float start=i==lead?58.f:46.f;
            float slip=ease((t-start)/26);
            grip[i]=1-slip;
            off[i]=Bench::ledge(i)+Vec{0,15-125*ease((t-start-12)/36),-36};
            for(auto& toe:p.articulation[i].toe) toe.curl=.34f*window(t,4,24,start-6,start+14);
            p.articulation[i].pitch=-.30f*window(t,start,start+16,start+20,start+50);
        }
        hold(scene,sink,grip,off);
        float duck=ease((t-6)/52);
        p.nod+=.20f*duck;p.neck.y-=8*duck;
        for(auto& ear:p.ears) ear-=1.2f*ease(t/30);
        scene.close=1-ease(t/46);
    }
    static void bound(Scene& scene,float t,float drop) {
        auto& p=scene.pose;
        stretch(p);
        scene.depart=1;
        const int top=rise(drop),touch=top+fall();
        // Wait out of sight for a moment, so the picture can move there first.
        const float aim=ease(t/settle);
        t=std::max(0.f,t-settle);
        scene.root=flight(t,top,touch);
        // Stretched out on the way up, gathered over the edge, then the
        // shoulders take the landing before the hips.
        float up=1-ease((t-top+46)/44),after=t-touch;
        float fore=window(after,-6,12,14,land),hind=window(after,4,24,26,land);
        p.shoulder=.82f+.20f*up-.30f*fore;
        p.hip=.82f-.22f*up-.26f*hind;
        p.lean+=8*up-9*hind+5*fore;
        p.squash+=.05f*hind-.04f*up;
        p.nod+=-.26f*up+.17f*fore;
        for(auto& ear:p.ears) ear-=.9f*up+.3f*fore;
        // A single picture slides over and looks up before the cat appears.
        scene.follow=(1-.25f*aim)*(1-ease(t/(.56f*top)));
        scene.line=view(scene.root.origin.x)*aim;
        for(int i=0;i<4;i++) {
            auto print=footprint(i,0,true);
            float side=i%2?1.f:-1.f,contact=i<2?float(3*i):8.f+5*(i%2);
            // The forepaws stretch for the desk while the hind legs trail.
            float k=ease((after-contact+30)/30);
            Vec planted=scene.root.local(print.point);
            planted.y=std::max(planted.y,i<2?12.f:11.f);
            Vec reach=i<2?Vec{side*15,32+34*up,88+8*up}:Vec{side*17,42-26*up,-70-56*up};
            p.paw[i]=blend(reach,planted,k);
            p.paw[i].y+=(i<2?5:14)*4*k*(1-k);
            auto& paw=p.articulation[i];
            paw.anchorYaw=(print.yaw-scene.root.heading)*k;
            paw.pitch=(i<2?-.20f:.36f)*(1-k);
            for(int j=0;j<4;j++) paw.toe[j].splay=.10f*(j-1.5f)*(1-k)*(i<2);
        }
    }
};
} // namespace paw::npr
