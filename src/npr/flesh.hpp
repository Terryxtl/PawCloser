#pragma once
#include "route.hpp"
#include "sweep.hpp"

namespace paw::npr {
// Soft tissue over the posed skin. Belly, thighs and shoulders follow the bones
// on springs, keep their cross-section and give way where two parts of the cat
// press on each other. The bones never feel it, so a pose stays what it was.
//
// Where two surfaces cross, the softer one is dented along its own normal and the
// harder one backs out along the same direction. They share the thickness of the
// overlap by softness and meet in between, so neither has to know where the other
// one ended up.
namespace tissue {
constexpr float ramp(const float (&at)[6],const int (&row)[6],float j) {
    if(j<=row[0]) return at[0];
    for(int k=1;k<6;k++) if(j<=row[k])
        return at[k-1]+(at[k]-at[k-1])*(j-row[k-1])/(row[k]-row[k-1]);
    return at[5];
}
// By mesh row, from the hard pad to the hidden cap. A thigh gives far more than
// a shin.
inline constexpr int armStops[]={3,9,13,17,20,24},legStops[]={3,9,13,16,19,22};
inline constexpr float armSoft[]={.01f,.12f,.20f,.32f,.50f,.45f},legSoft[]={.01f,.12f,.16f,.36f,.85f,.85f};
inline float limb(int foot,float row) {return foot<2?ramp(armSoft,armStops,row):ramp(legSoft,legStops,row);}
inline constexpr float cheek=.25f;
// The belly hangs loose, the back does not. `front` is 1 on the belly.
inline float trunk(int row,float front) {
    return .12f+.78f*ease((front+.35f)/1.1f)*ease((row-1.5f)/3)*(1-ease((row-11)/6.f));
}
} // namespace tissue

class Flesh {
public:
    // Pick a level from the time a frame takes. It drops within a second and
    // climbs back only after a long quiet spell, so it never flickers.
    class Governor;
    // Cage nodes sit on vertices of the skin: some rows, and every second or
    // third vertex around.
    static constexpr int sheets=5; // Trunk, fore left/right, hind left/right.
    struct Grid {int sides,rings,first;const int* rows;int low,high;};
    static constexpr int trunkRows[]={3,5,7,9,11,13,15,17},armRows[]={10,13,16,19,21,23},legRows[]={10,13,15,17,19,21,23};
    static constexpr int count=16*8+2*8*6+2*10*7;
    static constexpr Grid grid(int s) {
        if(!s) return {16,8,0,trunkRows,1,19};
        if(s<3) return {8,6,128+48*(s-1),armRows,6,limbRows};
        return {10,7,224+70*(s-3),legRows,6,limbRows};
    }
    // Low resolves the contacts of the current pose and nothing else. The others
    // add the cage, at 30 or 60 steps a second.
    enum class Detail { Low,Medium,High };
    Detail detail=Detail::High;
    // Scales how far loose skin trails behind the bones. Contacts ignore it.
    float follow=1;
    // What the last call did, for tests and the frame report.
    struct Report {int steps=0,contacts=0;bool asleep=false;} report;

