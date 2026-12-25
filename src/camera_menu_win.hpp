#pragma once
#include "vision_stats_win.hpp"
#include "command_win.hpp"
#include "audio_menu_win.hpp"
#include <windows.h>
#include <string>

namespace paw {
// quiet greys out starting while the cat is hidden or the machine sleeps.
// The device and the pair gesture are fixed while the camera runs.
inline void cameraMenu(HMENU root,bool options,const VisionOptions& vision,bool active,bool quiet,bool audible) {
    if(active) AppendMenuW(root,MF_STRING,StopCamera,tr(Text::CameraStop));
    else AppendMenuW(root,quiet?MF_GRAYED:MF_STRING,StartCamera,tr(Text::CameraStart));
    auto opts=options?DeskAudio::submenu(root,tr(Text::GestureOptions)):nullptr;
    if(!opts) return;
    auto toggle=[&](UINT id,const wchar_t* label,bool on) {
        AppendMenuW(opts,on?MF_CHECKED:MF_STRING,id,label);
    };
    auto devices=DeskAudio::submenu(opts,(std::wstring(tr(Text::DeviceNumber))+(active?tr(Text::StopFirst):L"")).c_str());
    if(devices) {
        for(UINT i=0;i<4;i++) AppendMenuW(devices,active?MF_GRAYED:MF_STRING,
                                           Device+i,std::to_wstring(i).c_str());
        CheckMenuRadioItem(devices,Device,Device+3,Device+vision.device,MF_BYCOMMAND);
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
