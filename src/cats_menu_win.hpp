#pragma once
#include "roster.hpp"
#include "audio_menu_win.hpp"
#include <vector>

namespace paw {
struct CatCommand {
    enum Item : UINT { Now, Join, Earlier, Later, Rename, Hear, Items=8 };
    static constexpr UINT first=4000,interval=first+Items*Roster::count,
        animated=interval+8,volume=animated+1,end=volume+5;
};
inline std::wstring catLabel(const Roster& roster,int cat) {
    std::wstring name=roster.name(cat),breed=Roster::breedName(cat);
    return name==breed?name:name+L" · "+breed;
}
// Cats are listed in the order they take over.
inline void catsMenu(HMENU parent,const Roster& roster,int resident,bool changing,bool quiet=false) {
    using C=CatCommand;
    auto root=DeskAudio::submenu(parent,tr(Text::Cats));
    if(!root) return;
    for(int cat:roster.order) {
        UINT base=C::first+UINT(cat)*C::Items;
        auto item=DeskAudio::submenu(root,catLabel(roster,cat).c_str());
        if(!item) continue;
        if(cat==resident) CheckMenuItem(root,UINT(GetMenuItemCount(root)-1),MF_BYPOSITION|MF_CHECKED);
        else if(!changing) AppendMenuW(item,MF_STRING,base+C::Now,tr(Text::CatNow));
        AppendMenuW(item,MF_STRING|(roster.away[cat]?0:MF_CHECKED),base+C::Join,tr(Text::CatJoin));
        if(roster.movable(cat,-1)) AppendMenuW(item,MF_STRING,base+C::Earlier,tr(Text::MoveUp));
        if(roster.movable(cat,1)) AppendMenuW(item,MF_STRING,base+C::Later,tr(Text::MoveDown));
        AppendMenuW(item,MF_STRING,base+C::Rename,tr(Text::RenameItem));
        if(roster.volume && !quiet) AppendMenuW(item,MF_STRING,base+C::Hear,tr(Text::HearCat));
    }
    AppendMenuW(root,MF_SEPARATOR,0,nullptr);
    auto times=DeskAudio::submenu(root,tr(Text::Shifts));
    if(times) {
        const wchar_t* names[]={tr(Text::Off),tr(Text::Every15),tr(Text::Every30),tr(Text::Every60),tr(Text::Every120)};
        static_assert(std::size(names)==std::size(Roster::intervals));
        UINT chosen=0;
        for(UINT i=0;i<std::size(names);i++) {
            AppendMenuW(times,MF_STRING,C::interval+i,names[i]);
            if(Roster::intervals[i]==roster.minutes) chosen=i;
        }
        CheckMenuRadioItem(times,C::interval,C::interval+UINT(std::size(names))-1,C::interval+chosen,MF_BYCOMMAND);
    }
    AppendMenuW(root,MF_STRING|(roster.animated?MF_CHECKED:0),C::animated,tr(Text::ShiftAnimation));
    auto levels=DeskAudio::submenu(root,tr(Text::CatVolume));
    if(!levels) return;
    const wchar_t* steps[]={tr(Text::Mute),L"25%",L"50%",L"75%",L"100%"};
    for(UINT i=0;i<5;i++) AppendMenuW(levels,MF_STRING,C::volume+i,steps[i]);
    CheckMenuRadioItem(levels,C::volume,C::volume+4,C::volume+roster.volume,MF_BYCOMMAND);
}

// A one-line prompt built in memory. Returns false when dismissed.
class RenamePrompt {
    std::wstring text;
    static INT_PTR CALLBACK proc(HWND dialog,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_INITDIALOG) {
            SetWindowLongPtrW(dialog,DWLP_USER,l);
            auto self=reinterpret_cast<RenamePrompt*>(l);
            SendDlgItemMessageW(dialog,edit,EM_SETLIMITTEXT,Roster::maxName,0);
            SetDlgItemTextW(dialog,edit,self->text.c_str());
            SendDlgItemMessageW(dialog,edit,EM_SETSEL,0,-1);
            SetFocus(GetDlgItem(dialog,edit));
            return FALSE;
        }
        if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
            auto self=reinterpret_cast<RenamePrompt*>(GetWindowLongPtrW(dialog,DWLP_USER));
            // A default name can be longer than the limit for a typed one.
            wchar_t value[64]{};
            GetDlgItemTextW(dialog,edit,value,64);
            self->text=value;
            EndDialog(dialog,IDOK);
            return TRUE;
        }
        if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL) {EndDialog(dialog,IDCANCEL);return TRUE;}
        return FALSE;
    }
