#pragma once
#include "npr/arcade.hpp"
#include <windows.h>
#include <xinput.h>

namespace paw {
class Gamepads {
    ULONGLONG retry[XUSER_MAX_COUNT]{};
public:
    static npr::PadState read(const XINPUT_GAMEPAD& g) {
        using npr::PadState;
        PadState state;
        auto& left=state.stick[0];
        left=PadState::axis(g.sThumbLX,g.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        state.stick[1]=PadState::axis(g.sThumbRX,g.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
        auto down=[&](WORD mask) {return int((g.wButtons&mask)!=0);};
        int x=down(XINPUT_GAMEPAD_DPAD_RIGHT)-down(XINPUT_GAMEPAD_DPAD_LEFT);
        int y=down(XINPUT_GAMEPAD_DPAD_UP)-down(XINPUT_GAMEPAD_DPAD_DOWN);
        if(!state.moving(0) && (x || y)) left=PadState::axis(x*32767.f,y*32767.f,0);
        left.y=float(down(XINPUT_GAMEPAD_LEFT_THUMB));
        state.stick[1].y=float(down(XINPUT_GAMEPAD_RIGHT_THUMB));
        auto pressure=[](BYTE trigger) {
            constexpr float start=XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
            return std::max(0.f,(trigger-start)/(255-start));
        };
        auto& b=state.button;
        b[PadState::A]=down(XINPUT_GAMEPAD_A);
        b[PadState::B]=down(XINPUT_GAMEPAD_B);
        b[PadState::X]=down(XINPUT_GAMEPAD_X);
        b[PadState::Y]=down(XINPUT_GAMEPAD_Y);
        b[PadState::LB]=down(XINPUT_GAMEPAD_LEFT_SHOULDER);
        b[PadState::RB]=down(XINPUT_GAMEPAD_RIGHT_SHOULDER);
        b[PadState::LT]=pressure(g.bLeftTrigger);
        b[PadState::RT]=pressure(g.bRightTrigger);
        b[PadState::Back]=down(XINPUT_GAMEPAD_BACK);
        b[PadState::Start]=down(XINPUT_GAMEPAD_START);
        b[PadState::Up]=down(XINPUT_GAMEPAD_DPAD_UP);
        b[PadState::Down]=down(XINPUT_GAMEPAD_DPAD_DOWN);
        b[PadState::Left]=down(XINPUT_GAMEPAD_DPAD_LEFT);
        b[PadState::Right]=down(XINPUT_GAMEPAD_DPAD_RIGHT);
        return state;
    }
    npr::PadState poll(ULONGLONG now) {
        for(DWORD i=0;i<XUSER_MAX_COUNT;i++) {
            if(now<retry[i]) continue;
            XINPUT_STATE state{};
            if(XInputGetState(i,&state)!=ERROR_SUCCESS) {retry[i]=now+2000;continue;}
            auto pad=read(state.Gamepad);
            if(pad.active()) return pad;
        }
        return {};
    }
};
} // namespace paw
