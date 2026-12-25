#pragma once
#include "text.hpp"
#include <windows.h>
#include <commdlg.h>
#include <algorithm>
#include <string>
#include <vector>

namespace paw {
inline std::wstring windowImage(HWND window) {
    DWORD id=0;
    if(!GetWindowThreadProcessId(window,&id) || !id) return {};
    std::wstring path(32768,L'\0');
    DWORD count=DWORD(path.size());
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,id);
    if(!process) return {};
    BOOL ok=QueryFullProcessImageNameW(process,0,path.data(),&count);
    CloseHandle(process);
    if(!ok) return {};
    path.resize(count);
    return path;
}

struct FullscreenRules {
    static constexpr UINT maxApps=16;
    enum Command : UINT { Off=80,All,Selected,Add,Remove,End=Remove+maxApps };
    UINT mode=Off;
    std::vector<std::wstring> apps;

    bool contains(const std::wstring& path) const {
        return std::any_of(apps.begin(),apps.end(),[&](const auto& app) {
            return CompareStringOrdinal(app.c_str(),-1,path.c_str(),-1,TRUE)==CSTR_EQUAL;
        });
    }
    bool add(const std::wstring& path) {
        if(apps.size()>=maxApps || path.size()<5 || path.size()>=32768 ||
           _wcsicmp(path.c_str()+path.size()-4,L".exe") ||
           path.find_first_of(L"\"/")!=path.npos ||
           std::any_of(path.begin(),path.end(),[](wchar_t c){return c<32 || c==127;}) ||
           (path.substr(1,2)!=L":\\" && path.substr(0,2)!=L"\\\\") ||
           contains(path)) return false;
        apps.push_back(path);
        return true;
    }
    // Evaluate the same window whose client rectangle was checked. Neither
    // disabled nor all-app mode needs to inspect any process.
    bool matches(HWND window) const {
        return mode==All || (mode==Selected && contains(windowImage(window)));
    }
    void menu(HMENU parent) const {
        HMENU root=CreatePopupMenu();
        if(!root) return;
        const wchar_t* title=mode==All?tr(Text::FullscreenAll):
                             mode==Selected?tr(Text::FullscreenSome):tr(Text::FullscreenOff);
        if(!AppendMenuW(parent,MF_POPUP,reinterpret_cast<UINT_PTR>(root),title)) {
            DestroyMenu(root);
            return;
        }
        AppendMenuW(root,MF_STRING,Off,tr(Text::Off));
        AppendMenuW(root,MF_STRING,All,tr(Text::ScopeAll));
        AppendMenuW(root,apps.empty()?MF_GRAYED:MF_STRING,Selected,tr(Text::ScopeSome));
        CheckMenuRadioItem(root,Off,Selected,mode,MF_BYCOMMAND);
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        AppendMenuW(root,apps.size()==maxApps?MF_GRAYED:MF_STRING,Add,tr(Text::AppAdd));
        if(!apps.empty()) AppendMenuW(root,MF_GRAYED,0,tr(Text::AppRemoveHint));
        for(UINT i=0;i<apps.size();i++) {
            std::wstring label;
            for(auto c:apps[i]) {
                if(c==L'&') label+=c;
                label+=c;
            }
            AppendMenuW(root,MF_STRING,Remove+i,label.c_str());
        }
    }
    void select(HWND host,UINT cmd) {
        if(cmd==Add) {
            std::wstring path(32768,L'\0');
            OPENFILENAMEW pick{};
            pick.lStructSize=sizeof(pick);
            pick.hwndOwner=host;
            pick.lpstrTitle=tr(Text::AppPickTitle);
            auto filter=std::wstring(tr(Text::AppPickFilter))+L" (*.exe)"+std::wstring(L"\0*.exe\0",7);
            pick.lpstrFilter=filter.c_str();
            pick.lpstrFile=path.data();
            pick.nMaxFile=DWORD(path.size());
            pick.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
            if(!GetOpenFileNameW(&pick)) {
                if(CommDlgExtendedError()) MessageBoxW(host,tr(Text::AppPickFailed),L"PawCloser",MB_ICONWARNING);
                return;
            }
            path.resize(wcslen(path.c_str()));
            if(contains(path) || add(path)) mode=Selected;
            else MessageBoxW(host,tr(Text::AppInvalid),L"PawCloser",MB_ICONWARNING);
        } else if(cmd==Off || cmd==All || (cmd==Selected && !apps.empty())) mode=cmd;
        else if(cmd>=Remove && cmd-Remove<apps.size()) {
            apps.erase(apps.begin()+(cmd-Remove));
            if(apps.empty() && mode==Selected) mode=Off;
        }
    }
};
} // namespace paw