public:
    static constexpr WORD edit=100;
    static std::vector<WORD> layout(const std::wstring& title) {
        std::vector<WORD> out;
        auto word=[&](unsigned v){out.push_back(WORD(v));};
        auto dword=[&](DWORD v){word(LOWORD(v));word(HIWORD(v));};
        auto string=[&](const std::wstring& s){for(wchar_t c:s) word(c);word(0);};
        dword(WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER);
        dword(WS_EX_TOPMOST);
        word(3);                             // controls
        word(0);word(0);word(170);word(52);  // dialog units
        word(0);word(0);string(title);
        word(9);string(L"Segoe UI");
        auto control=[&](DWORD style,int x,int y,int w,int h,WORD id,WORD kind,const wchar_t* label) {
            if(out.size()&1) word(0);
            dword(style|WS_CHILD|WS_VISIBLE);dword(0);
            word(x);word(y);word(w);word(h);word(id);
            word(0xffff);word(kind);string(label);word(0);
        };
        control(WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,8,9,154,13,edit,0x81,L"");
        control(BS_DEFPUSHBUTTON|WS_TABSTOP,58,31,50,14,IDOK,0x80,tr(Text::Ok));
        control(BS_PUSHBUTTON|WS_TABSTOP,112,31,50,14,IDCANCEL,0x80,tr(Text::Cancel));
        return out;
    }
    static bool ask(HWND owner,const std::wstring& title,std::wstring& name) {
        RenamePrompt prompt;
        prompt.text=name;
        auto data=layout(title);
        // Dialog templates must sit on a DWORD boundary.
        std::vector<DWORD> aligned(data.size()/2+1);
        memcpy(aligned.data(),data.data(),data.size()*sizeof(WORD));
        if(DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<LPCDLGTEMPLATEW>(aligned.data()),
                                   owner,proc,reinterpret_cast<LPARAM>(&prompt))!=IDOK) return false;
        if(prompt.text==name) return false;
        name=prompt.text;
        return true;
    }
};
// Applies everything except the change itself, the rename and the preview,
// which need the host. Returns the cat to act on for those, otherwise -1.
struct CatChoice {bool handled=false;int now=-1,rename=-1,hear=-1;};
inline CatChoice selectCat(UINT cmd,Roster& roster) {
    using C=CatCommand;
    CatChoice r;
    if(cmd<C::first || cmd>=C::end) return r;
    r.handled=true;
    if(cmd==C::animated) roster.animated=!roster.animated;
    else if(cmd>=C::volume) {roster.volume=cmd-C::volume;r.hear=roster.current;}
    else if(cmd>=C::interval) {
        if(cmd-C::interval<std::size(Roster::intervals)) roster.minutes=Roster::intervals[cmd-C::interval];
    } else {
        int cat=int((cmd-C::first)/C::Items);
        switch((cmd-C::first)%C::Items) {
        case C::Now: r.now=cat;break;
        case C::Join: roster.away[cat]=!roster.away[cat];break;
        case C::Earlier: roster.move(cat,-1);break;
        case C::Later: roster.move(cat,1);break;
        case C::Rename: r.rename=cat;break;
        case C::Hear: r.hear=cat;break;
        default: r.handled=false;
        }
    }
    return r;
}
} // namespace paw
