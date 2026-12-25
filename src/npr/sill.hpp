#pragma once
#include "stage.hpp"
#include "../screens.hpp"

namespace paw::npr {
// Where the cat's own picture goes on the desktop during a visit. The desk
// keeps its window. Everything here is in physical pixels.
class Sill {
    Area desk{},screen{};
    float scale=1;
    int bar=0,peek=0;
    bool right=false;
    int px(float logical) const {return int(std::lround(logical*scale));}
    // Half the width taken by the head, the paws and the whiskers.
    static constexpr float half=130;
    // Room for the head on the side that the cat leaves by. It needs less on
    // the way home, facing the desk.
    static constexpr float outer=150;
    static float room(const Scene& scene,float outward,bool byRight) {
        // The seated tail lies on the left, whichever way the cat goes.
        const float seat=byRight?38.f:62.f;
        // Turning into the seat, the body swings past it and the head further.
        const float past=std::max(0.f,byRight?-scene.root.origin.x:scene.root.origin.x);
        float gone=ease(std::abs(scene.root.origin.x)/167),back=10+(byRight?124:101)*gone-1.3f*past;
        return back+(seat+(outer-seat)*gone-back)*outward;
    }
    static Point flat(Vec at) {
        auto p=Stage::onDesk(at),o=Stage::onDesk({});
        return {p.x-o.x,p.y-o.y};
    }
public:
    static constexpr int width=400,height=340;
    // Distance from the middle of the desk to the middle of the peeking cat.
    static constexpr float aside=236;
    Sill()=default;
    // `edge` is the top of the taskbar, or the bottom of a screen without one.
    Sill(Area window,Area monitor,int edge)
      :desk(window),screen(monitor),scale(window.width()/float(width)),bar(edge) {
        int middle=(desk.left+desk.right)/2;
        right=middle<(screen.left+screen.right)/2;
        int lo=screen.left+px(half);
        peek=std::clamp(middle+px(right?aside:-aside),lo,std::max(lo,screen.right-px(half)));
    }
    // A cat that already holds the bar does not slide along it with the desk.
    void stay(const Sill& before) {peek=before.peek;}
    bool byRight() const {return right;}
    int edge() const {return bar;}
    // From the floor beside the desk to the edge, in rig units.
    float drop() const {
        float floor=float(Stage::onDesk({154,0,55}).y);
        return ((bar-desk.top)/scale-floor)/(std::cos(Stage::deskLift)*Stage::deskZoom);
    }
    struct Place {
        Shot shot;
        int x=0,y=0;    // top left corner of the picture on the desktop
        bool cut=false; // hide what lies below the edge
    };
    // The picture moves with a jump instead of the cat in it, so a frame that
    // arrives late still shows the cat in the right place.
    Place at(const Scene& scene,const Workbench& cat) const {
        Place p;
        p.shot.layer=Shot::Cat;
        p.shot.empty=cat.unseen(scene);
        if(scene.perched) {
            p.x=peek-px(width/2);
            p.y=bar-px(Stage::edge);
            return p;
        }
        auto off=flat(Stage::beyond(scene.root.origin));
        float side=(cat.ontoRight()?1:-1)*room(scene,cat.outward(),cat.ontoRight());
        int dx=px(side)+px(float(off.x)),dy=px(float(off.y));
        p.x=desk.left+dx;p.y=desk.top+dy;
        p.shot.x=-dx/scale;p.shot.y=-dy/scale;
        p.cut=cat.aloft();
        return p;
    }
    Area picture(const Place& p) const {
        return trim({p.x,p.y,p.x+px(width),p.y+px(height)});
    }
    // Covers the walk, the jump and the peeking cat, but not the whole screen.
    Area bounds(bool byRight) const {
        // A long fall drifts further out while it is still in sight, and both
        // jumps clear the desk by a little.
        int reach=px(2*outer),middle=px(width/2);
        return trim({std::min(desk.left-(byRight?0:reach),peek-middle),std::min(desk.top-px(24),bar-px(Stage::edge)),
                     std::max(desk.right+(byRight?reach:0),peek+middle),
                     std::max(desk.bottom,bar+px(height-Stage::edge))});
    }
    // Nothing shows below the screen, where another one may continue.
    Area trim(Area a) const {
        a.bottom=std::max(a.top+1,std::min(a.bottom,std::max(screen.bottom,desk.bottom)));
        return a;
    }
    // The part of the cat above the taskbar that a click can reach.
    bool touches(const Place& p,int x,int y) const {
        float u=((x-p.x)/scale-200)/104,v=((y-p.y)/scale-154)/98;
        return y<bar && u*u+v*v<1;
    }
    // Close enough to play with the cat. The taskbar itself is for work.
    bool beside(const Place& p,int x,int y) const {
        float u=((x-p.x)/scale-200)/180,v=((y-p.y)/scale-154)/170;
        return y<bar && u*u+v*v<1;
    }
    // A point of the screen as seen from the peeking cat.
    Point gaze(int x,int y) const {
        auto along=[](float d,float reach) {return double(d/reach);};
        return {along(float(x-peek),std::max(1.f,.36f*screen.width())),
                along(float(y-bar)+90*scale,std::max(1.f,.55f*screen.height()))};
    }
};
} // namespace paw::npr
