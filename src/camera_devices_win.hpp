#pragma once
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <wrl/client.h>
#include <algorithm>
#include <string>
#include <vector>

namespace paw {
struct CameraDevice {
    std::wstring name,link;
    int id=-1;
};

// Preserve the exact order used by both capture workers. Reading activation
// attributes does not activate a source or start a stream.
inline std::vector<CameraDevice> listCameras() {
    // Media Foundation is optional on Windows N. Keep the desktop usable
    // even if the media components are not installed.
    struct Module {
        HMODULE handle;
        ~Module() {if(handle) FreeLibrary(handle);}
    };
    Module platform{LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)};
    Module media{LoadLibraryExW(L"mf.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)};
    if(!platform.handle || !media.handle) return {};
    auto start=reinterpret_cast<decltype(&MFStartup)>(GetProcAddress(platform.handle,"MFStartup"));
    auto stop=reinterpret_cast<decltype(&MFShutdown)>(GetProcAddress(platform.handle,"MFShutdown"));
    auto create=reinterpret_cast<decltype(&MFCreateAttributes)>(GetProcAddress(platform.handle,"MFCreateAttributes"));
    auto enumerate=reinterpret_cast<decltype(&MFEnumDeviceSources)>(GetProcAddress(media.handle,"MFEnumDeviceSources"));
    if(!start || !stop || !create || !enumerate || FAILED(start(MF_VERSION,MFSTARTUP_LITE))) return {};
    struct Shutdown { decltype(&MFShutdown) run; ~Shutdown() {run();} } shutdown{stop};
    Microsoft::WRL::ComPtr<IMFAttributes> attrs;
    struct Sources {
        IMFActivate** items{};
        UINT32 count{};
        ~Sources() {
            for(UINT32 i=0;i<count;++i) items[i]->Release();
            CoTaskMemFree(items);
        }
    } sources;
    if(FAILED(create(&attrs,1)) ||
       FAILED(attrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID)) ||
       FAILED(enumerate(attrs.Get(),&sources.items,&sources.count))) return {};
    std::vector<CameraDevice> result;
    for(UINT32 i=0;i<sources.count;++i) {
        auto read=[&](REFGUID key) {
            wchar_t* value=nullptr;
            if(FAILED(sources.items[i]->GetAllocatedString(key,&value,nullptr))) return std::wstring{};
            std::wstring text(value);
            CoTaskMemFree(value);
            return text;
        };
        result.push_back({read(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME),
                          read(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK)});
    }
    return result;
}

// Panel requests use session IDs, never a potentially stale capture index.
struct CameraList {
    std::vector<CameraDevice> items;
    int next=0;
    int index(int id) const {
        for(size_t i=0;i<items.size();++i) if(items[i].id==id) return int(i);
        return -1;
    }
    void refresh(std::vector<CameraDevice> found,int& selected,const wchar_t* fallback) {
        for(size_t i=0;i<found.size();++i) {
            auto& d=found[i];
            if(d.link.empty()) d.link=L"index:"+std::to_wstring(i)+L":"+d.name;
            if(d.name.empty()) d.name=fallback;
            auto old=std::find_if(items.begin(),items.end(),[&](const auto& x){return x.link==d.link;});
            d.id=old==items.end()?next++:old->id;
        }
        for(size_t i=found.size();i>0;--i) {
            auto& name=found[i-1].name;
            int n=int(std::count_if(found.begin(),found.begin()+i,[&](const auto& x){return x.name==name;}));
            if(n>1) name+=L" ("+std::to_wstring(n)+L")";
        }
        items=std::move(found);
        if(index(selected)<0) selected=items.empty()?-1:items.front().id;
    }
};
} // namespace paw
