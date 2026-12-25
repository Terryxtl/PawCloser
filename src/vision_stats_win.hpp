#pragma once
#include "gestures.hpp" // before windows.h, which defines near
#include "format_win.hpp"
#include <windows.h>
#include <algorithm>
#include <string>

namespace paw {
constexpr unsigned gestureCount=unsigned(Gesture::Count);
static_assert(int(Text::GesturePounce)-int(Text::GestureBeckon)+2==int(gestureCount));
inline const wchar_t* gestureName(unsigned i) {return tr(Text::GestureBeckon+int(i-1));}
inline void addLine(std::wstring& message,const std::wstring& text,const wchar_t* lead=L"\n") {message+=lead+text;}
// How quickly gestures were recognised and shown while a measurement ran.
struct VisionStats {
    unsigned recognized[gestureCount]{},accepted[gestureCount]{};
    ULONGLONG maxSampleAge=0,maxCandidateAge[gestureCount]{};
    double confirmation=0,maxPresent=0;
    bool hasRecognition=false,hasPresent=false;
    void recognize(int action,ULONGLONG sampleMs,ULONGLONG candidateMs) {
        hasRecognition=true;
        ++recognized[action];
        const auto age=GetTickCount64()-sampleMs;
        maxSampleAge=std::max(maxSampleAge,age);
        auto& longest=maxCandidateAge[action];
        longest=std::max(longest,age+candidateMs);
    }
    // The next presented frame is the one that shows it.
    void accept(int action,double confirmed) {
        ++accepted[action];
        confirmation=confirmed;
    }
    void presented(double stamp) {
        if(!confirmation) return;
        hasPresent=true;
        maxPresent=std::max(maxPresent,stamp-confirmation);
        confirmation=0;
    }
    void report(std::wstring& message) const {
        for(unsigned i=1;i<gestureCount;i++) {
            addLine(message,gestureName(i));
            addLine(message,format(Text::StatsGesture,recognized[i],accepted[i]),L"  ");
            if(recognized[i] && i!=unsigned(Gesture::Track))
                addLine(message,format(Text::StatsCandidate,unsigned(maxCandidateAge[i])),L" · ");
        }
        if(hasRecognition) addLine(message,format(Text::StatsSample,unsigned(maxSampleAge)));
        if(hasPresent) addLine(message,format(Text::StatsPresent,maxPresent),L" · ");
    }
};
} // namespace paw
