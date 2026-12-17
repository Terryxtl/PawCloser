#pragma once
#include <algorithm>
#include <vector>
namespace paw {
enum class GPU { Discrete, Integrated, Unknown };
enum class Preference { Auto, Discrete, Integrated, System };
struct Adapter {
    unsigned index;
    GPU type;
    bool software;
};
inline std::vector<Adapter> order(std::vector<Adapter> list,Preference preference,
                                  bool batterySaver,bool battery,int lost=-1) {
    list.erase(std::remove_if(list.begin(),list.end(),[](Adapter a){return a.software;}),list.end());
    bool low=preference==Preference::Integrated ||
             (preference==Preference::Auto && batterySaver && battery);
    auto rank=[&](Adapter a){
        if(int(a.index)==lost) return 4;
        if(preference==Preference::System) return 0;
        if(a.type==GPU::Unknown) return 1;
        return (a.type==GPU::Integrated)==low?0:2;
    };
    std::stable_sort(list.begin(),list.end(),[&](Adapter a,Adapter b){return rank(a)<rank(b);});
    return list;
}
}
