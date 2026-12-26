#pragma once
#include "vision_stats_win.hpp"
#include "command_win.hpp"
#include "camera_devices_win.hpp"
#include "audio_menu_win.hpp"
#include <windows.h>
#include <string>

namespace paw {
// quiet greys out starting while the cat is hidden or the machine sleeps.
// The device and the pair gesture are fixed while the camera runs.
inline void cameraMenu(HMENU root,bool options,const VisionOptions& vision,const CameraList& cameras,bool active,bool quiet,bool audible) {
    if(active) AppendMenuW(root,MF_STRING,StopCamera,tr(Text::CameraStop));
    else AppendMenuW(root,quiet || cameras.items.empty()?MF_GRAYED:MF_STRING,StartCamera,tr(Text::CameraStart));
    auto opts=options?DeskAudio::submenu(root,tr(Text::GestureOptions)):nullptr;
    if(!opts) return;
    auto toggle=[&](UINT id,const wchar_t* label,bool on) {
        AppendMenuW(opts,on?MF_CHECKED:MF_STRING,id,label);
    };
    auto devices=DeskAudio::submenu(opts,(std::wstring(tr(Text::CameraSource))+(active?tr(Text::StopFirst):L"")).c_str());
    if(devices) {
        if(cameras.items.empty()) AppendMenuW(devices,MF_GRAYED,0,tr(Text::NoCamera));
        for(UINT i=0;i<cameras.items.size();i++) {
            const auto& d=cameras.items[i];
            std::wstring label;
            for(auto c:d.name) {if(c==L'&') label+=c;label+=c;}
            AppendMenuW(devices,(active?MF_GRAYED:MF_STRING)|(d.id==vision.device?MF_CHECKED:0),
                        Device+i,label.c_str());
        }
    }
    auto levels=DeskAudio::submenu(opts,tr(Text::Sensitivity));
    if(levels) {
        for(UINT i=0;i<3;i++) AppendMenuW(levels,MF_STRING,Sensitivity+i,tr(Text::Low+int(i)));
        CheckMenuRadioItem(levels,Sensitivity,Sensitivity+2,Sensitivity+vision.sensitivity,MF_BYCOMMAND);
    }
    toggle(Mirror,tr(Text::Mirror),vision.mirror);
    if(audible) toggle(Purr,tr(Text::PurrOnPet),vision.purr);
    AppendMenuW(opts,MF_SEPARATOR,0,nullptr);
    for(UINT i=1;i<gestureCount;i++) {
        if(i==UINT(Gesture::Heart) && active) {
            AppendMenuW(opts,MF_GRAYED|(vision.enabled[i]?MF_CHECKED:0),
                        EnableGesture+i,(std::wstring(gestureName(i))+tr(Text::StopFirst)).c_str());
        } else toggle(EnableGesture+i,gestureName(i),vision.enabled[i]);
    }
}
} // namespace paw
