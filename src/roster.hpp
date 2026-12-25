#pragma once
#include "npr/breeds.hpp"
#include "text.hpp"
#include <algorithm>
#include <array>
#include <string>

namespace paw {
// Who works, in which order, and what they are called.
struct Roster {
    static constexpr int count=npr::breedCount,maxName=12;
    static constexpr int intervals[]={0,15,30,60,120}; // minutes, 0 is off
    int current=0;
    std::array<int,count> order{};
    std::array<bool,count> away{};  // sits out of timed changes
    std::array<std::wstring,count> names; // empty keeps the default
    int minutes=0;
    bool animated=true;
    unsigned volume=3; // quarter steps for calls and purring, 0 is mute
    Roster() {for(int i=0;i<count;i++) order[i]=i;}

    static bool timed(int value) {
        return std::find(std::begin(intervals),std::end(intervals),value)!=std::end(intervals);
    }
    static_assert(int(Text::PetTuxedo)-int(Text::BreedTuxedo)==count);
    static std::wstring breedName(int cat) {return tr(Text::BreedTuxedo+cat);}
    // Only the first cat has a name of its own out of the box.
    static std::wstring petName(int cat) {return cat?breedName(cat):std::wstring(tr(Text::PetTuxedo));}
    std::wstring name(int cat) const {return names[cat].empty()?petName(cat):names[cat];}
    // Drop anything that could break a menu, a tooltip or the settings file.
    static std::wstring tidy(const std::wstring& text) {
        std::wstring clean;
        for(wchar_t c:text) {
            bool space=c==L' ' || c==L'\t' || c==0x3000;
            if(space) {if(!clean.empty() && clean.back()!=L' ') clean+=L' ';}
            else if(c>=32 && c!=127 && c!=L'"' && c!=L'\\' && c!=L'&' && !(c>=0x80 && c<0xa0) &&
                    !(c>=0x200b && c<=0x200f) && !(c>=0x2028 && c<=0x202e) && c!=0xfeff) clean+=c;
        }
        if(clean.size()>size_t(maxName)) {
            clean.resize(maxName);
            // Never keep half of a surrogate pair.
            if(clean.back()>=0xd800 && clean.back()<0xdc00) clean.pop_back();
        }
        while(!clean.empty() && clean.back()==L' ') clean.pop_back();
        return clean;
    }
    void rename(int cat,const std::wstring& text) {
        names[cat]=tidy(text);
        if(names[cat]==petName(cat)) names[cat].clear();
    }
    int place(int cat) const {return int(std::find(order.begin(),order.end(),cat)-order.begin());}
    bool movable(int cat,int step) const {
        int to=place(cat)+step;
        return to>=0 && to<count;
    }
    void move(int cat,int step) {
        if(movable(cat,step)) std::swap(order[place(cat)],order[place(cat)+step]);
    }
    // The next cat on duty after this one, or -1 when nobody else is.
    int next(int cat) const {
        int at=place(cat);
        for(int i=1;i<count;i++) {
            int other=order[(at+i)%count];
            if(!away[other]) return other;
        }
        return -1;
    }
    bool valid() const {
        std::array<bool,count> seen{};
        for(int cat:order) {
            if(cat<0 || cat>=count || seen[cat]) return false;
            seen[cat]=true;
        }
        for(auto& n:names) if(n!=tidy(n)) return false;
        return current>=0 && current<count && timed(minutes) && volume<=4;
    }
};
// Counts only the time the cat is actually on screen.
class ShiftClock {
    double worked=0;
public:
    void restart() {worked=0;}
    bool tick(double seconds,int minutes) {
        if(!minutes) {worked=0;return false;}
        worked+=std::clamp(seconds,0.,1.);
        if(worked<minutes*60.) return false;
        worked=0;
        return true;
    }
};
} // namespace paw