    explicit Flesh(const Mesh& mesh) {bind(mesh);}
    // Contacts of a single pose, without memory.
    void press(const Mesh& mesh,Surface& skin,const Proxies& body) const {
        const Near near(mesh,skin,body);
        dress(mesh,skin,near,nullptr);
    }
    // One frame. `clock` is the time of the scene, so drawing the same frame
    // twice changes nothing.
    void apply(const Mesh& mesh,Surface& skin,const Proxies& body,const Placement& root,double clock) {
        report={};
        const Near near(mesh,skin,body);
        if(detail==Detail::Low) {
            ready=false;
            dress(mesh,skin,near,nullptr);
            return;
        }
        advance(skin,near,root,clock);
        const float t=float(std::clamp(carry/period(),0.,1.));
        std::array<Vec,count> bent;
        for(int i=0;i<count;i++) bent[i]=turn(blend(before[i],offset[i],t),-root.heading);
        dress(mesh,skin,near,bent.data());
    }
    void forget() {ready=false;}
    // Largest displacement of the cage.
    float reach() const {
        float most=0;
        for(auto d:offset) most=std::max(most,dot(d,d));
        return ready?std::sqrt(most):0;
    }
private:
    static constexpr int calm=20;
    static constexpr float deepest=22;
    // Hardest push of a bone, in units per second squared. A landing stays below.
    static constexpr float jolt=6000;
    // Everything a sheet can press against: the limbs as they are drawn, and two
    // ellipsoids for the skull.
    struct Near {
        static constexpr int skull=4,count=5;
        Sweep limb[4],trunk;
        Proxy head[2];
        Sweep::Box face;
        Near(const Mesh& mesh,const Surface& skin,const Proxies& body):
            head{body.part[Proxies::Skull],body.part[Proxies::Muzzle]} {
            for(int i=0;i<4;i++) limb[i].build(skin,mesh.limb[i]);
            trunk.build(skin,mesh.trunk);
            for(auto& q:head) {
                const float r=std::max(q.ra,q.rb)*q.wide;
                for(Vec c:{q.a,q.b}) {face.add(c-Vec{r,r,r});face.add(c+Vec{r,r,r});}
            }
        }
        bool span(int sheet,int other,const Sweep::Box& box,float gap,int& first,int& last) const {
            if(other==sheet-1) return false;
            if(other==skull) return face.meets(box,gap);
            return limb[other].span(box,gap,first,last);
        }
        Sweep::Hit touch(int other,Vec p,int first,int last) const {
            if(other<skull) return limb[other].touch(p,first,last);
            const auto a=paw::npr::touch(head[0],p,0),b=paw::npr::touch(head[1],p,0);
            const auto& hit=a.depth>b.depth?a:b;
            return {hit.depth,hit.normal,0};
        }
        // Shoulders and hips end inside the trunk, where nothing shows.
        float shown(Vec p) const {return 1-ease((trunk.touch(p).depth-1)/7);}
        // Way out of a solid in a given direction.
        float leave(int other,Vec p,Vec way,Sweep::Hit hit,int first,int last) const {
            constexpr float far=30;
            first=std::max(1,first-6);last=std::min(limbRows-1,last+6);
            // The depth is a safe step. Close in once outside.
            float in=0,out=0;
            while(in<far) {
                out=in+std::max(hit.depth,3.f);
                hit=touch(other,p+way*out,first,last);
                if(hit.depth<=0) break;
                in=out;
            }
            for(int i=0;i<4 && in<far;i++) {
                const float middle=.5f*(in+out);
                (touch(other,p+way*middle,first,last).depth>0?in:out)=middle;
            }
            return std::min(.5f*(in+out),far);
        }
    };
    // Skin has to move this far in this direction to clear its neighbour.
    struct Press {Vec way{0,1,0};float need=-1e6f;};
    struct Contact {int node;Vec way;float need,push;};
    struct Cheek {uint32_t id;float mask;};
    std::array<uint32_t,count> ids{};
    std::array<float,count> soft{},rate{};
    // World axes, relative to the posed skin.
    std::array<Vec,count> offset{},before{},speed{},bone{},goal{},slept{};
    std::vector<Cheek> cheeks;
    std::vector<Contact> contacts;
    bool ready=false;
    double last=0,carry=0;
    int quiet=0;

    double period() const {return detail==Detail::High?1./60:1./30;}
    int passes() const {return detail==Detail::High?6:4;}

