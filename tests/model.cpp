#include "../src/npr/view.hpp"
#include <cstdio>
#include <map>
#include <stdexcept>

using namespace paw::npr;
static void require(bool ok,const char* message){
    if(!ok) throw std::runtime_error(message);
}
int main() {
    auto mesh=Sculpt{}.build();
    auto& v=mesh.vertices;
    auto& i=mesh.indices;
    require(!v.empty() && !i.empty() && i.size()%3==0,"invalid mesh");
    std::map<std::pair<uint32_t,uint32_t>,int> edges;
    for(auto& a:v){
        require(std::isfinite(dot(a.p,a.p)+a.u+a.v) && a.p.y>=-.001f,"rest position");
        require(std::abs(dot(a.n,a.n)-1)<.0001f,"bad normal");
        require(a.paint>=0 && a.paint<=Tail && int(a.paint)==a.paint,"bad paint ID");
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
    }
    for(int frame=0;frame<=480;frame++){
        View camera(frame*2*pi/480);
        for(auto& a:v){
            Vec q=camera.project(a.p);
            require(q.x>1 && q.x<399 && q.y>1 && q.y<339 && q.z>0 && q.z<512,"clipped");
            if(frame==480){
                auto d=q-View(0).project(a.p);
                require(dot(d,d)<1.e-7f,"loop seam");
            }
        }
    }
    std::printf("%zu vertices, %zu triangles, 480 views plus seam\n",v.size(),i.size()/3);
}
