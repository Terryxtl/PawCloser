#pragma once
#include <windows.h>
#include <string>

namespace paw {
// The per-user list Windows runs at sign-in. The registry is the only record:
// the setting can also be changed from Task Manager.
class Startup {
    std::wstring run,approved;
    static constexpr const wchar_t* name=L"PawCloser";
public:
    explicit Startup(std::wstring root=L"Software\\Microsoft\\Windows\\CurrentVersion"):
        run(root+L"\\Run"),approved(root+L"\\Explorer\\StartupApproved\\Run") {}
    static std::wstring command() {
        std::wstring path(32768,L'\0');
        DWORD n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
        if(!n || n>=path.size()) return {};
        path.resize(n);
        return L"\""+path+L"\"";
    }
    bool enabled() const {
        auto wanted=command();
        std::wstring value(32768,L'\0');
        DWORD bytes=DWORD(value.size()*sizeof(wchar_t));
        if(wanted.empty() || RegGetValueW(HKEY_CURRENT_USER,run.c_str(),name,RRF_RT_REG_SZ,nullptr,value.data(),&bytes)) return false;
        value.resize(wcslen(value.c_str()));
        if(CompareStringOrdinal(value.c_str(),-1,wanted.c_str(),-1,TRUE)!=CSTR_EQUAL) return false;
        // Task Manager keeps the entry and marks it with an odd first byte.
        BYTE state[64]{};
        bytes=sizeof(state);
        return RegGetValueW(HKEY_CURRENT_USER,approved.c_str(),name,RRF_RT_REG_BINARY,nullptr,state,&bytes) || !(state[0]&1);
    }
    bool set(bool on) const {
        LSTATUS status;
        if(on) {
            auto value=command();
            if(value.empty()) return false;
            status=RegSetKeyValueW(HKEY_CURRENT_USER,run.c_str(),name,REG_SZ,value.c_str(),
                                   DWORD((value.size()+1)*sizeof(wchar_t)));
        } else status=RegDeleteKeyValueW(HKEY_CURRENT_USER,run.c_str(),name);
        if(status==ERROR_SUCCESS || (!on && status==ERROR_FILE_NOT_FOUND)) {
            RegDeleteKeyValueW(HKEY_CURRENT_USER,approved.c_str(),name);
            return true;
        }
        return false;
    }
};
} // namespace paw
