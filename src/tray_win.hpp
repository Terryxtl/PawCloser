#pragma once
#include "format_win.hpp"
#include "icons/icons.h"
#include <windows.h>
#include <shellapi.h>
#include <cwchar>
#include <string>

namespace paw {
// The shell sends UP, DBLCLK, UP for a double-click. Defer only the
// position reset. The camera warning must still stop capture immediately.
struct TrayClicks {
    enum Action { None, Wait, ResetPosition, StopCapture, ShowPanel, ShowMenu };
    bool pending=false,ignoreRelease=false;

    Action receive(LPARAM message,bool capturing) {
        switch(message) {
        case WM_LBUTTONDOWN:
            ignoreRelease=false;
            break;
        case WM_LBUTTONDBLCLK:
            pending=false;
            ignoreRelease=true;
            return ShowPanel;
        case WM_LBUTTONUP:
            if(ignoreRelease) {ignoreRelease=false;break;}
            pending=!capturing;
            return capturing?StopCapture:Wait;
        case WM_RBUTTONUP:
            pending=false;
            return ShowMenu;
        }
        return None;
    }
    Action expire() {
        if(!pending) return None;
        pending=false;
        return ResetPosition;
    }
};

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
