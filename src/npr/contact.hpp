#pragma once
#include "view.hpp"
#include "motion.hpp"

namespace paw::npr {
// Project onto the floor, even for a swinging paw. Work in the same
// logical pixels as the camera so desktop scale doesn't affect softness.
struct Shadows {
    struct Spot { float x,y,radius,opacity; };
    Spot spot[5];
    Shadows(const View& view,const Posture& pose) {
        for(int i=0;i<4;i++) {
            Vec p=pose.paw[i];
            Vec q=view.project({p.x,0,p.z});
            float lift=ease(clearance(pose,i)/18);
            spot[i]={q.x,q.y,26+9*lift,.34f-.29f*lift};
        }
        Vec body=view.project({pose.balance,0,pose.lean});
        float raised=(pose.hip+pose.shoulder)*.5f;
        spot[4]={body.x,body.y,110+12*pose.chest,.19f-.10f*raised};
    }
};
} // namespace paw::npr
