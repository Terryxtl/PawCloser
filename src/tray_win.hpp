#pragma once
#include "format_win.hpp"
#include "icons/icons.h"
#include <windows.h>
#include <shellapi.h>
#include <cwchar>
#include <string>

namespace paw {
// The notification area icon, its tip and its balloon.
class TrayIcon {
    NOTIFYICONDATAW icon{};
    HICON normal=nullptr;
public:
    void add(HWND owner,UINT message) {
        icon.cbSize=sizeof(icon); icon.hWnd=owner; icon.uID=1;
        icon.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
        icon.uCallbackMessage=message;
        normal=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDI_PAW_TRAY),
            IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
        if(!normal) normal=LoadIconW(nullptr,IDI_APPLICATION);
        icon.hIcon=normal;
        wcscpy_s(icon.szTip,L"PawCloser");
        Shell_NotifyIconW(NIM_ADD,&icon);
    }
    bool update(bool warning,const std::wstring& tip) {
        icon.hIcon=warning?LoadIconW(nullptr,IDI_WARNING):normal;
        copyText(icon.szTip,tip);
        return Shell_NotifyIconW(NIM_MODIFY,&icon)!=FALSE;
    }
    void warn(const std::wstring& title,const std::wstring& body) {
        icon.uFlags|=NIF_INFO;
        icon.dwInfoFlags=NIIF_WARNING;
        copyText(icon.szInfoTitle,title);
        copyText(icon.szInfo,body);
        Shell_NotifyIconW(NIM_MODIFY,&icon);
        icon.uFlags&=~NIF_INFO;
    }
    void remove() {Shell_NotifyIconW(NIM_DELETE,&icon);}
};
} // namespace paw
