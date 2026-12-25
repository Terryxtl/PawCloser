#pragma once
#include "screens.hpp"
#include <windows.h>
#include <shellscalingapi.h>
#include <cwchar>

namespace paw {
inline Area area(const RECT& r) {return {r.left,r.top,r.right,r.bottom};}
inline std::vector<Screen> listScreens() {
    std::vector<Screen> found;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR monitor,HDC,LPRECT,LPARAM out)->BOOL {
        MONITORINFOEXW info{};
        info.cbSize=sizeof(info);
        if(!GetMonitorInfoW(monitor,&info)) return TRUE;
        Screen s;
        s.full=area(info.rcMonitor);
        s.work=area(info.rcWork);
        s.primary=(info.dwFlags&MONITORINFOF_PRIMARY)!=0;
        UINT x=96,y=96;
        if(SUCCEEDED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&x,&y)) && x>=48 && x<=960) s.dpi=int(x);
        // \\.\DISPLAY1 follows the port order. The interface path names the
        // panel and its connector, and only ever goes to the settings file.
        auto digits=std::wcspbrk(info.szDevice,L"0123456789");
        s.number=digits?int(std::wcstol(digits,nullptr,10)):0;
        DISPLAY_DEVICEW device{};
        device.cb=sizeof(device);
        s.id=EnumDisplayDevicesW(info.szDevice,0,&device,EDD_GET_DEVICE_INTERFACE_NAME) && *device.DeviceID?
             device.DeviceID:info.szDevice;
        std::replace(s.id.begin(),s.id.end(),L'\\',L'/');
        reinterpret_cast<std::vector<Screen>*>(out)->push_back(std::move(s));
        return TRUE;
    },reinterpret_cast<LPARAM>(&found));
    std::sort(found.begin(),found.end(),[](auto& a,auto& b){return a.number<b.number;});
    return found;
}
} // namespace paw
