#pragma once
#include "desk_audio.hpp"
#include <windows.h>
#include <mmsystem.h>

namespace paw {
struct DeskAudio {
    DeskMix mix;
    enum Command : UINT {
        Toggle=60,Classic,Soft,Crisp,TryKey,TryButton,TryWheel,
        KeyLevel=70,MouseLevel=75,End=80
    };
    static HMENU submenu(HMENU parent,const wchar_t* name) {
        HMENU child=CreatePopupMenu();
        if(child && !AppendMenuW(parent,MF_POPUP,reinterpret_cast<UINT_PTR>(child),name)) {
            DestroyMenu(child);
            return nullptr;
        }
        return child;
    }
    void menu(HMENU parent,bool quiet) const {
        auto root=submenu(parent,mix.enabled?L"键鼠音效 · 已开启":L"键鼠音效 · 已关闭");
        if(!root) return;
        AppendMenuW(root,MF_STRING|(mix.enabled?MF_CHECKED:0),Toggle,L"同步时播放音效");
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        auto tones=submenu(root,L"键盘音色");
        if(tones) {
            AppendMenuW(tones,MF_STRING,Classic,L"经典");
            AppendMenuW(tones,MF_STRING,Soft,L"柔和");
            AppendMenuW(tones,MF_STRING,Crisp,L"清脆");
            CheckMenuRadioItem(tones,Classic,Crisp,Classic+UINT(mix.tone),MF_BYCOMMAND);
        }
        auto volume=[&](const wchar_t* label,UINT first,unsigned level) {
            auto list=submenu(root,label);
            if(!list) return;
            const wchar_t* names[]={L"静音",L"25%",L"50%",L"75%",L"100%"};
            for(UINT i=0;i<5;i++) AppendMenuW(list,MF_STRING,first+i,names[i]);
            CheckMenuRadioItem(list,first,first+4,first+level,MF_BYCOMMAND);
        };
        volume(L"键盘音量",KeyLevel,mix.keyboard);
        volume(L"鼠标音量",MouseLevel,mix.mouse);
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        AppendMenuW(root,quiet || !mix.keyboard?MF_GRAYED:MF_STRING,TryKey,L"试听敲键");
        AppendMenuW(root,quiet || !mix.mouse?MF_GRAYED:MF_STRING,TryButton,L"试听点击");
        AppendMenuW(root,quiet || !mix.mouse?MF_GRAYED:MF_STRING,TryWheel,L"试听滚轮");
    }
    DeskSound select(UINT cmd) {
        if(cmd==Toggle) mix.enabled=!mix.enabled;
        else if(cmd>=Classic && cmd<=Crisp) mix.tone=KeyTone(cmd-Classic);
        else if(cmd>=KeyLevel && cmd<MouseLevel) mix.keyboard=cmd-KeyLevel;
        else if(cmd>=MouseLevel && cmd<End) mix.mouse=cmd-MouseLevel;
        else if(cmd==TryKey) return DeskSound::Tap;
        else if(cmd==TryButton) return DeskSound::Click;
        else if(cmd==TryWheel) return DeskSound::Wheel;
        return DeskSound::Silent;
    }
    void play(DeskSound sound,bool preview,bool quiet) const {
        if(auto clip=mix.clip(sound,preview,quiet))
            PlaySoundA(clip->data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
    }
    static void stop() {PlaySoundA(nullptr,nullptr,0);}
};
} // namespace paw
