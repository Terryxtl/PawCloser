// Offline reference, for art review on a machine without D3D. Render a
// fixed view or stream a full revolution or a posture cycle as RGB24.
#include "../src/npr/stage.hpp"
#include "reel.hpp"
#include "bench_views.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

namespace paw::npr {
using float3=Vec;
using std::abs;
using std::max;
using std::min;
using std::sin;
static float smoothstep(float lo,float hi,float x) {
    float f=std::clamp((x-lo)/(hi-lo),0.f,1.f);
    return f*f*(3-2*f);
}
static Vec lerp(Vec a,Vec b,float t){return a+(b-a)*t;}
#include "../src/npr/coat.hlsl"

class Frame {
    int w,h,wallpaper=0;
    std::vector<Vec> colour;
    std::vector<float> depth;
    struct Point {Vec p,n;float height;};
    int x0=0,x1=0,y0=0,y1=0;
    void triangle(const Vertex* v,const uint32_t* i,const Point* points,const Posture& pose) {
        auto a=points[i[0]],b=points[i[1]],c=points[i[2]];
        Vec ab=b.p-a.p,ac=c.p-a.p;
        float det=ab.x*ac.y-ab.y*ac.x;
        if(det>=-1.e-7f) return;
        int left=max(x0,int(min({a.p.x,b.p.x,c.p.x})));
        int right=min(x1-1,int(max({a.p.x,b.p.x,c.p.x})));
        int top=max(y0,int(min({a.p.y,b.p.y,c.p.y})));
        int bottom=min(y1-1,int(max({a.p.y,b.p.y,c.p.y})));
        auto& A=v[i[0]];auto& B=v[i[1]];auto& C=v[i[2]];
        for(int y=top;y<=bottom;y++) for(int x=left;x<=right;x++){
            float dx=x+.5f-a.p.x,dy=y+.5f-a.p.y;
            float u=(dx*ac.y-dy*ac.x)/det,t=(dy*ab.x-dx*ab.y)/det,l=1-u-t;
            if(u<0||t<0||l<0) continue;
            int at=y*w+x;
            float z=a.p.z+ab.z*u+ac.z*t;
            if(z<0 || z>=depth[at]) continue;
            depth[at]=z;
            colour[at]=coat(A.p*l+B.p*u+C.p*t,unit(a.n*l+b.n*u+c.n*t),
                            A.u*l+B.u*u+C.u*t,A.v*l+B.v*u+C.v*t,int(A.paint),
                            a.height*l+b.height*u+c.height*t,pose.blink,pose.attention,pose.gazeX,pose.gazeY);
        }
    }
public:
    Frame(int width,int height):w(width),h(height),colour(w*h),depth(w*h){}
    Vec paper(int x,int y) const {
        if(wallpaper==1) return {.137f,.156f,.190f};
        if(wallpaper==2) return ((x+2*y)/148)%2?Vec{.58f,.685f,.62f}:Vec{.88f,.799f,.689f};
        return {.912f,.912f,.862f};
    }
    void background(int bg){
        wallpaper=bg;
        std::fill(depth.begin(),depth.end(),float(View::depth));
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) colour[y*w+x]=paper(x,y);
    }
    void render(const Mesh& mesh,View view,int left,int width,const Posture& pose={}){
        Surface surface;
        deform(mesh,pose,surface);
        draw(mesh,surface,view,left,width,pose,Shadows(view,pose));
    }
    void draw(const Mesh& mesh,const Surface& surface,View view,int left,int width,
              const Posture& pose,const Shadows& shadows,int dy=0) {
        int height=width*34/40,top=(h-height)/2+dy;
        x0=max(0,left);x1=min(w,left+width);y0=max(0,top);y1=min(h,top+height);
        for(int y=height*22/34;y<height;y++) for(int x=0;x<width;x++){
            if(y+top<0 || y+top>=h || x+left<0 || x+left>=w) continue;
            float px=(x+.5f)*400/width,py=(y+.5f)*340/height;
            float transmission=1;
            for(auto s:shadows.spot)
                transmission*=1-spotAlpha(px-s.x,py-s.y,s.radius,s.opacity);
            auto& paper=colour[(y+top)*w+x+left];
            paper=paper*(1-(1-transmission)*floorFade(py));
        }
        std::vector<Point> projected;
        for(auto& v:surface){
            auto p=view.project(v.p);
            p.x=left+p.x*(width/400.f);p.y=top+p.y*(height/340.f);
            projected.push_back({p,view.rotate(v.n),v.p.y});
        }
        for(size_t i=0;i<mesh.indices.size();i+=3)
            triangle(mesh.vertices.data(),mesh.indices.data()+i,projected.data(),pose);
        // Apply the same clip and premultiplied edge as the desktop surface.
        for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) {
            float a=edgeCoverage((x-left+.5f)*400/width,(y-top+.5f)*340/height);
            if(a<1) colour[y*w+x]=lerp(paper(x,y),colour[y*w+x],a);
        }
    }
    bool write(int samples) const {
        std::vector<unsigned char> row;
        for(int y=0;y<h;y+=samples) {
            row.clear();
            for(int x=0;x<w;x+=samples) {
                Vec sum{};
                for(int j=0;j<samples;j++) for(int i=0;i<samples;i++)
                    sum=sum+colour[(y+j)*w+x+i];
                for(float c:{sum.x,sum.y,sum.z})
                    row.push_back(static_cast<unsigned char>(std::clamp(c/(samples*samples),0.f,1.f)*255+.5f));
            }
            if(std::fwrite(row.data(),1,row.size(),stdout)!=row.size()) return false;
        }
        return true;
    }
};
}
int main(int argc,char** argv) {
    using namespace paw::npr;
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)==-1) return 1;
#endif
    bool home=argc>1 && std::string(argv[1])=="--return";
    if(home || (argc>1 && std::string(argv[1])=="--bench")) {
        int scale=argc>2?std::atoi(argv[2]):100;
        int bg=argc>3?std::atoi(argv[3]):0;
        float angle=(argc>4?float(std::atof(argv[4])):0)*pi/180;
        if(scale<10 || scale>300 || scale%10 || bg<0 || bg>2 || !std::isfinite(angle)) return 2;
        constexpr int aa=2;
        Frame frame(scale*4*aa,scale*34/10*aa);
        Stage stage;
        Surface skin;
        paw::Performance<Workbench> reel;
        // Start the return study at the ledge. Use only desktop inputs and
        // the normal simulation clock, including the first key after sitting.
        if(home) {
            reel.cat.beckon({0,0});
            for(int i=0;i<6*reel.fps;i++) reel.cat.advance(1./reel.fps);
        }
        int frames=home?9*reel.fps:reel.frames;
        for(int i=0;i<frames;i++) {
            if(home && i==reel.fps) reel.cat.retreat();
            auto scene=home?reel.cat.advance(1./reel.fps):reel.next();
            auto view=Stage::camera(angle,scene);
            auto shadows=stage.compose(view,scene,skin);
            frame.background(bg);
            int dx=int(std::round(reel.window.x*scale*aa/100));
            int dy=int(std::round(reel.window.y*scale*aa/100));
            frame.draw(stage.batch,skin,view,dx,scale*4*aa,scene.pose,shadows,dy);
            if(!frame.write(aa)) return 1;
        }
        return 0;
    }
    if(argc==2 && std::string(argv[1])=="--bench-scales") {
        constexpr int aa=2;
        Frame row(1200*aa,476*aa);
        Study study;
        Stage stage;
        Surface surface;
        int tick=0,bg=0;
        std::printf("P6\n1200 %d\n255\n",476*int(std::size(views)));
        for(auto shot:views) {
            Scene scene;
            while(tick<shot.frame) {scene=study.advance(1./60); ++tick;}
            auto view=Stage::camera(shot.angle,scene);
            auto shadows=stage.compose(view,scene,surface);
            row.background(bg++%3);
            int x=20;
            for(int width:{160,400,560}) {
                row.draw(stage.batch,surface,view,x*aa,width*aa,scene.pose,shadows);
                x+=width+20;
            }
            if(!row.write(aa)) return 1;
        }
        return 0;
    }
    Mesh mesh=Sculpt{}.build();
    if(argc==2 && std::string(argv[1])=="--scales"){
        constexpr int aa=4;
        Frame row(1260*aa,476*aa);
        std::printf("P6\n1260 1428\n255\n");
        for(int b=0;b<3;b++){
            row.background(b);
            row.render(mesh,View(0),50*aa,160*aa);
            row.render(mesh,View(0),280*aa,400*aa);
            row.render(mesh,View(0),700*aa,560*aa);
            if(!row.write(aa)) return 1;
        }
        return 0;
    }
    bool interrupts=argc>1 && std::string(argv[1])=="--interrupts";
    bool actions=interrupts || (argc>1 && std::string(argv[1])=="--actions");
    Animator animator;
    // Prime the trailing joints so the exported loop also crosses its seam
    // with the previous cycle's velocity. The desktop keeps running normally.
    if(actions && !interrupts) for(int i=0;i<720;i++) animator.advance(1./60);
    bool reel=actions || (argc>1 && std::string(argv[1])=="--reel");
    int scale=argc>2?std::atoi(argv[2]):100;
    int bg=argc>3?std::atoi(argv[3]):0;
    if(scale<10||scale>300||scale%10||bg<0||bg>2) return 2;
    int w=scale*4,h=scale*34/10,aa=reel?2:4;
    Frame frame(w*aa,h*aa);
    if(!reel) std::printf("P6\n%d %d\n255\n",w,h);
    for(int i=0;i<(actions?720:reel?480:1);i++){
        float angle=reel?i*2*pi/480:(argc>1?float(std::atof(argv[1])):0)*pi/180;
        if(actions) angle=(argc>4?float(std::atof(argv[4])):60.f)*pi/180;
        if(!std::isfinite(angle)) return 2;
        frame.background(bg);
        if(interrupts) {
            // Request a rise mid-descent, replace two pending poses, then
            // ask to sit during a stride. Keep frame numbers zero-based.
            switch(i) {
            case 0: animator.select(Action::Sit); break;
            case 30: animator.select(Action::Lie); break;
            case 55: animator.select(Action::Stand); break;
            case 130: animator.select(Action::Sit); break;
            case 146: animator.select(Action::Lie); break;
            case 157: animator.select(Action::Crawl); break;
            case 355: animator.select(Action::Sit); break;
            case 510: animator.cycle(); break;
            }
        }
        auto pose=actions?animator.advance(1./60):Posture{};
        if(interrupts) {
            const char* names[]={"sit","lie","crawl","stand"};
            const char* phases[]={"hold","transition","stride","brake"};
            std::fprintf(stderr,"%d,%s,%s,%s\n",i,names[int(animator.target())],
                         names[int(animator.playing())],phases[int(animator.currentSegment())]);
        }
        frame.render(mesh,View(angle),0,w*aa,pose);
        if(!frame.write(aa)) return 1;
    }
    return 0;
}
