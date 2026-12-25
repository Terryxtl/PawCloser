#pragma once
// Offline rasterizer shared by the art review tools. It runs the same coat
// function as the desktop pixel shader, on a machine without D3D.
#include "../src/npr/stage.hpp"
#include <cstdio>

namespace paw::npr {
using float3=Vec;
struct float4 {float x,y,z,w;};
using std::abs;
using std::max;
using std::min;
using std::sin;
using std::sqrt;
using std::atan2;
using std::floor;
static float smoothstep(float lo,float hi,float x) {
    float f=std::clamp((x-lo)/(hi-lo),0.f,1.f);
    return f*f*(3-2*f);
}
static Vec lerp(Vec a,Vec b,float t){return a+(b-a)*t;}
#include "../src/npr/hair.hlsl"
#include "../src/npr/markings.hlsl"
#include "../src/npr/coat.hlsl"

class Frame {
    int w,h,wallpaper=0;
    std::vector<Vec> colour;
    std::vector<float> depth;
    struct Point {Vec p,n;float height,seam;};
    int x0=0,x1=0,y0=0,y1=0;
    std::vector<Vec> under; // what a layer is drawn over
    // Shadow of the paws that hold the taskbar.
    static float hooked(const Shadows& shadows,float x,float y) {
        float through=1;
        for(auto s:shadows.hook) through*=1-spotAlpha(x-s.x,y-s.y,s.radius,s.opacity);
        return 1-through;
    }
    void triangle(const Vertex* v,const uint32_t* i,const Point* points,const Posture& pose,const Fur& fur,
                  const Shadows* shadows=nullptr,bool hold=false,float ox=0,float oy=0,float unit_=1) {
        const float4 lids{pose.eyes.wide,pose.eyes.smile,pose.eyes.wink,pose.eyes.cross};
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
            float dark=shadows && A.v==Stage::Hold?hooked(*shadows,(x+.5f-ox)*unit_,(y+.5f-oy)*unit_):0;
            if(hold) {colour[at]=under[at]*(1-dark);continue;}
            if(clay) {
                // Tinted parts show the overlaps. A plain body shows the creases.
                constexpr Vec tint[]={{.62f,.80f,.96f},{.72f,.92f,.70f},{.95f,.88f,.80f},{.96f,.86f,.76f},{.95f,.70f,.66f},
                                      {.3f,.3f,.35f},{.8f,.4f,.4f},{.6f,.6f,.6f},{.96f,.80f,.55f},{.9f,.4f,.5f},{.82f,.82f,.84f}};
                Vec n=unit(a.n*l+b.n*u+c.n*t);
                float side=n.x*-.393f+n.y*.703f+n.z*.593f;
                bool body=A.paint<=Hindleg || A.paint==Bib;
                if(body && clay==Plain) colour[at]=tint[Bib]*(.25f+.75f*(.5f+.5f*side));
                else colour[at]=tint[int(A.paint)]*(.55f+.45f*(.5f+.5f*side))*(A.paint<=Hindleg && A.p.x>0?.86f:1.f);
                continue;
            }
            colour[at]=coat(A.p*l+B.p*u+C.p*t,unit(a.n*l+b.n*u+c.n*t),
                            A.u*l+B.u*u+C.u*t,A.v*l+B.v*u+C.v*t,int(A.paint),
                            a.height*l+b.height*u+c.height*t,pose.blink,pose.attention,pose.pupil,pose.gazeX,pose.gazeY,lids,pose.eyes.spark,pose.jaw,a.seam*l+b.seam*u+c.seam*t,fur)*(1-dark);
        }
    }
public:
    enum Clay {Coat,Tinted,Plain} clay=Coat;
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
    void render(const Mesh& mesh,View view,int left,int width,const Posture& pose={},int cat=0){
        Surface surface;
        Skeleton rig;
        deform(mesh,pose,surface,rig,breeds[cat].shape);
        draw(mesh,surface,view,left,width,pose,Shadows(view,pose),0,cat);
    }
    void draw(const Mesh& mesh,const Surface& surface,View view,int left,int width,
              const Posture& pose,const Shadows& shadows,int dy=0,int cat=0) {
        shade(left,width,shadows,dy);
        overlay(mesh,surface,view,left,width,pose,cat,dy,&shadows);
    }
    // A whole scene in one picture. At the taskbar the paper shows below the
    // edge, like the desktop does under the live window.
    void picture(const Stage& stage,const Surface& surface,View view,int left,int width,
                 const Scene& scene,const Shadows& shadows,int dy=0) {
        if(Stage::peeks(scene,{})) {
            Shot shot;
            shot.layer=Shot::Cat;
            layer(stage,surface,view,left,width,scene.pose,shadows,dy,scene.cat,shot,true,1<<30);
            return;
        }
        shade(left,width,shadows,dy);
        for(Part each:{Part{0,stage.barAt(),false},Part{stage.heartAt(),stage.batch.indices.size(),false}}) {
            part=each;
            overlay(stage.batch,surface,view,left,width,scene.pose,scene.cat,dy,&shadows);
        }
        part={};
    }
    // One of the two layers of a visit, over whatever is on the frame. Rows
    // from `clip` down belong to the taskbar.
    void layer(const Stage& stage,const Surface& surface,View view,int left,int width,
               const Posture& pose,const Shadows& shadows,int dy,int cat,const Shot& shot,bool perched,int clip) {
        under=colour;
        std::fill(depth.begin(),depth.end(),float(View::depth));
        bottom=clip;
        shade(left,width,shadows,dy);
        if(shot.layer==Shot::Desk) {
            part={shot.empty?stage.deskAt():0,stage.barAt(),false};
            overlay(stage.batch,surface,view,left,width,pose,cat,dy,&shadows);
        } else {
            part=perched?Part{stage.barAt(),stage.heartAt(),true}:Part{stage.deskAt(),stage.barAt(),true};
            overlay(stage.batch,surface,view,left,width,pose,cat,dy,&shadows);
            if(!shot.empty) {
                part={0,stage.deskAt(),false};
                overlay(stage.batch,surface,view,left,width,pose,cat,dy,&shadows);
                part={stage.heartAt(),stage.batch.indices.size(),false};
                overlay(stage.batch,surface,view,left,width,pose,cat,dy,&shadows);
            }
        }
        part={};bottom=1<<30;under.clear();
    }
    // Paint a rectangle of the mock desktop.
    void box(int x,int y,int width,int height,Vec tint) {
        for(int j=max(0,y);j<min(h,y+height);j++) for(int i=max(0,x);i<min(w,x+width);i++) colour[j*w+i]=tint;
    }
    void shade(int left,int width,const Shadows& shadows,int dy=0) {
        int height=width*34/40,top=(h-height)/2+dy;
        for(int y=height*22/34;y<height;y++) for(int x=0;x<width;x++){
            if(y+top<0 || y+top>=min(h,bottom) || x+left<0 || x+left>=w) continue;
            float px=(x+.5f)*400/width,py=(y+.5f)*340/height;
            float transmission=1;
            for(auto s:shadows.spot)
                transmission*=1-spotAlpha(px-s.x,py-s.y,s.radius,s.opacity);
            auto& paper=colour[(y+top)*w+x+left];
            paper=paper*(1-(1-transmission)*floorFade(py));
        }
    }
    void overlay(const Mesh& mesh,const Surface& surface,View view,int left,int width,
                 const Posture& pose,int cat=0,int dy=0,const Shadows* shadows=nullptr) {
        int height=width*34/40,top=(h-height)/2+dy;
        x0=max(0,left);x1=min(w,left+width);y0=max(0,top);y1=min({h,top+height,bottom});
        std::vector<Point> projected;
        for(auto& v:surface){
            auto p=view.project(v.p);
            p.x=left+p.x*(width/400.f);p.y=top+p.y*(height/340.f);
            projected.push_back({p,view.rotate(v.n),v.p.y,v.seam});
        }
        for(size_t i=part.first;i<min(part.last,mesh.indices.size());i+=3)
            triangle(mesh.vertices.data(),mesh.indices.data()+i,projected.data(),pose,breeds[cat].fur,
                     shadows,part.hold,float(left),float(top),400.f/width);
        // Apply the same clip and premultiplied edge as the desktop surface.
        for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) {
            float a=edgeCoverage((x-left+.5f)*400/width,(y-top+.5f)*340/height);
            if(a<1) colour[y*w+x]=lerp(under.empty()?paper(x,y):under[y*w+x],colour[y*w+x],a);
        }
    }
