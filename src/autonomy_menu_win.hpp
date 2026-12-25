#pragma once
#include "behavior.hpp"
#include "text.hpp"
#include <windows.h>

namespace paw {
enum class AutonomyCommand : unsigned {
    Toggle=3100,Approach,Quiet,Low=3104,Normal,High
};

inline void autonomyMenu(HMENU menu,const AutonomyOptions& options) {
    using Cmd=AutonomyCommand;
    auto root=CreatePopupMenu();
    if(!root) return;
    if(!AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(root),tr(Text::Autonomy))) {
        DestroyMenu(root);
        return;
    }
    auto toggle=[&](Cmd cmd,bool checked,const wchar_t* label) {
        AppendMenuW(root,MF_STRING|(checked?MF_CHECKED:0),unsigned(cmd),label);
    };
    toggle(Cmd::Toggle,options.enabled,tr(Text::AutonomyOn));
    toggle(Cmd::Approach,options.approach,tr(Text::AutonomyApproach));
    toggle(Cmd::Quiet,options.quiet,tr(Text::AutonomyQuiet));
    AppendMenuW(root,MF_SEPARATOR,0,nullptr);
    AppendMenuW(root,MF_STRING,unsigned(Cmd::Low),tr(Text::ActivityLow));
    AppendMenuW(root,MF_STRING,unsigned(Cmd::Normal),tr(Text::ActivityNormal));
    AppendMenuW(root,MF_STRING,unsigned(Cmd::High),tr(Text::ActivityHigh));
    CheckMenuRadioItem(root,unsigned(Cmd::Low),unsigned(Cmd::High),
                       unsigned(Cmd::Low)+options.frequency,MF_BYCOMMAND);
}

inline bool selectAutonomy(unsigned command,AutonomyOptions& options) {
    using Cmd=AutonomyCommand;
    if(command==unsigned(Cmd::Toggle)) options.enabled=!options.enabled;
    else if(command==unsigned(Cmd::Approach)) options.approach=!options.approach;
    else if(command==unsigned(Cmd::Quiet)) options.quiet=!options.quiet;
    else if(command>=unsigned(Cmd::Low) && command<=unsigned(Cmd::High))
        options.frequency=int(command-unsigned(Cmd::Low));
    else return false;
    return true;
}
} // namespace paw
