#pragma once
#include "workbench.hpp"
#include "contact.hpp"
#include "flesh.hpp"

namespace paw::npr {
// One picture shows the whole trip. A desktop splits it in two layers: the
// desk stays where it is and the cat travels in a picture of its own, with the
// props and the taskbar cut out of it. All offsets are logical pixels.
struct Shot {
    enum Layer {Whole,Desk,Cat} layer=Whole;
    float x=0,y=0;  // moves the picture without changing what is in it
    float shade=1;  // floor shadows, shared between the layers at a hand-over
    bool empty=false; // the desk without its cat
};
// Columns of the picture with something in them, in logical pixels.
struct Extent {
    static constexpr float full=400;
    float left=full,right=0;
    static Extent whole() {return {0,full};}
    void add(float a,float b) {
        left=std::min(left,std::max(a,0.f));
        right=std::max(right,std::min(b,full));
    }
};
// The columns a window has to keep. It widens at once and narrows only after
// a pause, so that breathing and short gestures leave it alone.
class Footprint {
    static constexpr float margin=6,step=10;
    static constexpr int patience=45; // frames
    Extent held=Extent::whole();
    int spare=0;
public:
    Extent follow(const Extent& drawn) {
        Extent next=Extent::whole();
        if(drawn.left<drawn.right) next={std::max(0.f,std::floor((drawn.left-margin)/step)*step),
                                         std::min(Extent::full,std::ceil((drawn.right+margin)/step)*step)};
        const bool same=next.left==held.left && next.right==held.right;
        if(next.left<held.left || next.right>held.right) {
            held.add(next.left,next.right);
            spare=0;
        } else if(same) spare=0;
        else if(++spare>=patience) {held=next;spare=0;}
        return held;
    }
};
// Rigid props share the cat's depth buffer and immutable index stream.
// The prop vertices store pigment in the rest slot and position in the
// dynamic slot. Only the key caps and mouse translate relative to the desk.
class Stage {
    struct Group {size_t first,last; Key key;};
    Surface props;
    size_t rimStart=0,heartStart=0;
    size_t rimIndex=0,heartIndex=0;
    // The far edge of the bar hides the cat. The front of it sits under the toes.
    static constexpr Vec brim{Bench::rim.x,Bench::rim.y,Bench::rim.z-24};
    size_t consoleStart=0,platterStart[2]{},dialStart=0,sliderStart=0;
    std::vector<Group> groups;
    void face(Vec a,Vec b,Vec c,Vec d,Vec pigment) {
        Vec n=unit(cross(b-a,c-a));
        auto i=uint32_t(batch.vertices.size());
        for(Vec p:{a,b,c,d}) {
            batch.vertices.push_back({pigment,{},0,0,Prop});
            props.push_back({p,n});
        }
        batch.indices.insert(batch.indices.end(),{i,i+1,i+2,i,i+2,i+3});
    }
    // Octagonal footprint with a bevel at the upper edge.
    void block(Vec top,float x,float z,float height,float corner,float bevel,Vec pigment) {
        auto ring=[&](float down,float inset) {
            float w=x-inset,d=z-inset,c=corner-inset*.5f;
            std::array<Vec,8> r={Vec{-w+c,0,d},{w-c,0,d},{w,0,d-c},{w,0,-d+c},
                {w-c,0,-d},{-w+c,0,-d},{-w,0,-d+c},{-w,0,d-c}};
            for(auto& v:r) v=v+top-Vec{0,down,0};
            return r;
        };
        auto base=ring(height,0),rim=ring(bevel,0),cap=ring(0,bevel);
        for(int i=0;i<8;i++) {
            int j=(i+1)%8;
            face(base[i],base[j],rim[j],rim[i],pigment*.82f);
            face(rim[i],rim[j],cap[j],cap[i],pigment*.96f);
        }
        for(int i=1;i<7;i+=2) face(cap[0],cap[i],cap[i+1],cap[i+2],pigment);
    }
    // A flat disc with a bevelled edge. Rings of (radius, pigment) from the outside in.
    void disc(Vec top,float height,std::initializer_list<std::pair<float,Vec>> rings) {
        constexpr int n=28;
        auto at=[&](float r,int i,float down) {
            float a=i*2*pi/n;
            return top+Vec{r*std::sin(a),-down,r*std::cos(a)};
        };
        float outer=rings.begin()->first;
        Vec edge=rings.begin()->second;
        for(int i=0;i<n;i++) {
            face(at(outer,i,height),at(outer,i+1,height),at(outer,i+1,.7f),at(outer,i,.7f),edge*.8f);
            face(at(outer,i,.7f),at(outer,i+1,.7f),at(outer-.7f,i+1,0),at(outer-.7f,i,0),edge*1.25f);
        }
        for(auto ring=rings.begin();ring!=rings.end();++ring) {
            float r=ring==rings.begin()?outer-.7f:ring->first;
            float in=ring+1==rings.end()?0:(ring+1)->first;
            for(int i=0;i<n;i++)
                face(at(r,i,0),at(r,i+1,0),at(in,i+1,0),at(in,i,0),ring->second);
        }
    }
    // Built around its resting place and moved as a few rigid parts.
    void console() {
        Vec shell{.98f,.80f,.60f},body{.33f,.25f,.24f},vinyl{.145f,.125f,.135f},groove{.21f,.18f,.19f};
        Vec orange{1,.51f,.14f},cream{1,.94f,.82f};
        consoleStart=props.size();
        block({0,8,105},84,30,8,5,2,shell);
        block({0,11,105},81.5f,27.5f,4,3,.8f,body);
        constexpr Vec tint[]={{.90f,.36f,.30f},{.93f,.66f,.24f},{.36f,.70f,.55f},{.34f,.56f,.84f}};
        for(int k=0;k<Console::padCount;k++) {
            size_t start=props.size();
            block(Console::pad(k),5.3f,5.3f,5,1.3f,.7f,tint[k%4]*.80f);
            for(size_t i=start;i<props.size();i++) {
                auto& v=batch.vertices[cat.vertices.size()+i];
                v.u=float(Console::litBase+k);v.v=1;
            }
        }
        block(Console::slider(.5f)-Vec{0,2.6f,0},12.5f,1.1f,1.2f,.5f,.2f,vinyl);
        for(int i=0;i<2;i++) {
            platterStart[i]=props.size();
            Vec c=Console::platter(i);
            disc(c,6,{{Console::radius,groove},{20.5f,vinyl},{17.5f,groove},{17,vinyl},{13.5f,groove},{13,vinyl},
                      {7.5f,i?Vec{.34f,.62f,.80f}:orange},{1.3f,cream}});
            // One pale mark near the rim makes the rotation readable.
            block(c+Vec{0,.12f,19},1.5f,2,.2f,.5f,.05f,cream);
        }
        dialStart=props.size();
        disc(Console::dial,5,{{6.5f,cream},{5.2f,shell},{1,shell}});
        block(Console::dial+Vec{0,.12f,3.4f},.7f,2.4f,.2f,.2f,.05f,orange);
        sliderStart=props.size();
        block(Console::slider(.5f),3.6f,4.6f,5,1,.7f,cream);
        block(Console::slider(.5f)+Vec{0,.12f,0},.6f,3.6f,.2f,.2f,.05f,orange);
    }
    // The taskbar of a picture without a desktop: a dark strip and a few icons.
    void bar() {
        const float top=Bench::rim.y,back=brim.z,front=Bench::rim.z+2;
        constexpr Vec slate{.17f,.19f,.24f};
        auto panel=[&](float x,float y,float w,float h,float z,Vec pigment) {
            face({x-w,y-h,z},{x+w,y-h,z},{x+w,y+h,z},{x-w,y+h,z},pigment);
        };
        face({-560,top,front},{560,top,front},{560,top,back},{-560,top,back},slate*1.5f);
        panel(0,top-300,560,300,front,slate);
        panel(0,top-.6f,560,.6f,front+.2f,slate*1.9f);
        constexpr Vec icon[]={{.36f,.66f,.92f},{.95f,.76f,.36f},{.54f,.78f,.58f},{.86f,.52f,.46f}};
        for(int i=0;i<4;i++) {
            float x=-27+18.f*i,y=top-34;
            panel(x,y,5.4f,4,front+.3f,icon[i]);
            panel(x,y,4,5.4f,front+.3f,icon[i]);
        }
        for(size_t i=rimStart;i<props.size();i++) batch.vertices[cat.vertices.size()+i].v=Hold;
    }
public:
    // Marks the bar in the unused prop UV. Lit controls use positive numbers.
    static constexpr float Hold=-1;
    const Board& board;
    Mesh cat=Sculpt{}.build();
    Mesh batch=cat;
    const Flesh firm{cat};
    explicit Stage(const Board& keys=Board::compact()):board(keys) {
        Vec cream{1,.94f,.82f},orange{1,.51f,.14f},mocha{.40f,.26f,.21f};
        block({-5,7,106},82,29,7,4,2,{.92f,.74f,.55f});
        block({-5,8,106},79.5f,27,1.2f,2,.4f,mocha);
        for(int r=0;r<Board::rowCount;r++) for(int c=0;c<int(board.row(r).size());c++) {
            Key key{r,c};
            auto& cap=board.cap(key);
            auto start=props.size();
            Vec tint=cap.scan==0x01?orange:cream;
            block(Bench::key(key,board),cap.w-.48f,cap.d-.48f,6.5f,1.4f,.85f,tint);
            // Two overlapping blocks make the wider upper half of a tall Enter.
            if(cap.step) block({cap.x+.125f*board.pitch,Bench::keyHeight,cap.z+.5f*board.depth},
                               .75f*board.pitch-.48f,.5f*board.depth-.48f,6.5f,1.4f,.85f,tint);
            // Unused prop UV carries a stable cap ID for the highlight.
            for(size_t i=start;i<props.size();++i)
                batch.vertices[cat.vertices.size()+i].u=float(board.id(key));
            groups.push_back({start,props.size(),key});
        }
        size_t start=props.size();
        Vec m=Bench::mouseRest;
        block(m-Vec{0,14,0},14,22,5,10,1,mocha);
        block(m,15,23,15,11,5.5f,cream);
        block(m+Vec{0,.1f,9},.45f,8,.35f,.24f,.1f,mocha);
        block(m+Vec{0,.2f,13},2.1f,4,2,1.6f,.8f,orange);
        groups.push_back({start,props.size(),{-1,-1}});
        console();
        rimStart=props.size();
        rimIndex=batch.indices.size();
        bar();
        // A small camera-facing heart. The fan collapses to a point at rest.
        heartStart=props.size();
        heartIndex=batch.indices.size();
        auto vertex=[&](Vec p) {
            batch.vertices.push_back({{1,.30f,.39f},{},0,0,Prop});
            props.push_back({p,{0,0,1}});
        };
        auto center=uint32_t(batch.vertices.size());
        vertex({});
        for(int i=0;i<48;i++) {
            float a=i*pi/24,x=std::sin(a);
            vertex({16*x*x*x,13*std::cos(a)-5*std::cos(2*a)-2*std::cos(3*a)-std::cos(4*a),0});
            batch.indices.insert(batch.indices.end(),{center,center+1+(i+1u)%48,center+1+i});
        }
    }
    // Bones first, then the flesh around them.
    void dress(int breed,const Posture& pose,const Placement& root,double clock,
               Surface& out,Skeleton& rig,Flesh* loose=nullptr,float give=1) const {
        Proxies body;
        deform(cat,pose,out,rig,breeds[breed].shape,&body);
        if(!loose) return firm.press(cat,out,body);
        loose->follow=give;
        loose->apply(cat,out,body,root,clock);
    }
    // Index ranges of the cat, the desk, the bar and the heart, in this order.
    size_t deskAt() const {return cat.indices.size();}
    size_t barAt() const {return rimIndex;}
    size_t heartAt() const {return heartIndex;}
    // Height of the bar in a picture of the visit.
    static constexpr float edge=238;
    static float ledgeView(const Scene& s,const Shot& shot) {
        return shot.layer==Shot::Whole?s.follow:shot.layer==Shot::Cat && s.perched?1.f:0.f;
    }
    static constexpr float deskZoom=.91f,barZoom=1.2f,deskLift=.30f,barLift=.08f;
    static View camera(float angle,const Scene& s,const Shot& shot={}) {
        float k=s.guest.cat>=0?0:ledgeView(s,shot);
        // The bar faces the viewer whichever way the desk is turned.
        if(k) angle=std::remainder(angle,2*pi)*(1-k);
        return View(angle,deskLift+(barLift-deskLift)*k);
    }
    // How far a leap has left the side of the desk.
    static Vec beyond(Vec at) {
        constexpr float side=167,front=55;
        return {at.x-std::clamp(at.x,-side,side),at.y,std::max(0.f,at.z-front)};
    }
    // Where the desk layer shows a point of the room, seen from the front.
    static Point onDesk(Vec world) {
        auto p=View(0,deskLift).project(Vec{0,150,0}+(world-Vec{0,144,25})*deskZoom);
        return {p.x,p.y};
    }
    // What a composed picture covers from side to side.
    Extent extent(const View& view,const Scene& s,const Surface& out,const Surface& second,
                  const Shadows& shadows,const Shot& shot={}) const {
        // The mock taskbar of a single picture runs from edge to edge.
        if(shot.layer==Shot::Whole && s.depart>0) return Extent::whole();
        Extent e;
        auto cover=[&](const Surface& surface,size_t from,size_t to) {
            for(size_t i=from;i<to;i++) {
                float x=view.project(surface[i].p).x;
                // A newcomer on its way does not count until it is in sight.
                if(x>0 && x<Extent::full) e.add(x,x);
            }
        };
        const size_t desk=cat.vertices.size();
        if(!shot.empty) {
            cover(out,0,desk);
            if(s.heart>0) cover(out,desk+heartStart,out.size());
            for(auto& spot:shadows.spot) if(spot.opacity>.02f) e.add(spot.x-spot.radius,spot.x+spot.radius);
        }
        cover(out,desk,desk+rimStart);
        if(s.guest.cat>=0) cover(second,0,second.size());
        return e;
    }
    // The guest has its own stream but the same framing, floor and depth.
    // Loose skin needs the frames in order and keeps its state outside.
    Shadows compose(const View& view,const Scene& s,Surface& out,
                    Surface* second=nullptr,Shadows* secondShadows=nullptr,
                    Flesh* loose=nullptr,Flesh* secondLoose=nullptr,const Shot& shot={}) const {
        Skeleton rig;
        if(shot.empty) out.assign(cat.vertices.size(),{});
        else dress(s.cat,s.pose,s.root,s.clock,out,rig,loose,s.give);
        const bool pair=s.guest.cat>=0;
        // Behaviors at the desk are centred on the cat. The desk keeps still
        // during a visit, except that a single picture has to follow the walk.
        const float k=pair?0:ledgeView(s,shot);
        Vec subject=pair?Vec{s.pan,0,0}:s.depart>0?Vec{}:s.root.origin;
        if(!pair && s.depart>0 && shot.layer==Shot::Whole) {
            // Look a little below a stretched jump. A view from the side also
            // has to follow the way to the front.
            const float fall=std::min(0.f,s.root.origin.y);
            subject={Visit::view(s.root.origin.x),fall-20*ease(-fall/50),s.root.origin.z*view.sine*view.sine};
        }
        float roll=s.pose.bodyRoll;
        float rest=pair?0:ease(-s.root.origin.z/78)*ease(s.pose.chest)*(1-s.depart);
        // A single picture steps back a little to keep a walking cat inside.
        float room=!pair && shot.layer==Shot::Whole?.05f*s.depart*(1-k):0;
        float zoom=deskZoom-s.margin-room-.05f*rest-.33f*s.wide+(barZoom-deskZoom)*k*k*k;
        Vec focus=subject+Vec{0,144-14*s.wide,25};
        // A lying cat is longer than it is tall. Centre the whole flank.
        float coil=s.pose.coil;
        focus=focus-Vec{0,20*rest,0}+turn({-24*roll-26*coil,0,-15*std::abs(roll)-26*coil},pair?0:s.root.heading);
        const Vec right{view.cosine,0,view.sine},front{-view.sine*view.tilt,view.lift,view.cosine*view.tilt};
        const Vec up=cross(front,right);
        // Zoom about the bar so that it never leaves its line.
        Vec anchor=blend(Vec{0,150,0},Vec{0,150,0}+up*(170-edge),k)+right*shot.x-up*shot.y;
        focus=blend(focus,brim,k);
        if(k && shot.layer==Shot::Whole) focus.x=s.line;
        // The desk sits in the middle of the depth range. Follow a long fall.
        if(shot.layer==Shot::Cat && !s.perched) anchor=anchor-front*(zoom*dot(front,beyond(s.root.origin)));
        auto frame=[&](Vec world){return anchor+(world-focus)*zoom;};
        auto put=[&](Surface& surface,const Placement& root) {
            for(auto& v:surface) {
                v.p=frame(root.world(v.p));
                v.n=turn(v.n,root.heading);
            }
        };
        put(out,s.root);
        // A jump passes behind the bar of a single picture with all four paws.
        if(!pair && shot.layer==Shot::Whole && !s.perched && s.root.origin.y<0) {
            float closest=-1e6f;
            for(auto& v:out) closest=std::max(closest,dot(v.p,front));
            const Vec back=front*std::max(0.f,closest+4-dot(frame(brim),front));
            for(auto& v:out) v.p=v.p-back;
        }
        size_t offset=out.size();
        out.insert(out.end(),props.begin(),props.end());
        for(auto group:groups) {
            Vec delta=group.key.row<0?s.bench.mouse-Bench::mouseRest:
                      Vec{0,-s.bench.drop(group.key),0};
            for(size_t i=group.first;i<group.last;i++) out[offset+i].p=props[i].p+delta;
        }
        // The keyboard and the console trade places. A hidden prop shrinks to
        // a point, so the immutable index buffer still draws nothing for it.
        float swap=s.deck.swap,away=1-ease(swap/.55f),here=ease((swap-.45f)/.55f);
        auto shrink=[&](size_t from,size_t to,Vec about,float k) {
            if(k!=1) for(size_t i=from;i<to;i++) out[offset+i].p=about+(out[offset+i].p-about)*k;
        };
        auto mouse=groups.back();
        shrink(0,mouse.first,{-5,0,106},away);
        shrink(mouse.first,mouse.last,s.bench.mouse-Vec{0,19,0},away);
        if(here>0) {
            for(auto hit:s.deck.hit) if(hit.pad>=0) for(size_t i=consoleStart;i<platterStart[0];i++)
                if(batch.vertices[cat.vertices.size()+i].u==float(Console::litBase+hit.pad)) out[offset+i].p.y-=hit.drop;
            auto spin=[&](size_t from,size_t to,Vec about,float angle) {
                for(size_t i=from;i<to;i++) {
                    auto& v=out[offset+i];
                    v.p=about+turn(v.p-about,angle);
                    v.n=turn(v.n,angle);
                }
            };
            spin(platterStart[0],platterStart[1],Console::platter(0),s.deck.platter[0]);
            spin(platterStart[1],dialStart,Console::platter(1),s.deck.platter[1]);
            spin(dialStart,sliderStart,Console::dial,s.deck.dial);
            float slide=Console::slider(s.deck.slider).x-Console::slider(.5f).x;
            for(size_t i=sliderStart;i<rimStart;i++) out[offset+i].p.x+=slide;
        }
        shrink(consoleStart,rimStart,{0,0,105},here);
        for(size_t i=offset;i<offset+heartStart;i++) out[i].p=frame(out[i].p);
        Vec center=Vec{0,150,0}+right*(113+shot.x)+up*(92+14*s.heart-shot.y)+front*185;
        for(size_t i=heartStart;i<props.size();i++) {
            Vec q=props[i].p*s.heart;
            out[offset+i]={center+right*q.x+up*q.y,front};
        }
        auto shade=[&](const Posture& pose,const Placement& root,const Skeleton& skeleton) {
            Shadows shadows(view,pose);
            // No floor under a leap, and none at the bar.
            const float ground=shot.empty || s.perched?0:shot.shade*(1-ease(std::abs(root.origin.y)/60));
            float roll=pose.bodyRoll,coil=pose.coil;
            for(int i=0;i<5;i++) {
                Vec anchor=i==4?Vec{pose.balance,0,pose.lean}:LegIK(pose,i).sole;
                if(roll || coil>0) {
                    anchor=i==4?Vec{-28*roll-28*coil,0,-6*coil}:skeleton.joint[bones::leg(i)+6];
                    if(i<4) shadows.spot[i].opacity=(.34f-.29f*ease(anchor.y/18))*(1-coil);
                    else shadows.spot[i].radius+=6*coil;
                }
                anchor.y=0;
                Vec q=view.project(frame(root.world(anchor)));
                auto& spot=shadows.spot[i];
                spot.x=q.x;spot.y=q.y;spot.radius*=zoom;
                spot.opacity*=ground;
            }
            // Each hooked paw darkens the front of the bar just below it.
            if(s.perched && !shot.empty) for(int i=0;i<2;i++) {
                Vec sole=root.world(LegIK(pose,i).sole);
                float off=ease(std::abs(sole.y-Bench::rim.y)/22)+ease((Bench::rim.z-sole.z)/18);
                Vec q=view.project(frame({sole.x,Bench::rim.y-15,Bench::rim.z}));
                shadows.hook[i]={q.x,q.y,23*zoom,.42f*std::max(0.f,1-off)};
            }
            return shadows;
        };
        auto shadows=shade(s.pose,s.root,rig);
        if(pair && second) {
            dress(s.guest.cat,s.guest.pose,s.guest.root,s.clock,*second,rig,secondLoose,s.give);
            put(*second,s.guest.root);
            *secondShadows=shade(s.guest.pose,s.guest.root,rig);
        }
        return shadows;
    }
};
} // namespace paw::npr
