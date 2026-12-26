#pragma once
#include "route.hpp"

namespace paw::npr {
// The shell of the mouse, measured from the point below the paw on its back.
// The buttons face away from the cat. Nothing rises above that point, because
// the whole pad rests level with it.
struct MouseShape {
    static constexpr float width=15,depth=23,crown=Bench::mouseRest.y,sill=6.2f;
    // Broad under the palm, with a waist at the buttons.
    static float half(float z) {return width-1.7f*ease((z/depth+.45f)/.75f);}
    // Zero below the crown and one at the outline.
    static float reach(float x,float z) {
        float a=std::pow(std::abs(x)/half(z),square),b=std::pow(std::abs(z)/depth,square);
        return std::pow(a+b,1/square);
    }
    static Vec outline(float angle,float r=1) {
        auto side=[](float v) {return std::copysign(std::pow(std::abs(v),2/square),v);};
        float z=depth*r*side(std::cos(angle));
        return {half(z)*r*side(std::sin(angle)),0,z};
    }
    static float height(float x,float z) {
        float t=z/depth,r=std::min(1.f,reach(x,z));
        float ridge=crown-6.5f*ease((t+.05f)/1.05f)-4*ease((-.12f-t)/.88f);
        return sill+(ridge-sill)*std::sqrt(1-r*r*r*r);
    }
    static Vec normal(float x,float z) {
        constexpr float e=.05f;
        if(reach(x,z)>.993f) {
            Vec out{reach(x+e,z)-reach(x-e,z),0,reach(x,z+e)-reach(x,z-e)};
            return unit(out);
        }
        return unit({height(x-e,z)-height(x+e,z),2*e,height(x,z-e)-height(x,z+e)});
    }
    // A point on the shell, or just above it for a painted line.
    static Vec on(float x,float z,float above=0) {return Vec{x,height(x,z),z}+normal(x,z)*above;}
    // The palm rests just ahead of the crown, where the shell starts to fall
    // away, so that the toes reach down over the buttons.
    static constexpr float palm=5;
    // The mouse turns about the wrist behind it as it slides sideways.
    static constexpr float swing=.032f;
    static Vec contact(const Bench& b) {
        return b.mouse+turn({0,height(0,palm)-crown,palm},b.mouseYaw);
    }
    // Height of a point over the shell, or a large number beside it.
    static float over(const Bench& b,Vec p) {
        Vec q=turn(p-b.mouse,-b.mouseYaw);
        return reach(q.x,q.z)<1?q.y+crown-height(q.x,q.z):1e6f;
    }
    // Lay a paw on the shell. A press brings the inner toes down on a button.
    static void hold(PawControl& paw,const Bench& b,float follow,float press=0) {
        paw.anchorYaw+=b.mouseYaw*follow;
        paw.pitch+=.30f*follow;
        for(int j=0;j<4;j++) paw.toe[j].curl+=(j<2?.12f:.40f*press-.28f)*follow;
        paw.slack=paw.tucked=follow;
        paw.support=contact(b).y*follow;
    }
private:
    static constexpr float square=2.5f;
};
} // namespace paw::npr
