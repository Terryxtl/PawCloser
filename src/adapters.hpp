#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <cwchar>
#include <string>
#include <vector>
namespace paw {
enum class GPU { Discrete, Integrated, Unknown };
enum class Preference { Auto, Discrete, Integrated, System };
using AdapterId=std::uint64_t;
struct Adapter {
    unsigned index;
    GPU type;
    bool software;
    AdapterId id=0;
};
inline std::wstring adapterKey(AdapterId id) {
    wchar_t key[17]{};
    std::swprintf(key,17,L"%08X%08X",unsigned(id>>32),unsigned(id));
    return key;
}
inline const wchar_t* architecture(GPU type) {
    return type==GPU::Integrated?L"UMA":type==GPU::Discrete?L"non-UMA":L"unknown";
}
inline GPU preferredGPU(Preference pref,bool saver,bool battery) {
    if(pref==Preference::System) return GPU::Unknown;
    return pref==Preference::Integrated || (pref==Preference::Auto && saver && battery)
        ?GPU::Integrated:GPU::Discrete;
}
inline std::vector<Adapter> order(std::vector<Adapter> list,Preference preference,
                                  bool batterySaver,bool battery,std::optional<AdapterId> lost={}) {
    list.erase(std::remove_if(list.begin(),list.end(),[](Adapter a){return a.software;}),list.end());
    auto target=preferredGPU(preference,batterySaver,battery);
    auto rank=[&](Adapter a){
        // DXGI indices can change when re-enumerating after a device loss.
        if(lost && a.id==*lost) return 3;
        if(preference==Preference::System) return 0;
        if(a.type==GPU::Unknown) return 1;
        return a.type==target?0:2;
    };
    std::stable_sort(list.begin(),list.end(),[&](Adapter a,Adapter b){return rank(a)<rank(b);});
    return list;
}
}
