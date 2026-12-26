#pragma once
#include "audio_menu_win.hpp"
#include "keymap_win.hpp"
#include "screens.hpp"
#include "text.hpp"
#include <vector>

namespace paw {
enum class Stream { Off, Clear, Green };
// Of the settings window, which is the only thing it changes. No menu has it.
enum class Theme { System, Light, Dark };
struct IntegrationCommand {
    static constexpr UINT language=200,standard=220,size=230,stream=240,startup=250,theme=252,display=260,scale=display+16,end=scale+CatScale::count;
};
inline Language systemLanguage() {
    wchar_t tag[LOCALE_NAME_MAX_LENGTH]{};
    LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(),SORT_DEFAULT),tag,LOCALE_NAME_MAX_LENGTH,0);
    return matchLanguage(tag);
}
inline void speak(Language chosen) {spoken=chosen==Language::Auto?systemLanguage():chosen;}

inline void radio(HMENU menu,UINT first,UINT count,UINT chosen) {
    CheckMenuRadioItem(menu,first,first+count-1,first+chosen,MF_BYCOMMAND);
}
inline void keyboardMenu(HMENU parent,const KeyboardChoice& choice) {
    using C=IntegrationCommand;
    auto root=DeskAudio::submenu(parent,tr(Text::Keyboard));
    if(!root) return;
    for(UINT i=0;i<4;i++) AppendMenuW(root,MF_STRING,C::standard+i,tr(Text::FollowInput+int(i)));
    radio(root,C::standard,4,UINT(choice.standard));
    AppendMenuW(root,MF_SEPARATOR,0,nullptr);
    for(UINT i=0;i<3;i++) AppendMenuW(root,MF_STRING,C::size+i,tr(Text::SizeCompact+int(i)));
    radio(root,C::size,3,UINT(choice.size));
}
inline void scaleMenu(HMENU parent,int percent) {
    using C=IntegrationCommand;
    auto root=DeskAudio::submenu(parent,tr(Text::SizeLabel));
    if(!root) return;
    for(int i=0;i<CatScale::count;i++) AppendMenuW(root,MF_STRING,C::scale+UINT(i),(std::to_wstring(CatScale::at(i))+L"%").c_str());
    radio(root,C::scale,CatScale::count,UINT((percent-CatScale::least)/CatScale::step));
}
inline void streamMenu(HMENU parent,Stream stream) {
    using C=IntegrationCommand;
    auto root=DeskAudio::submenu(parent,tr(Text::Streaming));
    if(!root) return;
    AppendMenuW(root,MF_STRING,C::stream,tr(Text::Off));
    AppendMenuW(root,MF_STRING,C::stream+1,tr(Text::StreamClear));
    AppendMenuW(root,MF_STRING,C::stream+2,tr(Text::StreamGreen));
    radio(root,C::stream,3,UINT(stream));
}
inline void languageMenu(HMENU parent,Language chosen) {
    using C=IntegrationCommand;
    auto root=DeskAudio::submenu(parent,tr(Text::LanguageMenu));
    if(!root) return;
    AppendMenuW(root,MF_STRING,C::language,tr(Text::FollowSystem));
    for(UINT i=0;i<UINT(languageCount);i++) AppendMenuW(root,MF_STRING,C::language+1+i,languageNames[i]);
    radio(root,C::language,1+UINT(languageCount),UINT(chosen));
}
// Only worth showing with a choice to make.
inline void displayMenu(HMENU parent,const std::vector<Screen>& screens,const Screen* current) {
    using C=IntegrationCommand;
    if(screens.size()<2) return;
    auto root=DeskAudio::submenu(parent,tr(Text::Display));
    if(!root) return;
    for(UINT i=0;i<screens.size() && i<C::scale-C::display;i++) {
        auto& s=screens[i];
        auto label=std::to_wstring(s.number)+L" · "+std::to_wstring(s.full.width())+L" × "+std::to_wstring(s.full.height());
        if(s.primary) label+=std::wstring(L" · ")+tr(Text::DisplayPrimary);
        AppendMenuW(root,MF_STRING|(&s==current?MF_CHECKED:0),C::display+i,label.c_str());
    }
}
// Window capture tools skip tool windows. WS_EX_NOACTIVATE alone still keeps
// the cat off the taskbar.
inline bool setCapturable(HWND window,bool on) {
    auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
    auto next=on?style&~LONG_PTR(WS_EX_TOOLWINDOW):style|WS_EX_TOOLWINDOW;
    if(next==style) return true;
    SetLastError(ERROR_SUCCESS);
    if(!SetWindowLongPtrW(window,GWL_EXSTYLE,next) && GetLastError()!=ERROR_SUCCESS) return false;
    return SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED)!=FALSE;
}
} // namespace paw
