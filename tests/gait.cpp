// The walk as it reaches the screen: the order and evenness of the four beats,
// how a paw comes down, that it stays there, and whether cadence and stride fit
// legs of this length.
#include "../src/npr/workbench.hpp"
#include <array>
#include <cstdio>
#include <stdexcept>
#include <vector>

using namespace paw::npr;

static void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
static float length(Vec v) {return std::sqrt(dot(v,v));}

struct Landing {
    int foot,tick;
    Vec at;
    float touch,peak;  // speed at the floor and at its fastest in the swing
};
int main() {
    constexpr int fps=240;
    Workbench desk;
    desk.configure({});
    desk.setLive(true);
    for(int i=0;i<60;i++) desk.advance(1./fps);
    desk.beckon({});
    // Out to the jump, then from the landing to the turn before the seat.
    std::vector<Landing> walk[2];
    Vec sole[4],planted[4];
    bool down[4]{},known=false;
    float peak[4]{},drift=0;
    int leg=0;
    for(int t=0;t<fps*20 && (leg<2 || walk[1].size()<8);t++) {
        if(t==fps*8) desk.retreat();
        auto s=desk.advance(1./fps);
        // The jumps keep their own contacts.
        if(desk.aloft() || s.perched) {
            if(known) leg++;
            known=false;
            continue;
        }
        for(int i=0;i<4;i++) {
            const Vec p=s.root.world(LegIK(s.pose,i).sole);
            const bool floor=clearance(s.pose,i)==0;
            const float speed=known?length(p-sole[i])*fps:0;
            if(!known || (floor && !down[i])) {
                planted[i]=p;
                if(known) walk[std::min(leg,1)].push_back({i,t,p,speed,peak[i]});
                peak[i]=0;
            } else if(floor) drift=std::max(drift,length(p-planted[i]));
            else peak[i]=std::max(peak[i],speed);
            sole[i]=p;down[i]=floor;
        }
        known=true;
    }
    for(int back=0;back<2;back++) {
        auto& lands=walk[back];
        check(lands.size()>=8,"no walk");
        // The last two strides before the jump and the first two after it.
        if(!back) lands.erase(lands.begin(),lands.end()-8);
        lands.resize(8);
        float stride=0,time=0,touch=0;
        for(int k=0;k<8;k++) {
            auto& a=lands[k];
            check(a.foot==std::array<int,4>{2,0,3,1}[k%4],"not left hind, left fore, right hind, right fore");
            touch=std::max(touch,a.touch/a.peak);
            if(k<4) continue;
            stride+=.25f*length(a.at-lands[k-4].at);
            time+=.25f*(a.tick-lands[k-4].tick)/fps;
        }
        for(int k=0;k<4;k++) {
            // Each hind paw is followed by the fore paw of its side, and the
            // right side is half a stride behind the left.
            const float whole=float(lands[k+4].tick-lands[k].tick);
            const float next=(lands[k+1].tick-lands[k].tick)/whole,half=(lands[k+2].tick-lands[k].tick)/whole;
            check(k%2?next>.25f && next<.40f:next>.10f && next<.25f,"uneven beats");
            check(std::abs(half-.5f)<.02f,"the sides are not half a stride apart");
        }
        std::printf("%s: stride %.0f units in %.2f s, touches down at %.0f%% of its fastest\n",back?"home":"out",stride,time,100*touch);
        // The shoulder stands 88 units high. A calm walk covers about one leg
        // length per stride, close to one stride a second at this size.
        check(stride>.9f*88 && stride<1.5f*88,"stride does not fit the legs");
        check(time>.65f && time<1.05f,"hurried or dragging steps");
        check(touch<.2f,"a paw hits the floor at speed");
    }
    std::printf("planted soles moved %.5f\n",drift);
    check(drift<.001f,"a planted paw slid");
}
