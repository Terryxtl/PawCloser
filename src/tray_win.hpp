#pragma once
#include "format_win.hpp"
#include <windows.h>
#include <shellapi.h>
#include <cwchar>
#include <string>

namespace paw {
// The notification area icon, its tip and its balloon.
class TrayIcon {
    NOTIFYICONDATAW icon{};
public:
    void add(HWND owner,UINT message) {
        icon.cbSize=sizeof(icon); icon.hWnd=owner; icon.uID=1;
        icon.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
        icon.uCallbackMessage=message;
        icon.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        wcscpy_s(icon.szTip,L"PawCloser");
        Shell_NotifyIconW(NIM_ADD,&icon);
    }
    bool update(bool warning,const std::wstring& tip) {
        icon.hIcon=LoadIconW(nullptr,warning?IDI_WARNING:IDI_APPLICATION);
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
