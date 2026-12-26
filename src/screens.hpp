#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace paw {
struct Area {
    int left=0,top=0,right=0,bottom=0;
    int width() const {return right-left;}
    int height() const {return bottom-top;}
    bool operator==(const Area& o) const {return left==o.left && top==o.top && right==o.right && bottom==o.bottom;}
};
// Physical pixels in the shared desktop space. Coordinates may be negative.
struct Screen {
    std::wstring id;          // survives restarts and replugging
    int number=0;
    Area full,work;
    int dpi=96;
    bool primary=false;
};

// Sizes of the cat in percent.
struct CatScale {
    static constexpr int least=40,most=200,step=10,count=(most-least)/step+1;
    static constexpr int at(int i) {return least+i*step;}
    static constexpr bool valid(int percent) {return percent>=least && percent<=most && (percent-least)%step==0;}
};

// Where the cat sits on each display it has been to. A spot is the right end
// of the desk and the bottom of the window, as a fraction of the display, so it
// survives a change of resolution or scaling. The window reaches further right
// than the desk, to have room for a lying cat.
struct Perch {
    static constexpr int unit=10000;
    static constexpr size_t maxSpots=8;
    struct Spot {std::wstring screen;int x=unit,y=unit;};
    std::wstring home;        // the display the user last chose
    std::vector<Spot> spots;  // oldest first

    // The picture has 400 x 340 units. At 100% a unit is .85 logical pixels.
    static int width(int percent,int dpi) {return (340*percent*dpi+4800)/9600;}
    static int height(int percent,int dpi) {return (289*percent*dpi+4800)/9600;}
    // What a window of this width has to the right of the desk.
    static constexpr int desk=310;
    static int spare(int width) {return (width*(400-desk)+200)/400;}
    static bool validId(const std::wstring& id) {
        return !id.empty() && id.size()<=200 && std::none_of(id.begin(),id.end(),[](wchar_t c) {
            return c<32 || c==L'"' || c==L'\\' || c==127;
        });
    }
    bool valid() const {
        if(spots.size()>maxSpots || (!home.empty() && !validId(home))) return false;
        for(size_t i=0;i<spots.size();i++) {
            auto& s=spots[i];
            if(!validId(s.screen) || s.x<0 || s.x>unit || s.y<0 || s.y>unit) return false;
            for(size_t j=0;j<i;j++) if(spots[j].screen==s.screen) return false;
        }
        return true;
    }
    // An unplugged home is remembered. The cat waits on the primary display
    // and goes back when it returns.
    const Screen* choose(const std::vector<Screen>& screens) const {
        const Screen* fallback=screens.empty()?nullptr:&screens[0];
        for(auto& s:screens) {
            if(!home.empty() && s.id==home) return &s;
            if(s.primary) fallback=&s;
        }
        return fallback;
    }
    Area settle(const Screen& screen,int percent) const {
        const auto& f=screen.full;
        int w=width(percent,screen.dpi),h=height(percent,screen.dpi);
        int end=screen.work.right-20*screen.dpi/96,bottom=screen.work.bottom-12*screen.dpi/96;
        for(auto& s:spots) if(s.screen==screen.id) {
            end=f.left+int(((long long)(f.width())*s.x+unit/2)/unit);
            bottom=f.top+int(((long long)(f.height())*s.y+unit/2)/unit);
        }
        // Hanging over an edge is fine. Getting lost behind one is not. On the
        // right the desk stops at the edge.
        int right=std::clamp(end+spare(w),f.left+w/2,f.right+spare(w));
        bottom=std::clamp(bottom,f.top+h/2,f.bottom+h/2);
        return {right-w,bottom-h,right,bottom};
    }
    void forget(const std::wstring& id) {
        spots.erase(std::remove_if(spots.begin(),spots.end(),[&](auto& s){return s.screen==id;}),spots.end());
    }
    void keep(const Screen& screen,const Area& window) {
        if(!validId(screen.id)) return;
        const auto& f=screen.full;
        auto part=[](int at,int from,int size) {
            return int(std::clamp(((long long)(at-from)*unit+size/2)/std::max(1,size),0LL,(long long)unit));
        };
        forget(screen.id);
        if(spots.size()==maxSpots) spots.erase(spots.begin());
        spots.push_back({screen.id,part(window.right-spare(window.width()),f.left,f.width()),part(window.bottom,f.top,f.height())});
        home=screen.id;
    }
    static const Screen* under(const std::vector<Screen>& screens,int x,int y) {
        const Screen* best=nullptr;
        long long nearest=0;
        for(auto& s:screens) {
            long long dx=std::max({s.full.left-x,0,x-s.full.right+1}),dy=std::max({s.full.top-y,0,y-s.full.bottom+1});
            long long d=dx*dx+dy*dy;
            if(!best || d<nearest) {best=&s;nearest=d;}
        }
        return best;
    }
};
// A lying cat reaches further right than the desk. At the edge of the display
// the window makes room for it and comes back afterwards.
class Lean {
    double shift=0,speed=0;
public:
    // How far a window at `seat` has to move for the picture to end at `edge`.
    // The last ten units in use are margin and the tips of the whiskers.
    static int need(const Area& seat,float right,int edge) {
        return seat.left+int(std::lround((right-10)*seat.width()/400))-edge;
    }
    int pixels() const {return int(std::lround(shift));}
    void rest(int at) {shift=std::max(0,at);speed=0;}
    // Critically damped. Returns whether it is still on its way.
    bool follow(int need,double dt) {
        constexpr double rate=9;
        const double goal=std::max(0,need),step=std::clamp(dt,0.,.1);
        const double off=shift-goal,push=(speed+rate*off)*step,fade=std::exp(-rate*step);
        speed=(speed-rate*push)*fade;
        shift=goal+(off+push)*fade;
        if(std::abs(shift-goal)>=.3 || std::abs(speed)>=3) return true;
        shift=goal;speed=0;
        return false;
    }
};
// Resize a window under a moving pointer without letting go of the same
// point of the cat. The pointer picks the display, so a window that grows
// across the boundary cannot flip back and forth.
inline Area regrip(const Area& window,int x,int y,int w,int h) {
    auto along=[](int at,int from,int size,int to) {
        return at-int((long long)(at-from)*to/std::max(1,size));
    };
    int left=along(x,window.left,window.width(),w),top=along(y,window.top,window.height(),h);
    return {left,top,left+w,top+h};
}
} // namespace paw
