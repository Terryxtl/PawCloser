#pragma once
#include "board.hpp"
#include <windows.h>
#include <map>
#include <memory>

namespace paw {
struct KeyboardChoice {
    int standard=0;           // 0 follows the input language, then Standard+1
    BoardSize size=BoardSize::Compact;
    bool valid() const {return standard>=0 && standard<=3 && int(size)>=0 && int(size)<=2;}
};
// The physical keyboard usually sold with a layout. Type 7 is the Japanese
// 106-key driver, whatever language is active.
inline Standard usualStandard(HKL layout,int type) {
    if(type==7) return Standard::JIS;
    auto handle=reinterpret_cast<UINT_PTR>(layout);
    // The high word names the layout, except for IMEs and layout variants.
    WORD id=HIWORD(handle);
    if(id>=0xe000 || !id) id=LOWORD(handle);
    if(id==0x0809) return Standard::ISO; // United Kingdom
    switch(PRIMARYLANGID(id)) {
    case LANG_BULGARIAN: case LANG_CZECH: case LANG_DANISH: case LANG_GERMAN: case LANG_GREEK: case LANG_SPANISH:
    case LANG_FINNISH: case LANG_FRENCH: case LANG_HUNGARIAN: case LANG_ICELANDIC: case LANG_ITALIAN:
    case LANG_NORWEGIAN: case LANG_PORTUGUESE: case LANG_ROMANIAN: case LANG_CROATIAN: case LANG_SLOVAK:
    case LANG_ALBANIAN: case LANG_SWEDISH: case LANG_TURKISH: case LANG_SLOVENIAN: case LANG_ESTONIAN:
    case LANG_LATVIAN: case LANG_LITHUANIAN: case LANG_IRISH: return Standard::ISO;
    default: return Standard::ANSI;
    }
}
// Name the caps of a layout once, from scan codes alone. No key state is
// read and nothing here runs per keystroke.
inline const KeyNames& keyNames(HKL layout) {
    static std::map<HKL,std::unique_ptr<KeyNames>> known;
    auto& entry=known[layout];
    if(entry) return *entry;
    entry=std::make_unique<KeyNames>();
    for(unsigned scan=0;scan<128;scan++) {
        if(!Board::printable(scan)) continue;
        UINT key=MapVirtualKeyExW(scan,MAPVK_VSC_TO_VK_EX,layout);
        // The top bit marks a dead key. Its accent is still what is printed.
        wchar_t c=key?wchar_t(MapVirtualKeyExW(key,MAPVK_VK_TO_CHAR,layout)&0xffff):0;
        if(c<=32 || (c>=0x7f && c<=0xa0)) continue;
        wchar_t upper=c;
        CharUpperBuffW(&upper,1);
        entry->at[scan]=std::wstring(1,upper);
    }
    return *entry;
}
// The layout of the window being typed into. Some hosts report none.
inline HKL foregroundLayout(HKL last) {
    HWND window=GetForegroundWindow();
    DWORD process=0,thread=window?GetWindowThreadProcessId(window,&process):0;
    if(!thread || process==GetCurrentProcessId()) return last;
    HKL layout=GetKeyboardLayout(thread);
    return layout?layout:last;
}
} // namespace paw
