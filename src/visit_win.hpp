#pragma once
#include "npr/sill.hpp" // before windows.h, which defines near and far
#include "desktop_win.hpp"
#include "screens_win.hpp"

namespace paw {
// The taskbar under a visit. Its window follows an automatic hide, so the
// paws can keep hold of the edge while it slides.
class Taskbar {
    HMONITOR monitor=nullptr;
    HWND window=nullptr;
    ULONGLONG checked=0;
    static HWND find(HMONITOR on) {
        HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
        if(bar && MonitorFromWindow(bar,MONITOR_DEFAULTTONEAREST)==on) return bar;
        for(bar=nullptr;(bar=FindWindowExW(nullptr,bar,L"Shell_SecondaryTrayWnd",nullptr))!=nullptr;)
            if(MonitorFromWindow(bar,MONITOR_DEFAULTTONEAREST)==on) return bar;
        return nullptr;
    }
public:
    // A bar along the bottom gives its upper edge. Without one, or behind a
    // full-screen program, the cat holds on to the edge of the screen.
    static int edge(const Area& bar,const Area& screen,const Area& work,bool visible,bool covered) {
        if(covered) return screen.bottom;
        bool low=visible && bar.width()>=screen.width()/2 && bar.bottom>=screen.bottom &&
                 bar.top>screen.top+screen.height()/2;
        if(low) return std::min(bar.top,screen.bottom);
        return visible?screen.bottom:work.bottom;
    }
    // The desktop, the start menu and the task view also span a screen, but
    // leave the taskbar on it.
    static bool hiddenBy(HWND front,const RECT& screen) {
        if(!coveredBy(front,screen)) return false;
        DWORD shell=0,owner=0;
        GetWindowThreadProcessId(GetShellWindow(),&shell);
        GetWindowThreadProcessId(front,&owner);
        wchar_t name[64]{};
        GetClassNameW(front,name,64);
        return owner!=shell && std::wcscmp(name,L"Windows.UI.Core.CoreWindow");
    }
    HWND on(HMONITOR next) {
        auto now=GetTickCount64();
        if(next!=monitor || now-checked>=1000 || !IsWindow(window)) {
            monitor=next;checked=now;
            window=find(next);
        }
        return window;
    }
    int edge(const MONITORINFO& info,bool covered) const {
        RECT bar{};
        bool visible=window && IsWindowVisible(window) && GetWindowRect(window,&bar);
        return edge(area(bar),area(info.rcMonitor),area(info.rcWork),visible,covered);
    }
};

// Carries the cat to the taskbar and back above every other window. Clicks go
// through it, except on the head of a peeking cat.
class VisitWindow {
    HWND window=nullptr;
    Area spot{};
    bool shown=false,open=false;
    ULONGLONG raised=0;
    static LRESULT CALLBACK dispatch(HWND h,UINT msg,WPARAM w,LPARAM l) {
        switch(msg) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_NCHITTEST: return HTCLIENT;
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONUP: PostMessageW(GetWindow(h,GW_OWNER),poke,0,0);return 0;
        case WM_RBUTTONUP: PostMessageW(GetWindow(h,GW_OWNER),WM_RBUTTONUP,0,0);return 0;
        }
        return DefWindowProcW(h,msg,w,l);
    }
public:
    static constexpr UINT poke=WM_APP+3; // sent to the owner for a click on the cat
    HWND handle() const {return window;}
    bool visible() const {return shown;}
    const Area& region() const {return spot;}
    bool create(HWND owner) {
        if(window) return true;
        auto instance=reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(owner,GWLP_HINSTANCE));
        WNDCLASSW wc{};
        wc.lpfnWndProc=dispatch;wc.hInstance=instance;
        wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32649));wc.lpszClassName=L"PawCloserVisit";
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
        window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_NOREDIRECTIONBITMAP,
                               wc.lpszClassName,L"",WS_POPUP,0,0,1,1,owner,nullptr,instance,nullptr);
        if(window && !setTransparent(window,true)) destroy();
        return window!=nullptr;
    }
    // Move only when the picture would leave the window. A move and the
    // picture inside it may reach the screen one frame apart.
    void cover(const Area& picture,const Area& whole) {
        if(spot.left<=picture.left && spot.top<=picture.top && spot.right>=picture.right && spot.bottom>=picture.bottom) return;
        spot={std::min(whole.left,picture.left),std::min(whole.top,picture.top),
              std::max(whole.right,picture.right),std::max(whole.bottom,picture.bottom)};
        SetWindowPos(window,nullptr,spot.left,spot.top,spot.width(),spot.height(),
                     SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_NOACTIVATE);
    }
    void show() {
        if(shown) return;
        shown=true;
        SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW);
    }
    void hide() {
        if(!shown) return;
        reach(false);
        ShowWindow(window,SW_HIDE);
        shown=false;spot={};
    }
    void reach(bool on) {
        if(open!=on && setTransparent(window,!on)) open=on;
    }
    // Clicking the taskbar raises it above the paws. Go back just above it and
    // stay below menus and flyouts that opened meanwhile.
    void keepAbove(HWND bar) {
        auto now=GetTickCount64();
        if(!shown || !bar || now-raised<250) return;
        raised=now;
        int n=0;
        for(HWND h=GetWindow(window,GW_HWNDPREV);h && n<400;h=GetWindow(h,GW_HWNDPREV),++n) if(h==bar) {
            HWND over=GetWindow(bar,GW_HWNDPREV);
            SetWindowPos(window,over?over:HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
            return;
        }
    }
    void destroy() {
        if(window) DestroyWindow(window);
        window=nullptr;shown=open=false;spot={};
    }
};
} // namespace paw
