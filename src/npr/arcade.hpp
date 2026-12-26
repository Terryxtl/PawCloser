#pragma once
#include "model.hpp"
#include "../point.hpp"

namespace paw::npr {
// Horizontal stick throw in the XZ plane, button pressure down the shaft.
struct PadState {
    enum Key { A,B,X,Y,LB,RB,LT,RT,Back,Start,Up,Down,Left,Right,Count };
    Vec stick[2]{};
    float button[Count]{};
    bool moving(int i) const {return dot(stick[i],stick[i])>0;}
    static Vec axis(float x,float y,float dead) {
        float r=std::sqrt(x*x+y*y);
        if(r<=dead) return {};
        float scale=std::min(1.f,(r-dead)/(32767-dead))/r;
        return {x*scale,0,y*scale};
    }
    bool active() const {
        for(float value:button) if(value>0) return true;
        return moving(0) || moving(1);
    }
};
struct ArcadePose {
    float swap=0;
    Vec offset[2]{};
    float press[PadState::Count]{};
    static Vec key(int k) {
        static constexpr Vec keys[]={
            {0,19,118},{14,19,104},{-14,19,104},{0,19,90},
            {-73,18,93},{73,18,93},{-73,18,108},{73,18,108},
            {-26,18,121},{26,18,121},
            {-51,17,113},{-51,17,129},{-59,17,121},{-43,17,121}
        };
        return keys[k];
    }
    Vec cap(int k) const {return key(k)-Vec{0,3*press[k],0};}
    static constexpr float radius=10;
    static Vec pivot(int i) {return {i?51.f:-51.f,12,95};}
    Vec ball(int i) const {return pivot(i)+Vec{0,18,0}+offset[i];}
};
class Arcade {
    static constexpr int swapTicks=48,gripTicks=60,full=swapTicks+gripTicks;
    int phase=0,hold=0;
    PadState target;
    ArcadePose desk;
    // A single free paw can reach the centre diamond. Lift clear of the ball
    // before crossing it, even when a new input reverses the trip.
    struct Hand {
        int key=-1,elapsed=0;
        Vec from{},at{};
        void move(Vec ball,int next,const ArcadePose& desk) {
            if(next!=key) {
                from=key<0 && !elapsed?ball:at;
                key=next;
                elapsed=48;
            }
            Vec goal=key<0?ball:desk.cap(key);
            if(!elapsed) {at=goal;return;}
            float t=1-(--elapsed)/48.f;
            float across=ease((t-.18f)/.55f);
            at=from+(goal-from)*across;
            at.y=from.y+(48-from.y)*ease(t/.32f)+(goal.y-48)*ease((t-.65f)/.35f);
        }
    } hand[2];
    int pulse[PadState::Count]{};
    float peak[PadState::Count]{};
    int face=-1;
    void controls() {
        for(int k=0;k<PadState::Count;k++) {
            float value=target.button[k];
            if(value>0) {
                peak[k]=value;
                pulse[k]=k<4?58:18;
            } else if(pulse[k]) {
                --pulse[k];
                value=peak[k];
            }
            desk.press[k]+=(value-desk.press[k])*.32f;
        }
        if(face<0 || !target.button[face]) {
            if(face>=0 && !pulse[face]) face=-1;
            for(int k=0;k<4;k++) if(target.button[k]) {face=k;break;}
        }
        int free=!target.moving(1)?1:!target.moving(0)?0:-1;
        if(hand[0].key>=0 && !target.moving(0)) free=0;
        // Let the previous paw leave the diamond before the other reaches in.
        if(free>=0 && (hand[1-free].key>=0 || hand[1-free].elapsed>19)) free=-1;
        for(int i=0;i<2;i++)
            hand[i].move(desk.ball(i)+Vec{0,ArcadePose::radius,0},free==i?face:-1,desk);
    }
public:
    bool busy() const {return phase || hold;}
    void release() {
        hold=0;target={};face=-1;
        for(int& ticks:pulse) ticks=0;
    }
    void sample(const PadState& state) {
        if(state.active()) hold=360;
        // Keep a brief flick or tap until the paws have actually landed.
        if(phase==full) target=state;
        else {
            for(int i=0;i<2;i++) if(state.moving(i)) target.stick[i]=state.stick[i];
            for(int k=0;k<PadState::Count;k++) if(state.button[k]>0) target.button[k]=state.button[k];
        }
    }
    void tick(bool free) {
        if(!busy()) return;
        if(hold) --hold;
        if(!hold) {target={};if(phase) --phase;}
        else if(free && phase<full) ++phase;
        desk.swap=std::min(1.f,float(phase)/swapTicks);
        for(int i=0;i<2;i++) {
            Vec a=target.stick[i];
            Vec delta{12*a.x,-5*a.y,12*a.z};
            desk.offset[i]=desk.offset[i]+(delta-desk.offset[i])*.19f;
        }
        controls();
        if(!busy()) *this=Arcade{};
    }
    Point gaze(double& side) const {
        auto a=desk.offset[0],b=desk.offset[1];
        side=(a.x+b.x)/32+(b.y-a.y)/12;
        return {.55*side,.76+.006*(a.z+b.z)};
    }
    template<class Scene> void pose(Scene& scene) const {
        scene.arcade=desk;
        if(phase<=swapTicks) return;
        float t=float(phase-swapTicks)/gripTicks;
        float reach=ease((t-.28f)/.65f);
        auto& p=scene.pose;
        for(int i=0;i<2;i++) {
            Vec cap=hand[i].at;
            auto& paw=p.paw[i];
            float height=paw.y+(cap.y+12-paw.y)*ease(t/.65f)+15*std::sin(pi*ease(t));
            paw=paw+(cap-paw)*reach;
            paw.y=height;
            p.articulation[i].support=cap.y*reach;
            p.articulation[i].inward=36*reach;
            p.articulation[i].tucked=.5f*reach;
            for(auto& toe:p.articulation[i].toe) toe.curl+=.22f*reach;
            p.nod-=.008f*desk.offset[i].y*reach;
        }
    }
};
} // namespace paw::npr
