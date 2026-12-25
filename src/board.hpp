#pragma once
#include "desk.hpp"
#include <cmath>
#include <string>
#include <vector>

namespace paw {
enum class Standard { ANSI, ISO, JIS };
enum class BoardSize { Compact, Tenkeyless, Full };

// What one key is called on the user's own keyboard layout, by set 1 scan
// code. Physical positions only. An empty entry keeps the printed default.
struct KeyNames {
    std::wstring at[128];
};
// A null legend always means an anonymous strike. Legends are static cap
// labels, never translated text or a native keyboard packet.
struct KeyCue {
    Key key{-1,-1};
    const wchar_t* legend=nullptr;
};

// One of nine keyboards. Every size fits the same case, so all key centres
// stay inside the area the paws are checked against. Rows 0 to 4 match the
// compact deck of the 2D desk and row 5 holds the function keys.
class Board {
public:
    struct Cap {
        float x,z,w,d;             // centre and half pitch on the desk
        unsigned scan;             // set 1, 0x100 marks the E0 prefix
        const wchar_t* legend;
        bool step=false;           // the L-shaped Enter of ISO and JIS
    };
    static constexpr int rowCount=6;
    static constexpr float centerX=-5,farRow=127,nearRow=85,span=73.5f;
    const Standard standard;
    const BoardSize size;
    float pitch=0,depth=0;         // one key unit across and along the desk

    static const Board& of(Standard standard,BoardSize size) {
        static const Board all[3][3]={
            {{Standard::ANSI,BoardSize::Compact},{Standard::ANSI,BoardSize::Tenkeyless},{Standard::ANSI,BoardSize::Full}},
            {{Standard::ISO,BoardSize::Compact},{Standard::ISO,BoardSize::Tenkeyless},{Standard::ISO,BoardSize::Full}},
            {{Standard::JIS,BoardSize::Compact},{Standard::JIS,BoardSize::Tenkeyless},{Standard::JIS,BoardSize::Full}}
        };
        return all[int(standard)][int(size)];
    }
    static const Board& compact() {return of(Standard::ANSI,BoardSize::Compact);}

