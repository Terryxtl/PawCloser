#pragma once
#include "desk_audio.hpp"
#include "text.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <vector>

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
        auto root=submenu(parent,mix.enabled?tr(Text::SoundOn):tr(Text::SoundOff));
        if(!root) return;
        AppendMenuW(root,MF_STRING|(mix.enabled?MF_CHECKED:0),Toggle,tr(Text::SoundToggle));
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        auto tones=submenu(root,tr(Text::ToneMenu));
        if(tones) {
            AppendMenuW(tones,MF_STRING,Classic,tr(Text::ToneClassic));
            AppendMenuW(tones,MF_STRING,Soft,tr(Text::ToneSoft));
            AppendMenuW(tones,MF_STRING,Crisp,tr(Text::ToneCrisp));
            CheckMenuRadioItem(tones,Classic,Crisp,Classic+UINT(mix.tone),MF_BYCOMMAND);
        }
        auto volume=[&](const wchar_t* label,UINT first,unsigned level) {
            auto list=submenu(root,label);
            if(!list) return;
            const wchar_t* names[]={tr(Text::Mute),L"25%",L"50%",L"75%",L"100%"};
            for(UINT i=0;i<5;i++) AppendMenuW(list,MF_STRING,first+i,names[i]);
            CheckMenuRadioItem(list,first,first+4,first+level,MF_BYCOMMAND);
        };
        volume(tr(Text::KeyVolume),KeyLevel,mix.keyboard);
        volume(tr(Text::MouseVolume),MouseLevel,mix.mouse);
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        AppendMenuW(root,quiet || !mix.keyboard?MF_GRAYED:MF_STRING,TryKey,tr(Text::HearKey));
        AppendMenuW(root,quiet || !mix.mouse?MF_GRAYED:MF_STRING,TryButton,tr(Text::HearClick));
        AppendMenuW(root,quiet || !mix.mouse?MF_GRAYED:MF_STRING,TryWheel,tr(Text::HearWheel));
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
    // The cat's own voice. One clip is alive at a time, so the old one has to
    // end before it is replaced.
    template<int samples> static void speak(int voice,unsigned level) {
        static std::vector<char> clip;
        PlaySoundA(nullptr,nullptr,0);
        if(!level || level>4) return;
        auto data=DeskMix::make<samples>(voice,level);
        clip.assign(data.begin(),data.end());
        PlaySoundA(clip.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
    }
    static void purr(unsigned level) {speak<16000>(5,level);}
    static void call(double pitch,bool answer,unsigned level) {
        if(answer) speak<5600>(DeskMix::callId(pitch,true),level);
        else speak<9600>(DeskMix::callId(pitch,false),level);
    }
    static void stop() {PlaySoundA(nullptr,nullptr,0);}
};
} // namespace paw
