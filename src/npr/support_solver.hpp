#pragma once
#include "head_frame.hpp"
#include "route.hpp"

namespace paw::npr {
// Where the weight of the cat is, in the space of the body. The legs count
// with the girdle that carries them.
struct Girdles {
    Vec pelvis,chest;
    explicit Girdles(const Posture& p) {
        const Spine spine(p);
        const float ext=p.chest,sway=p.balance+p.drive*2*std::sin(p.phase*2*pi); // as HeadFrame
        pelvis=spine.point({p.hipShift-sway,62-5*ext+64*ext*(1-ext)+90*p.hip,-33-45*ext-.32f*p.lean},3);
        chest=spine.point({sway,146-64*ext+94*p.shoulder,20+29*ext+.65f*p.lean},15);
    }
};
struct Mass : Girdles {
    Vec head;
    explicit Mass(const Posture& p):Girdles(p),head(HeadFrame(p).origin) {}
    static constexpr float hind=.40f,fore=.47f,skull=.13f;
    Vec center() const {return pelvis*hind+chest*fore+head*skull;}
};

// What touches the ground and how much of the weight each contact bears: the
// four paws, both haunches of a seated cat and the brisket of a lying one.
// The loads are the most even ones that still balance about the centre. If
// none do, `off` points from the centre of pressure to the centre of weight.
// Both vary smoothly while something touches. With nothing on the ground there
// are neither, and `borne` has faded to zero on the way there.
struct Support {
    enum Contact {Paw,Haunch=4,Brisket=6,count};
    std::array<float,count> touch{},load{};
    std::array<Vec,count> at{};
    Vec off{};
    float borne=0; // 1 once at least one contact bears in full
    bool grounded=false;

    explicit Support(const Scene& scene) {
        const auto& p=scene.pose;
        const Mass mass(p);
        // Nothing holds a cat in a jump.
        grounded=scene.perched || scene.root.origin.y==0;
        if(!grounded) return;
        for(int i=0;i<4;i++) {
            at[i]=p.paw[i];
            touch[i]=1-ease(std::abs(clearance(p,i)-p.articulation[i].support)/3);
        }
        const float low=1-ease(p.hip/.35f);
        for(int i=0;i<2;i++) {
            at[Haunch+i]=mass.pelvis+Vec{i?30.f:-30.f,0,0};
            touch[Haunch+i]=low;
        }
        at[Brisket]=mass.chest;
        touch[Brisket]=ease(p.chest)*(1-ease(p.shoulder/.35f));
        float sum=0;
        for(float t:touch) sum+=t;
        borne=ease(sum);
        solve(mass.center());
    }
    float fore() const {return load[0]+load[1];}
    float hind() const {return load[2]+load[3];}
private:
    void solve(Vec center) {
        // Least squares over the contacts with a stiff penalty on the moment.
        // A contact that would have to pull is dropped.
        constexpr float unit=1.f/50,stiff=40;
        auto share=touch;
        for(int pass=0;pass<count;pass++) {
            float s=0,sx=0,sz=0,xx=0,xz=0,zz=0;
            for(int i=0;i<count;i++) {
                const float x=(at[i].x-center.x)*unit,z=(at[i].z-center.z)*unit,c=share[i];
                s+=c;sx+=c*x;sz+=c*z;xx+=c*x*x;xz+=c*x*z;zz+=c*z*z;
            }
            if(s<1.e-3f) {load={};off={};return;}
            // Eliminate the moments (mx, mz), then scale the loads to one.
            const float a=1+stiff*xx,b=stiff*xz,d=1+stiff*zz,det=a*d-b*b;
            const float mx=(d*sx-b*sz)/det,mz=(a*sz-b*sx)/det;
            const float total=s-stiff*(mx*sx+mz*sz);
            int worst=-1;
            float least=-1.e-5f;
            off={};
            for(int i=0;i<count;i++) {
                const float x=(at[i].x-center.x)*unit,z=(at[i].z-center.z)*unit;
                load[i]=share[i]*(1-stiff*(mx*x+mz*z))/total;
                if(load[i]<least) {least=load[i];worst=i;}
                off=off-Vec{x,0,z}*(load[i]/unit);
            }
            if(worst<0) return;
            share[worst]=0;
        }
    }
};
} // namespace paw::npr