    const std::vector<Cap>& row(int r) const {return rows[r];}
    bool has(Key k) const {
        return k.row>=0 && k.row<rowCount && k.col>=0 && k.col<int(rows[k.row].size());
    }
    const Cap& cap(Key k) const {return rows[k.row][k.col];}
    // Stable within one board. Zero is reserved for everything else.
    int id(Key k) const {
        if(!has(k)) return 0;
        int n=1+k.col;
        for(int r=0;r<k.row;r++) n+=int(rows[r].size());
        return n;
    }
    int count() const {
        int n=0;
        for(auto& r:rows) n+=int(r.size());
        return n;
    }
    // The cap closest to where a key of the compact deck would be. Anonymous
    // strikes and demonstrations are written for that deck. Never pick one
    // nearer to the middle, where the two paws would get in each other's way.
    Key like(Key k) const {
        const auto& from=compact();
        if(this==&from) return k;
        const auto& goal=from.cap(k);
        Key best{0,0};
        float nearest=1e9f;
        for(int r=0;r<rowCount;r++) for(int c=0;c<int(rows[r].size());c++) {
            if((goal.x>0?rows[r][c].x:-rows[r][c].x)<std::abs(goal.x)-.01f) continue;
            float dx=rows[r][c].x-goal.x,dz=rows[r][c].z-goal.z,d=dx*dx+dz*dz;
            if(d<nearest) {nearest=d;best={r,c};}
        }
        return best;
    }
    // Smaller boards share caps between keys: F1–F12 sit on the number row
    // and the number pad is embedded in 789 / UIO / JKL / M.
    KeyCue find(unsigned scan,bool extended,const KeyNames* names=nullptr) const {
        unsigned code=scan|(extended?0x100u:0u);
        // Korean keyboards send these from the right Alt and Ctrl positions.
        if(standard!=Standard::JIS && (code==0x71 || code==0x72)) code=code==0x72?0x138:0x11d;
        if(auto cue=exact(code,names);cue.legend) return cue;
        struct Shared {unsigned scan,host; const wchar_t* legend;};
        static constexpr Shared shared[]={
            {0x3b,0x02,L"F1"},{0x3c,0x03,L"F2"},{0x3d,0x04,L"F3"},{0x3e,0x05,L"F4"},
            {0x3f,0x06,L"F5"},{0x40,0x07,L"F6"},{0x41,0x08,L"F7"},{0x42,0x09,L"F8"},
            {0x43,0x0a,L"F9"},{0x44,0x0b,L"F10"},{0x57,0x0c,L"F11"},{0x58,0x0d,L"F12"},
            {0x47,0x08,L"Num 7"},{0x48,0x09,L"Num 8"},{0x49,0x0a,L"Num 9"},{0x4a,0x0c,L"Num -"},
            {0x4b,0x16,L"Num 4"},{0x4c,0x17,L"Num 5"},{0x4d,0x18,L"Num 6"},{0x4e,0x19,L"Num +"},
            {0x4f,0x24,L"Num 1"},{0x50,0x25,L"Num 2"},{0x51,0x26,L"Num 3"},
            {0x52,0x32,L"Num 0"},{0x53,0x34,L"Num ."},{0x37,0x0d,L"Num *"},{0x45,0x07,L"Num Lock"},
            {0x135,0x0b,L"Num /"},{0x11c,0x1c,L"Num Enter"},{0x29,0x01,L"`"}
        };
        for(auto& s:shared) if(s.scan==code) {
            auto cue=exact(s.host,nullptr);
            // The escape cap doubles as the key above Tab on compact boards.
            cue.legend=code==0x29?(standard==Standard::JIS?L"半/全":named(code,s.legend,names)):s.legend;
            return cue;
        }
        return {};
    }
    // The scan codes whose printed name depends on the user's layout.
    static bool printable(unsigned scan) {
        return (scan>=0x02 && scan<=0x0d) || (scan>=0x10 && scan<=0x1b) || (scan>=0x1e && scan<=0x29) ||
               (scan>=0x2b && scan<=0x35) || scan==0x56 || scan==0x73 || scan==0x7d;
    }
private:
    std::vector<Cap> rows[rowCount];
    const wchar_t* named(unsigned scan,const wchar_t* legend,const KeyNames* names) const {
        // 半角/全角 types nothing, so its cap keeps the printed name.
        if(!names || !printable(scan) || (standard==Standard::JIS && scan==0x29)) return legend;
        return names->at[scan].empty()?legend:names->at[scan].c_str();
    }
    KeyCue exact(unsigned code,const KeyNames* names) const {
        for(int r=0;r<rowCount;r++) for(int c=0;c<int(rows[r].size());c++)
            if(rows[r][c].scan==code) return {{r,c},named(code,rows[r][c].legend,names)};
        return {};
    }
    struct Part {double width; unsigned scan; const wchar_t* legend;};
    Board(Standard type,BoardSize form):standard(type),size(form) {
        const bool wide=form!=BoardSize::Compact,full=form==BoardSize::Full;
        const double units=full?22.5:wide?18.25:15;
        // The outermost single keys land where Esc and Backspace always did.
        pitch=float(2*span/(units-1));
        depth=wide?(farRow-nearRow)/5.25f:(farRow-nearRow)/4;
        auto put=[&](int r,double left,double width,unsigned scan,const wchar_t* legend,double drop=0,bool step=false) {
            // Rows count from the number row. The function row sits a quarter
            // of a unit further out.
            double line=r==5?-1.25:r;
            float top=wide?farRow-1.25f*depth:farRow;
            rows[r].push_back({centerX+pitch*float(units/2-left-width/2),top-depth*float(line+drop),
                               pitch*float(width)/2,depth*float(.5+drop),scan,legend,step});
        };
        auto lay=[&](int r,double x,std::initializer_list<Part> parts) {
            for(auto& p:parts) {
                if(p.scan) put(r,x,p.width,p.scan,p.legend);
                x+=p.width;
            }
            return x;
        };
        const bool iso=type==Standard::ISO,jis=type==Standard::JIS;
        // Main block, 15 units.
        double x=0;
        if(!wide) x=lay(0,x,{{1,0x01,L"Esc"}});
        else x=lay(0,x,{{1,0x29,jis?L"半/全":L"`"}});
        x=lay(0,x,{{1,2,L"1"},{1,3,L"2"},{1,4,L"3"},{1,5,L"4"},{1,6,L"5"},{1,7,L"6"},{1,8,L"7"},
                   {1,9,L"8"},{1,10,L"9"},{1,11,L"0"},{1,12,L"-"},{1,13,jis?L"^":L"="}});
        if(jis) x=lay(0,x,{{1,0x7d,L"¥"}});
        lay(0,x,{{15-x,0x0e,L"Back"}});
        x=lay(1,0,{{1.5,0x0f,L"Tab"},{1,0x10,L"Q"},{1,0x11,L"W"},{1,0x12,L"E"},{1,0x13,L"R"},{1,0x14,L"T"},
                   {1,0x15,L"Y"},{1,0x16,L"U"},{1,0x17,L"I"},{1,0x18,L"O"},{1,0x19,L"P"},
                   {1,0x1a,jis?L"@":L"["},{1,0x1b,jis?L"[":L"]"}});
        // The tall Enter is stored with the row it hangs from.
        if(iso || jis) put(1,13.75,1.25,0x1c,L"Enter",.5,true);
        else lay(1,x,{{1.5,0x2b,L"\\"}});
        x=lay(2,0,{{1.75,0x3a,L"Caps"},{1,0x1e,L"A"},{1,0x1f,L"S"},{1,0x20,L"D"},{1,0x21,L"F"},{1,0x22,L"G"},
                   {1,0x23,L"H"},{1,0x24,L"J"},{1,0x25,L"K"},{1,0x26,L"L"},{1,0x27,L";"},{1,0x28,jis?L":":L"'"}});
        if(iso || jis) lay(2,x,{{1,0x2b,jis?L"]":L"#"}});
        else lay(2,x,{{2.25,0x1c,L"Enter"}});
        x=iso?lay(3,0,{{1.25,0x2a,L"Shift"},{1,0x56,L"<"}}):lay(3,0,{{2.25,0x2a,L"Shift"}});
        x=lay(3,x,{{1,0x2c,L"Z"},{1,0x2d,L"X"},{1,0x2e,L"C"},{1,0x2f,L"V"},{1,0x30,L"B"},{1,0x31,L"N"},
                   {1,0x32,L"M"},{1,0x33,L","},{1,0x34,L"."},{1,0x35,L"/"}});
        if(jis) x=lay(3,x,{{1,0x73,L"\\"}});
        lay(3,x,{{15-x,0x36,L"Shift"}});
        if(jis) lay(4,0,{{1.25,0x1d,L"Ctrl"},{1.25,0x15b,L"Win"},{1.25,0x38,L"Alt"},{1.25,0x7b,L"無変換"},
                         {3.75,0x39,L"Space"},{1.25,0x79,L"変換"},{1.25,0x70,L"かな"},{1.25,0x138,L"Alt"},
                         {1.25,0x15d,L"Menu"},{1.25,0x11d,L"Ctrl"}});
        else lay(4,0,{{1.25,0x1d,L"Ctrl"},{1.25,0x15b,L"Win"},{1.25,0x38,L"Alt"},{6.25,0x39,L"Space"},
                      {1.25,0x138,L"Alt"},{1.25,0x15c,L"Win"},{1.25,0x15d,L"Menu"},{1.25,0x11d,L"Ctrl"}});
        if(!wide) return;
        lay(5,0,{{1,0x01,L"Esc"},{1,0,L""},{1,0x3b,L"F1"},{1,0x3c,L"F2"},{1,0x3d,L"F3"},{1,0x3e,L"F4"},{.5,0,L""},
                 {1,0x3f,L"F5"},{1,0x40,L"F6"},{1,0x41,L"F7"},{1,0x42,L"F8"},{.5,0,L""},
                 {1,0x43,L"F9"},{1,0x44,L"F10"},{1,0x57,L"F11"},{1,0x58,L"F12"},{.25,0,L""},
                 {1,0x137,L"PrtSc"},{1,0x46,L"ScrLk"},{1,0x145,L"Pause"}});
        lay(0,15.25,{{1,0x152,L"Ins"},{1,0x147,L"Home"},{1,0x149,L"PgUp"}});
        lay(1,15.25,{{1,0x153,L"Del"},{1,0x14f,L"End"},{1,0x151,L"PgDn"}});
        lay(3,16.25,{{1,0x148,L"↑"}});
        lay(4,15.25,{{1,0x14b,L"←"},{1,0x150,L"↓"},{1,0x14d,L"→"}});
        if(!full) return;
        lay(0,18.5,{{1,0x45,L"Num Lock"},{1,0x135,L"Num /"},{1,0x37,L"Num *"},{1,0x4a,L"Num -"}});
        lay(1,18.5,{{1,0x47,L"Num 7"},{1,0x48,L"Num 8"},{1,0x49,L"Num 9"}});
        put(1,21.5,1,0x4e,L"Num +",.5);
        lay(2,18.5,{{1,0x4b,L"Num 4"},{1,0x4c,L"Num 5"},{1,0x4d,L"Num 6"}});
        lay(3,18.5,{{1,0x4f,L"Num 1"},{1,0x50,L"Num 2"},{1,0x51,L"Num 3"}});
        put(3,21.5,1,0x11c,L"Num Enter",.5);
        lay(4,18.5,{{2,0x52,L"Num 0"},{1,0x53,L"Num ."}});
    }
};
} // namespace paw