private:
    struct Part {size_t first=0,last=size_t(-1);bool hold=false;} part;
    int bottom=1<<30;
public:
    // Marks for the review tools, drawn over the finished picture.
    void dot(Vec p,Vec tint,float r) {
        for(int y=max(0,int(p.y-r));y<=min(h-1,int(p.y+r));y++) for(int x=max(0,int(p.x-r));x<=min(w-1,int(p.x+r));x++) {
            float dx=x+.5f-p.x,dy=y+.5f-p.y;
            if(dx*dx+dy*dy<=r*r) colour[y*w+x]=tint;
        }
    }
    void line(Vec a,Vec b,Vec tint,float r) {
        int n=int(std::sqrt((b.x-a.x)*(b.x-a.x)+(b.y-a.y)*(b.y-a.y)))+1;
        for(int i=0;i<=n;i++) dot(a+(b-a)*(float(i)/n),tint,r);
    }
    void ring(Vec c,float r,Vec tint) {
        int n=max(12,int(r*2));
        for(int i=0;i<n;i++) dot(c+Vec{r*std::cos(2*pi*i/n),r*std::sin(2*pi*i/n),0},tint,.8f);
    }
    bool write(int samples) const {
        auto rgb=pixels(samples);
        return std::fwrite(rgb.data(),1,rgb.size(),stdout)==rgb.size();
    }
    std::vector<unsigned char> pixels(int samples) const {
        std::vector<unsigned char> row;
        for(int y=0;y<h;y+=samples) {
            for(int x=0;x<w;x+=samples) {
                Vec sum{};
                for(int j=0;j<samples;j++) for(int i=0;i<samples;i++)
                    sum=sum+colour[(y+j)*w+x+i];
                for(float c:{sum.x,sum.y,sum.z})
                    row.push_back(static_cast<unsigned char>(std::clamp(c/(samples*samples),0.f,1.f)*255+.5f));
            }
        }
        return row;
    }
};
}
