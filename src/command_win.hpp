#pragma once
#include <windows.h>

namespace paw {
// Menu commands that belong to no other header. The settings panel uses the
// same numbers, so both take the same path through App::choose.
enum Command : UINT {
    Call=1,Return,Tap,Pass,Reset,Quit,SavePower,Measure,Report,
    SyncInput,ShowKeys,MusicDesk,OpenPanel,
    AutoGPU=20,FastGPU,LowGPU,SystemGPU,
    Small=30,Normal,Large,
    Preview=40,Spin,Front,Quarter,Profile,Back,Workbench3D,
    Cycle=50,Sit,Lie,Crawl,Stand,PauseMotion,
    StartCamera=110,StopCamera,Mirror,Purr,Device=120,Sensitivity=124,EnableGesture=130
};
} // namespace paw
