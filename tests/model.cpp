#include "../src/npr/view.hpp"
#include <cstdio>
#include <map>
#include <stdexcept>

using namespace paw::npr;
static void require(bool ok,const char* message){
    if(!ok) throw std::runtime_error(message);
}
// Compare the actual front and side silhouettes in rest space.
static void checkFace(const Mesh& mesh) {
    float brow=0,cheek=0,jaw=0,muzzle=0,eye=0,nose=0;
    float chin=201;
    for(const auto& a:mesh.vertices) {
        Vec p=a.p;
        if(a.paint==Head) {
            chin=std::min(chin,p.y);
            float x=std::abs(p.x);
            if(p.y>=235 && p.y<=245) brow=std::max(brow,x);
            if(p.y>=180 && p.y<=205) cheek=std::max(cheek,x);
            if(p.y>=140 && p.y<=150) jaw=std::max(jaw,x);
            if(p.y>=155 && p.y<=175) muzzle=std::max(muzzle,p.z);
        }
        if(a.paint==Eye) eye=std::max(eye,p.z);
        if(a.paint==Nose) nose=std::max(nose,p.z);
    }
    require(brow>.82f*cheek && brow<cheek,"narrow forehead");
    require(jaw>.64f*cheek && jaw<.84f*cheek,"lost jaw taper");
    require(chin>=132 && chin<=136,"chin height below the mouth");
    require(eye>0 && muzzle>eye+10 && nose>muzzle && nose<muzzle+6,"flat or detached muzzle");
}
int main() {
    auto mesh=Sculpt{}.build();
    auto& v=mesh.vertices;
    auto& i=mesh.indices;
    require(!v.empty() && !i.empty() && i.size()%3==0,"invalid mesh");
    require(v.size()<=7430 && i.size()/3<=14792,"smoothing increased mesh budget");
    checkFace(mesh);
    std::map<std::pair<uint32_t,uint32_t>,int> edges;
    for(auto& a:v){
        require(std::isfinite(dot(a.p,a.p)+a.u+a.v) && a.p.y>=-.001f,"rest position");
        require(std::abs(dot(a.n,a.n)-1)<.0001f,"bad normal");
        require(a.paint>=0 && a.paint<=Tongue && int(a.paint)==a.paint,"bad paint ID");
    }
    for(size_t j=0;j<i.size();j+=3){
        auto a=i[j],b=i[j+1],c=i[j+2];
        require(std::max({a,b,c})<v.size(),"invalid index");
        require(v[a].paint==v[b].paint && v[a].paint==v[c].paint,"mixed surface");
        auto n=cross(v[b].p-v[a].p,v[c].p-v[a].p);
        require(dot(n,v[a].n+v[b].n+v[c].n)>0,"degenerate or folded triangle");
        ++edges[{a,b}];++edges[{b,c}];++edges[{c,a}];
    }
    for(auto& e:edges) {
        auto [a,b]=e.first;
        require(e.second==1 && edges.count({b,a})==1,"open or non-manifold seam");
        // Limit the normal change along edges near the tips and seated rump.
        float alignment=dot(v[a].n,v[b].n);
        if(v[a].paint==Ear && std::min(v[a].p.y,v[b].p.y)>280)
            require(alignment>.87f,"sharp ear tip");
        if(v[a].paint==Bib && std::max(v[a].p.y,v[b].p.y)<52)
            require(alignment>.92f,"sharp rump");
        if(v[a].paint==Tail && std::min(v[a].u,v[b].u)>.91f)
            require(alignment>.87f,"sharp tail tip");
    }
    for(int frame=0;frame<=480;frame++){
        View camera(frame*2*pi/480);
        for(auto& a:v){
            Vec q=camera.project(a.p);
            require(q.x>1 && q.x<399 && q.y>1 && q.y<339 && q.z>0 && q.z<View::depth,"clipped");
            if(frame==480){
                auto d=q-View(0).project(a.p);
                require(dot(d,d)<1.e-7f,"loop seam");
            }
        }
    }
    std::printf("%zu vertices, %zu triangles, 480 views plus seam\n",v.size(),i.size()/3);
}
