#include "../src/desktop_session.hpp"
#include "../src/npr/workbench.hpp"
#include <stdexcept>
#include <string>
#include <cstdio>

using namespace paw;
static void check(bool state,const char* message) {
    if(!state) throw std::runtime_error(message);
}
struct FakeRegistration {
    using Host=int;
    static inline bool notifications=true,devices=true;
    static inline std::string calls;
    static bool watch(int) {calls+='W';return notifications;}
    static void unwatch(int) {calls+='U';}
    static bool subscribe(int) {calls+='S';return devices;}
    static void remove() {calls+='R';}
};
static void registration() {
    using Api=FakeRegistration;
    DesktopSession<Api> session;
    check(!session.enabled() && !session.receiving(),"startup consent");
    Api::notifications=false;
    check(!session.start(1,false) && Api::calls=="W","subscribed without session notifications");
    Api::notifications=true;
    Api::devices=false;
    Api::calls.clear();
    check(!session.start(1,false) && Api::calls=="WSRU","registration error cleanup");
    check(!session.enabled() && !session.receiving(),"consent after failure");
    Api::devices=true;
    Api::calls.clear();
    check(session.start(1,false) && session.start(1,false) && session.receiving(),"opt in");
    session.pause();
    session.pause();
    check(session.enabled() && !session.receiving() && Api::calls=="WSR","full screen pause");
    check(session.start(1,false) && session.receiving() && Api::calls=="WSRS","restore");
    session.pause();
    Api::devices=false;
    check(!session.start(1,false) && !session.enabled() && !session.receiving(),"failed restore");
    check(Api::calls=="WSRSRSRU","failed restore cleanup");
    Api::calls.clear();
    check(session.start(1,true) && !session.receiving(),"hidden opt in");
    session.stop(1); // session lock while hidden
    session.stop(1);
    if(session.enabled()) session.start(1,false);
    check(!session.enabled() && Api::calls=="WU","lock failed to revoke consent");
}

struct FakeProbe {
    static inline int started=0,cancelled=0,prepared=0,forgotten=0;
    static inline Verdict result=Verdict::Pending;
    bool prepare() {++prepared;return true;}
    void forget() {++forgotten;}
    void begin() {++started;}
    void cancel() {++cancelled;}
    Verdict poll() {return result;}
};
static void preparation() {
    struct Desk {
        int taps=0,blocks=0;
        bool listening() const {return true;}
        void tap(KeyCue) {++taps;}
        void suppressTyping() {++blocks;}
    } desk;
    TapGuard<FakeProbe> guard;
    const int start=FakeProbe::started,cancels=FakeProbe::cancelled;
    FakeProbe::result=Verdict::Pending;
    guard.prepare();
    guard.prepare();
    guard.poll(desk);
    FakeProbe::result=Verdict::Allow;
    check(guard.poll(desk)==Verdict::Pending && !desk.taps && !desk.blocks,
          "preparation reached the desk");
    guard.request({});
    guard.prepare();
    FakeProbe::result=Verdict::Password;
    check(guard.poll(desk)==Verdict::Password && !desk.taps && desk.blocks==1,
          "prepare bypassed password check");
    check(FakeProbe::prepared==1 && FakeProbe::started==start+1,"duplicate or overlapping preparation");
    guard.prepare();
    guard.request({});
    check(FakeProbe::cancelled==cancels+1 && FakeProbe::started==start+2,
          "key reused unfinished preparation");
    FakeProbe::result=Verdict::Allow;
    check(guard.poll(desk)==Verdict::Allow && desk.taps==1,"fresh check after preparation");
    guard.prepare();
    guard.reset();
    check(FakeProbe::cancelled==cancels+2 && FakeProbe::forgotten==1,
          "preparation survived session reset");
    check(guard.poll(desk)==Verdict::Pending && desk.taps==1,"late preparation result");
}
static void privacy() {
    npr::Workbench desk;
    TapGuard<FakeProbe> guard;
    constexpr double dt=1./240;
    desk.setLive(true);
    for(int i=0;i<100;i++) desk.advance(dt);
    auto quiet=[&](int ticks) {
        for(int i=0;i<ticks;i++) {
            guard.poll(desk);
            auto scene=desk.advance(dt);
            check(!scene.bench.press[0].drop && !scene.bench.press[1].drop,"blocked key landed");
            check(desk.takeSound()==DeskSound::Silent,"blocked key sounded");
        }
    };
    for(int i=0;i<8000;i++) guard.request({});
    quiet(10);
    check(FakeProbe::started==1,"unbounded checks");
    FakeProbe::result=Verdict::Block;
    quiet(120);
    guard.request({});
    guard.cancel();
    FakeProbe::result=Verdict::Allow;
    quiet(120);
    check(FakeProbe::cancelled==1,"late result after cancellation");
    guard.request({});
    guard.poll(desk);
    desk.advance(dt);
    guard.request({});
    FakeProbe::result=Verdict::Block;
    guard.poll(desk);
    bool landed=false;
    for(int i=0;i<120;i++) {
        auto scene=desk.advance(dt);
        landed|=scene.bench.press[0].drop>0;
        check(!scene.bench.press[1].drop,"approval reused");
        check(desk.takeSound()==DeskSound::Silent,"late strike leaked audio");
    }
    check(landed,"in-flight movement snapped");
    FakeProbe::result=Verdict::Allow;
    guard.request({});
    guard.poll(desk);
    int taps=0;
    for(int i=0;i<120;i++) {
        guard.poll(desk);
        desk.advance(dt);
        taps+=desk.takeSound()==DeskSound::Tap;
    }
    check(taps==1,"resume after protection");
    desk.tap();
    desk.advance(dt);
    desk.tap();
    desk.clearIntent();
    for(int i=0;i<120;i++) {
        auto scene=desk.advance(dt);
        check(!scene.bench.press[1].drop,"old intent after resume");
        check(desk.takeSound()==DeskSound::Silent,"old sound after resume");
    }
    guard.request({});
    desk.setLive(false);
    guard.poll(desk);
    check(FakeProbe::cancelled==2,"disabled result accepted");
}

int main() {
    registration();
    privacy();
    preparation();
    std::puts("session failure, pause, revoke, privacy and audio checks passed");
}