    void bind(const Mesh& mesh) {
        for(int s=0;s<sheets;s++) {
            const auto g=grid(s);
            const auto& sheet=s?mesh.limb[s-1]:mesh.trunk;
            for(int r=0;r<g.rings;r++) for(int k=0;k<g.sides;k++) {
                const int i=g.first+r*g.sides+k;
                ids[i]=sheet.at(g.rows[r],k*(sheet.sides/g.sides));
                const float front=mesh.vertices[ids[i]].v;
                soft[i]=s?tissue::limb(s-1,float(g.rows[r]))*(.88f-.12f*front):tissue::trunk(g.rows[r],front);
                rate[i]=2*pi*(12.5f-9*std::sqrt(soft[i]));
            }
        }
        for(size_t i=0;i<mesh.vertices.size();i++) {
            const auto& q=mesh.vertices[i];
            if(mesh.bindings[i].part!=Part::Skull || int(q.paint)!=Head) continue;
            const float mask=ease((std::abs(q.p.x)-30)/24)*(1-ease((q.p.y-204)/24));
            if(mask>0) cheeks.push_back({uint32_t(i),mask});
        }
    }
    // The hidden end of a limb. A cheek covers more of it than the trunk.
    static float edge(float row,int other=0) {return 1-ease(other==Near::skull?(row-16)/3:(row-21)/4);}
    // `own` is the softness of the skin at p and `normal` points out of it.
    static Press meet(const Near& near,int other,Vec p,Vec normal,float own,float fade,int first,int last) {
        const auto hit=near.touch(other,p,first,last);
        if(hit.depth<-6) return {};
        fade*=near.shown(p);
        if(fade<=0) return {};
        const bool face=other==Near::skull;
        const float its=face?tissue::cheek:tissue::limb(other,hit.row);
        // The skull is far wider than anything that leans on it.
        const float soft=face?0:ease(.5f+(own-its)/.3f);
        Vec way=normal*-1;
        if(soft<1) {
            // Between equals the two directions agree, or the skin trusts itself.
            const Vec mean=hit.normal*(1-soft)+way*soft;
            const float length=dot(mean,mean);
            if(length>.1f) way=mean*(1/std::sqrt(length));
        }
        // Skin cannot follow the steep edge of a dent, so its walls slope.
        const float depth=hit.depth>0 && soft>0?std::min(near.leave(other,p,way,hit,first,last),2.5f*hit.depth):hit.depth;
        const float share=own/(own+its)*fade*edge(hit.row);
        return {way,std::min(depth,0.f)+share*std::min(paw::npr::press(depth+1,2),deepest)};
    }
    // Skin that hardly moves keeps its shape for free.
    bool rest(const Surface& skin,const std::array<Vec,count>& to) {
        if(quiet<calm) return false;
        float moved=0;
        for(int i=0;i<count;i++) {
            const Vec d=skin[ids[i]].p-slept[i],w=to[i]-goal[i];
            moved=std::max({moved,dot(d,d),4*dot(w,w)});
        }
        if(moved<.8f*.8f) return true;
        quiet=0;carry=0;
        speed.fill({0,0,0});bone.fill({0,0,0});
        return false;
    }
    void advance(const Surface& skin,const Near& near,const Placement& root,double clock) {
        const double passed=clock-last;
        if(ready && passed==0) return;
        std::array<Vec,count> to;
        for(int i=0;i<count;i++) to[i]=root.world(skin[ids[i]].p);
        last=clock;
        const Vec leap=to[0]-goal[0];
        const float cut=float(40+3000*passed);
        // A cut to another scene leaves nothing to swing from.
        if(!ready || passed<0 || passed>.25 || dot(leap,leap)>cut*cut) {
            ready=true;carry=0;quiet=0;goal=to;
            offset.fill({0,0,0});speed.fill({0,0,0});bone.fill({0,0,0});
            collect(skin,near,root.heading);
            relax(to,bone,float(period()));
            speed.fill({0,0,0});
            before=offset;
            return;
        }
        if(rest(skin,to)) {
            report.asleep=true;
            goal=to;
            return;
        }
        std::array<Vec,count> pace;
        float fast=0;
        for(int i=0;i<count;i++) {
            pace[i]=(to[i]-goal[i])*float(1/passed);
            fast=std::max(fast,dot(pace[i],pace[i]));
        }
        goal=to;
        const double h=period();
        carry+=passed;
        const int steps=int(carry/h+1.e-6);
        carry-=steps*h;
        if(steps) collect(skin,near,root.heading);
        // Limbs that whip about need shorter steps.
        const int parts=fast*float(h*h)>12*12?2:1;
        for(int k=0;k<steps;k++) {
            before=offset;
            for(int p=0;p<parts;p++) relax(to,pace,float(h/parts));
            float still=0;
            for(int i=0;i<count;i++) {
                const Vec d=offset[i]-before[i];
                still=std::max(still,dot(d,d));
            }
            quiet=still<.02f*.02f?quiet+1:0;
        }
        if(quiet>=calm) {
            before=offset;
            for(int i=0;i<count;i++) slept[i]=skin[ids[i]].p;
        }
    }
    void collect(const Surface& skin,const Near& near,float heading) {
        contacts.clear();
        // The trunk is left out: limbs grow out of it and a fillet joins them.
        for(int s=1;s<sheets;s++) {
            const auto g=grid(s);
            for(int r=0;r<g.rings;r++) {
                Sweep::Box box;
                const int start=g.first+r*g.sides;
                for(int i=start;i<start+g.sides;i++) box.add(skin[ids[i]].p);
                for(int other=0;other<Near::count;other++) {
                    int first=0,last=0;
                    if(!near.span(s,other,box,6,first,last)) continue;
                    for(int i=start;i<start+g.sides;i++) {
                        const auto& q=skin[ids[i]];
                        const auto hit=meet(near,other,q.p,q.n,soft[i],edge(float(g.rows[r]),other),first,last);
                        if(hit.need>-6) contacts.push_back({i,turn(hit.way,heading),hit.need,0});
                    }
                }
            }
        }
        report.contacts=int(contacts.size());
    }
    // One step of extended position based dynamics (Macklin, Mueller and
    // Chentanez, "XPBD", 2016): stiffness does not depend on the iteration count.
    void relax(const std::array<Vec,count>& to,const std::array<Vec,count>& pace,float h) {
        const std::array<Vec,count> start=offset;
        std::array<Vec,count> spring{},side{},along{};
        std::array<float,sheets*8> area{};
        float full[sheets*8];Vec facing[sheets*8];
        const float inverse=1/(h*h),slack=follow*follow;
        // The bones change speed and the flesh does not.
        for(int i=0;i<count;i++) {
            Vec kick=bone[i]-pace[i];
            const float force=std::sqrt(dot(kick,kick));
            if(force>jolt*h) kick=kick*(jolt*h/force);
            speed[i]=speed[i]+kick;
            offset[i]=offset[i]+speed[i]*h;
        }
        for(int s=0;s<sheets;s++) {
            const auto g=grid(s);
            for(int r=0;r<g.rings;r++) {
                const Vec* ring=&to[g.first+r*g.sides];
                Vec n{0,0,0};
                for(int k=1;k+1<g.sides;k++) n=n+cross(ring[k]-ring[0],ring[k+1]-ring[0]);
                const float twice=std::sqrt(std::max(1.e-6f,dot(n,n)));
                full[s*8+r]=.5f*twice;facing[s*8+r]=n*(1/twice);
            }
        }
        for(auto& hit:contacts) hit.push=0;
        for(int pass=passes();pass>0;pass--) {
            // Anchors to the posed skin.
            for(int i=0;i<count;i++) {
                const float w=soft[i],a=slack*w*inverse/(rate[i]*rate[i]);
                const Vec change=(offset[i]+spring[i]*a)*(-1/(w+a));
                spring[i]=spring[i]+change;offset[i]=offset[i]+change*w;
            }
            // Edges keep their length and direction.
            const float stretch=slack*3.e-4f*inverse;
            auto link=[&](int a,int b,Vec& load) {
                const Vec change=(offset[a]-offset[b]+load*stretch)*(-1/(soft[a]+soft[b]+stretch));
                load=load+change;
                offset[a]=offset[a]+change*soft[a];offset[b]=offset[b]-change*soft[b];
            };
            for(int s=0;s<sheets;s++) {
                const auto g=grid(s);
                for(int r=0;r<g.rings;r++) for(int k=0;k<g.sides;k++) {
                    const int i=g.first+r*g.sides+k;
                    link(i,g.first+r*g.sides+(k+1)%g.sides,side[i]);
                    if(r+1<g.rings) link(i,i+g.sides,along[i]);
                }
            }
            // Every section keeps its area. What is pressed in here bulges there.
            for(int s=0;s<sheets;s++) {
                const auto g=grid(s);
                for(int r=0;r<g.rings;r++) {
                    const int first=g.first+r*g.sides,id=s*8+r;
                    const Vec n=facing[id];
                    Vec at[16],grade[16];
                    for(int k=0;k<g.sides;k++) at[k]=to[first+k]-to[first]+offset[first+k];
                    float twice=0,sum=0;
                    for(int k=0;k<g.sides;k++) {
                        const Vec a=at[(k+g.sides-1)%g.sides],b=at[(k+1)%g.sides];
                        grade[k]=cross(b-a,n)*.5f;
                        twice+=dot(cross(at[k],b),n);
                        sum+=soft[first+k]*dot(grade[k],grade[k]);
                    }
                    const float loose=1.e-4f*inverse;
                    const float change=-(.5f*twice-full[id]+loose*area[id])/(sum+loose);
                    area[id]+=change;
                    for(int k=0;k<g.sides;k++) offset[first+k]=offset[first+k]+grade[k]*(soft[first+k]*change);
                }
            }
            // One-sided contacts, last so that they hold when the step ends.
            for(auto& hit:contacts) {
                const float change=hit.need-dot(offset[hit.node],hit.way);
                if(change<=0) continue;
                hit.push+=change;
                offset[hit.node]=offset[hit.node]+hit.way*change;
            }
            for(int i=0;i<count;i++) offset[i].y=std::max(offset[i].y,std::min(0.f,.6f-to[i].y));
        }
        // Skin that is pressed together drags along instead of sliding.
        for(auto& hit:contacts) if(hit.push>0) {
            const int i=hit.node;
            Vec slip=offset[i]-start[i];
            slip=slip-hit.way*dot(slip,hit.way);
            const float length=std::sqrt(dot(slip,slip));
            if(length>1.e-4f) offset[i]=offset[i]-slip*std::min(1.f,.4f*hit.push/length);
        }
        for(int i=0;i<count;i++) {
            const float most=3+11*soft[i],length=std::sqrt(dot(offset[i],offset[i]));
            if(length>most) offset[i]=offset[i]*(most/length);
            speed[i]=(offset[i]-start[i])*(std::exp(-.36f*rate[i]*h)/h);
        }
        bone=pace;
        report.steps++;
    }
    // Spread the cage over the skin, resolve what is left of the contacts there
    // and turn the normals along.
    void dress(const Mesh& mesh,Surface& skin,const Near& near,const Vec* bent) const {
        for(int s=0;s<sheets;s++) sheet(s?mesh.limb[s-1]:mesh.trunk,skin,near,s,bent);
        squeeze(skin,near);
    }
    void sheet(const Sheet& mesh,Surface& skin,const Near& near,int s,const Vec* bent) const {
        constexpr int widest=32,first=2;
        const auto g=grid(s);
        const int end=s?23:18,step=mesh.sides/g.sides,sides=mesh.sides;
        using Row=std::array<Vec,widest>;
        Row moved[limbRows+1],ring[8];
        std::array<bool,limbRows+1> busy{};
        auto spline=[](Vec a,Vec b,Vec c,Vec d,float t) {
            return b+((c-a)+((a*2-b*5+c*4-d)+(b*3-a-c*3+d)*t)*t)*(.5f*t);
        };
        // Around the rings of the cage first, then from ring to ring.
        if(bent) for(int r=0;r<g.rings;r++) {
            const Vec* at=bent+g.first+r*g.sides;
            for(int k=0;k<g.sides;k++) for(int m=0;m<step;m++)
                ring[r][k*step+m]=spline(at[(k+g.sides-1)%g.sides],at[k],at[(k+1)%g.sides],at[(k+2)%g.sides],float(m)/step);
        }
        for(int j=first;j<=end;j++) {
            moved[j].fill({0,0,0});
            if(bent && j>g.low) {
                int r=-1;
                while(r+1<g.rings && g.rows[r+1]<=j) ++r;
                const int lo=r<0?g.low:g.rows[r],hi=r+1<g.rings?g.rows[r+1]:g.high;
                for(int k=0;k<sides;k++) {
                    auto at=[&](int q) {return q<0 || q>=g.rings?Vec{0,0,0}:ring[q][k];};
                    moved[j][k]=spline(at(r-1),at(r),at(r+1),at(r+2),float(j-lo)/(hi-lo));
                }
                busy[j]=true;
            }
            Sweep::Box box;
            for(int k=0;k<sides;k++) box.add(skin[mesh.at(j,k)].p);
            for(int other=0;s && other<Near::count;other++) {
                int from=0,to=0;
                if(!near.span(s,other,box,bent?4:1,from,to)) continue;
                for(int k=0;k<sides;k++) {
                    const auto& q=skin[mesh.at(j,k)];
                    const auto hit=meet(near,other,q.p,q.n,tissue::limb(s-1,float(j)),edge(float(j),other),from,to);
                    const float extra=hit.need-dot(moved[j][k],hit.way);
                    if(extra<=0) continue;
                    moved[j][k]=moved[j][k]+hit.way*extra;
                    busy[j]=true;
                }
            }
        }
        int low=limbRows,high=0;
        for(int j=first;j<=end;j++) if(busy[j]) {low=std::min(low,j);high=std::max(high,j);}
        if(low>high) return;
        Row old[limbRows+1];
        const int a=low-1,b=high+1;
        for(int j=a;j<=b;j++) for(int k=0;k<sides;k++) old[j][k]=Fillet::facing(skin,mesh,j,k);
        for(int j=low;j<=high;j++) if(busy[j]) for(int k=0;k<sides;k++) {
            auto& q=skin[mesh.at(j,k)];
            // The seam between two shells belongs to both and holds on.
            q.p=q.p+moved[j][k]*(1-.6f*ease(2*q.seam-1));
        }
        for(int j=a;j<=b;j++) for(int k=0;k<sides;k++) {
            auto& q=skin[mesh.at(j,k)];
            q.n=unit(q.n+Fillet::facing(skin,mesh,j,k)-old[j][k]);
        }
    }
    // A paw or a shoulder dents the cheek. Eyes, nose and mouth stay as drawn.
    void squeeze(Surface& skin,const Near& near) const {
        for(int i=0;i<4;i++) {
            if(!near.face.meets(near.limb[i].all,1)) continue;
            for(auto cheek:cheeks) {
                auto& q=skin[cheek.id];
                Sweep::Box point;
                point.add(q.p);
                int first,last;
                if(!near.limb[i].span(point,3,first,last)) continue;
                const auto hit=near.limb[i].touch(q.p,first,last);
                if(hit.depth<=-3) continue;
                const float mine=tissue::cheek/(tissue::cheek+tissue::limb(i,hit.row))*
                    ease(-1.4f*dot(hit.normal,q.n))*edge(hit.row,Near::skull);
                q.p=q.p-q.n*(cheek.mask*mine*std::min(paw::npr::press(hit.depth+1,2),12.f));
            }
        }
    }
};
class Flesh::Governor {
    int level=int(Detail::High),slow=0,quick=0;
public:
    static constexpr float heavy=6,light=2.5f; // Milliseconds of CPU time.
    Detail detail() const {return Detail(level);}
    void frame(float ms) {
        slow=ms>heavy?slow+2:std::max(0,slow-1);
        quick=ms<light?quick+1:std::max(0,quick-30);
        if(slow>=60 && level>0) {--level;slow=quick=0;}
        if(quick>=1800 && level<int(Detail::High)) {++level;slow=quick=0;}
    }
};
} // namespace paw::npr
