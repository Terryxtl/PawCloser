#pragma once
#include <algorithm>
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

// Where the cat sits on each display it has been to. A spot is the bottom
// right corner of the window, as a fraction of the display, so it survives a
// change of resolution or scaling.
struct Perch {
    static constexpr int unit=10000;
    static constexpr size_t maxSpots=8;
    struct Spot {std::wstring screen;int x=unit,y=unit;};
    std::wstring home;        // the display the user last chose
    std::vector<Spot> spots;  // oldest first

    static int width(int percent,int dpi) {return (400*percent*dpi+4800)/9600;}
    static int height(int percent,int dpi) {return (340*percent*dpi+4800)/9600;}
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
        int right=screen.work.right-20*screen.dpi/96,bottom=screen.work.bottom-12*screen.dpi/96;
        for(auto& s:spots) if(s.screen==screen.id) {
            right=f.left+int((long long)(f.width())*s.x/unit);
            bottom=f.top+int((long long)(f.height())*s.y/unit);
        }
        // Hanging over an edge is fine. Getting lost behind one is not.
        right=std::clamp(right,f.left+w/2,f.right+w/2);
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
        spots.push_back({screen.id,part(window.right,f.left,f.width()),part(window.bottom,f.top,f.height())});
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
