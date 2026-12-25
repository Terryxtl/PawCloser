// Read the same little-endian packets as CameraWorker, one JSON result per sample.
#include "../src/npr/workbench.hpp"
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc,char** argv) {
    using namespace paw;
#ifdef _WIN32
    if(_setmode(_fileno(stdin),_O_BINARY)==-1) return 1;
#endif
    bool pair=false;
    for(int i=1;i<argc;i++) if(std::strcmp(argv[i],"--pair")==0) {
        pair=true;
        for(int j=i+1;j<argc;j++) argv[j-1]=argv[j];
        --argc;
        break;
    }
    VisionOptions opt;
    if(argc>1) opt.sensitivity=std::clamp(std::atoi(argv[1]),0,2);
    const bool near=argc>2 && std::atoi(argv[2])==1;
    HandGestures gestures;
    npr::Workbench cat;
    if(near) {
        cat.gesture({Gesture::Beckon,{}});
        for(int i=0;i<65;i++) cat.advance(.1);
    }
    HandFrame frame;
    constexpr auto bytes=offsetof(HandFrame,joint)+sizeof(frame.joint);
    constexpr auto paired=offsetof(HandFrame,secondJoint)+sizeof(frame.secondJoint);
    static_assert(bytes==268 && offsetof(HandFrame,secondConfidence)==bytes && paired==524);
    uint64_t last=0;
    while(std::cin.read(reinterpret_cast<char*>(&frame),pair?paired:bytes)) {
        if(last && frame.ms>last) {
            auto elapsed=std::min<uint64_t>(frame.ms-last,10000);
            while(elapsed>100) {cat.advance(.1);elapsed-=100;}
            cat.advance(elapsed*.001);
        }
        last=frame.ms;
        GestureTrace g;
        bool close=cat.atRim();
        if(near && close) cat.beckon({});
        auto cue=gestures.sample(frame,opt,close,&g);
        bool accepted=cat.gesture(cue);
        std::cout<<"{\"action\":"<<int(cue.action)<<",\"accepted\":"<<accepted
                 <<",\"near\":"<<close<<",\"calling\":"<<cat.approaching()
                 <<",\"width\":"<<g.width<<",\"palmY\":"<<g.palmY
                 <<",\"ny\":"<<g.normalY<<",\"nz\":"<<g.normalZ
                 <<",\"facing\":"<<g.facing<<",\"zone\":"<<g.petZone
                 <<",\"flex\":"<<g.indexFlex<<",\"index\":"<<g.index<<",\"others\":"<<g.others
                 <<",\"bent\":"<<g.bent<<",\"bends\":"<<g.bends
                 <<",\"candidateMs\":"<<g.candidateMs
                 <<",\"held\":"<<g.held<<",\"cooldown\":"<<g.cooldown<<"}"<<std::endl;
    }
    return std::cin.gcount()?1:0;
}
