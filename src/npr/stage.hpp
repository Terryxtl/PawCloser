#pragma once
#include "workbench.hpp"
#include "mouse.hpp"
#include "contact.hpp"
#include "flesh.hpp"

namespace paw::npr {
// On the desktop a visit takes two layers: the desk stays where it is and the
// cat travels in a picture of its own, with the props and the taskbar cut out
// of it. Benchmarks and offline tools keep to one picture around the cat. All
// offsets are logical pixels.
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
    bool fresh=true; // nothing drawn yet
public:
    Extent follow(const Extent& drawn) {
        Extent next=Extent::whole();
        if(drawn.left<drawn.right) next={std::max(0.f,std::floor((drawn.left-margin)/step)*step),
                                         std::min(Extent::full,std::ceil((drawn.right+margin)/step)*step)};
        if(fresh) {held=next;fresh=false;}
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
// dynamic slot. Only the key caps and mouse move relative to the desk.
class Stage {
    struct Group {size_t first,last; Key key;};
    Surface props;
    size_t rimStart=0,heartStart=0;
    size_t rimIndex=0,heartIndex=0;
    // The far edge of the taskbar hides the cat.
    static constexpr Vec brim{Bench::rim.x,Bench::rim.y,Bench::rim.z-24};
    size_t consoleStart=0,platterStart[2]{},dialStart=0,sliderStart=0;
    size_t arcadeStart=0,shaft[2]{},knob[2]{};
    struct Button {size_t light,top,end;} buttons[PadState::Count]{};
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
    // A quad with a normal of its own at every corner.
    void sheet(std::array<SurfacePoint,4> q,Vec pigment) {
        auto i=uint32_t(batch.vertices.size());
        for(auto& v:q) {
            batch.vertices.push_back({pigment,{},0,0,Prop});
            props.push_back(v);
        }
        batch.indices.insert(batch.indices.end(),{i,i+1,i+2,i,i+2,i+3});
    }
    void arcade() {
        arcadeStart=props.size();
        Vec ink{.13f,.12f,.19f},ivory{1,.86f,.64f};
        Vec colour[]={{1,.17f,.09f},{.06f,.64f,.83f}};
        block({0,10,106},85,30,10,7,2,ink);
        block({0,12,106},83,28,3,6,1,ivory);
        for(int i=0;i<2;i++) {
            auto base=ArcadePose::pivot(i);
            disc(base+Vec{0,2,0},2,{{15,ink},{12,colour[i]},{10,ink}});
        }
        constexpr Vec faceColour[]={{.14f,.82f,.34f},{1,.16f,.13f},{.08f,.50f,1},{1,.75f,.08f}};
        constexpr int letters[][5]={{2,5,7,5,5},{6,5,6,5,6},{5,5,2,5,5},{5,5,2,2,2}};
        for(int k=0;k<PadState::Count;k++) {
            Vec top=ArcadePose::key(k);
            float r=k<4?8:k<8?5.4f:k<10?4.5f:3.1f;
            Vec tint=k<4?faceColour[k]:k<8?colour[k%2]:ink*2;
            Vec base{top.x,13,top.z};
            disc(base,1.2f,{{r+1.6f,ink}});
            auto& button=buttons[k];
            button.light=props.size();
            // A luminous collar rises out of the dark socket as the cap sinks.
            disc(base-Vec{0,1,0},1,{{r+1.5f,{1,.98f,.52f}}});
            button.top=props.size();
            disc(top,top.y-12,{{r,tint}});
            if(k<4) for(int y=0;y<5;y++) for(int x=0;x<3;x++) {
                if(!(letters[k][y] & (4>>x))) continue;
                Vec c=top+Vec{(x-1)*1.65f,.08f,(y-2)*1.8f};
                Vec a{.85f,0,0},b{0,0,.92f};
                face(c-a+b,c+a+b,c+a-b,c-a-b,ink);
            }
            button.end=props.size();
        }
        for(int i=0;i<2;i++) {
            Vec base=ArcadePose::pivot(i);
            shaft[i]=props.size();
            disc(base+Vec{0,18,0},18,{{3.5f,ink}});
            knob[i]=props.size();
            auto point=[&](int u,int v) {
                float a=u*pi/8,b=(v-5)*pi/10;
                Vec n{std::sin(a)*std::cos(b),std::sin(b),std::cos(a)*std::cos(b)};
                return SurfacePoint{ArcadePose{}.ball(i)+n*ArcadePose::radius,n};
            };
            for(int v=0;v<10;v++) for(int u=0;u<16;u++)
                sheet({point(u,v),point(u+1,v),point(u+1,v+1),point(u,v+1)},colour[i]);
        }
    }
    // The mouse: a smooth shell on a dark base, two buttons and a wheel.
    void pointer(Vec cream,Vec orange,Vec mocha) {
        using M=MouseShape;
        constexpr int n=48;
        const Vec foot=Bench::mouseRest-Vec{0,M::crown,0};
        auto shell=[&](float x,float z,float above=0) {return SurfacePoint{foot+M::on(x,z,above),M::normal(x,z)};};
        // Closer rings towards the outline, where the shell turns down.
        constexpr float rings[]={1,.99f,.97f,.94f,.90f,.84f,.74f,.60f,.42f,.22f,0};
        for(size_t k=0;k+1<std::size(rings);k++) for(int i=0;i<n;i++) {
            auto at=[&](int j,float r) {Vec p=M::outline(j*2*pi/n,r);return shell(p.x,p.z);};
            sheet({at(i,rings[k]),at(i+1,rings[k]),at(i+1,rings[k+1]),at(i,rings[k+1])},cream);
        }
        auto wall=[&](float low,float high,float r,Vec pigment) {
            for(int i=0;i<n;i++) {
                auto at=[&](int j,float y) {
                    Vec p=M::outline(j*2*pi/n);
                    return SurfacePoint{foot+Vec{p.x*r,y,p.z*r},M::normal(p.x,p.z)};
                };
                sheet({at(i,low),at(i+1,low),at(i+1,high),at(i,high)},pigment);
            }
        };
        wall(4.4f,M::sill,1,cream*.95f);
        wall(3,4.4f,.985f,orange);
        wall(0,3,.95f,mocha);
        // Seams lie on the shell: one between the buttons, one behind them.
        constexpr float line=.55f,above=.28f;
        constexpr int steps=14;
        for(int i=0;i<steps;i++) {
            float a=22-20.5f*i/steps,b=22-20.5f*(i+1)/steps;
            sheet({shell(-line,a,above),shell(line,a,above),shell(line,b,above),shell(-line,b,above)},mocha);
            auto across=[&](int j,float side) {
                float x=12.8f*(2.f*j/steps-1);
                return shell(x,1.5f-.018f*x*x+side,above);
            };
            sheet({across(i,line),across(i+1,line),across(i+1,-line),across(i,-line)},mocha);
        }
        constexpr float hub=12.5f;
        for(int i=0;i<16;i++) {
            auto rim=[&](int j) {float a=j*pi/8;return shell(3*std::sin(a),hub+5.6f*std::cos(a),above+.1f);};
            sheet({rim(i),rim(i+1),shell(0,hub,above+.1f),shell(0,hub,above+.1f)},mocha);
        }
        // Ribs alternate in tone so that the wheel reads as rubber.
        constexpr int teeth=20;
        constexpr float radius=4.4f,wide=1.8f;
        const Vec axle=foot+Vec{0,M::height(0,hub)+2.6f-radius,hub};
        for(int i=0;i<teeth;i++) {
            auto spoke=[&](int j) {float a=j*2*pi/teeth;return Vec{0,std::cos(a),std::sin(a)};};
            Vec a=spoke(i),b=spoke(i+1),side{wide,0,0};
            Vec pigment=orange*(i%2?.84f:1);
            sheet({SurfacePoint{axle-side+b*radius,b},{axle+side+b*radius,b},{axle+side+a*radius,a},{axle-side+a*radius,a}},pigment);
            for(float s:{-1.f,1.f}) {
                Vec hubcap=axle+side*s,p=hubcap+a*radius,q=hubcap+b*radius;
                if(s<0) std::swap(p,q);
                sheet({SurfacePoint{hubcap,{s,0,0}},{p,{s,0,0}},{q,{s,0,0}},{hubcap,{s,0,0}}},orange*.8f);
            }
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
    // Where the taskbar is. Never painted, it only hides what lies behind it.
    void bar() {
        const float top=Bench::rim.y,low=top-600,back=brim.z,front=Bench::rim.z+2;
        face({-560,top,front},{560,top,front},{560,top,back},{-560,top,back},{});
        face({-560,low,front},{560,low,front},{560,top,front},{-560,top,front},{});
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
        block({Board::centerX,7,106},82,29,7,4,2,{.92f,.74f,.55f});
        block({Board::centerX,8,106},79.5f,27,1.2f,2,.4f,mocha);
        for(int r=0;r<Board::rowCount;r++) for(int c=0;c<int(board.row(r).size());c++) {
            Key key{r,c};
            auto& cap=board.cap(key);
            auto start=props.size();
            Vec tint=cap.scan==0x01?orange:cream;
            block(Bench::key(key,board),cap.w-.48f,cap.d-.48f,6.5f,1.4f,.85f,tint);
            // Two overlapping blocks make the wider upper half of a tall Enter.
            if(cap.step) block({cap.x+.125f*board.pitch,Bench::keyHeight,cap.z+.5f*board.depth},
                               .75f*board.pitch-.48f,.5f*board.depth-.48f,6.5f,1.4f,.85f,tint);
            groups.push_back({start,props.size(),key});
        }
        size_t start=props.size();
        pointer(cream,orange,mocha);
        groups.push_back({start,props.size(),{-1,-1}});
        console();
        arcade();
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
    // The camera is at the taskbar, not at the desk.
    static bool peeks(const Scene& s,const Shot& shot) {
        return s.perched && s.guest.cat<0 && shot.layer!=Shot::Desk;
    }
    static constexpr float deskZoom=.91f,barZoom=1.2f,deskLift=.30f,barLift=.08f;
    static View camera(float angle,const Scene& s,const Shot& shot={}) {
        // The bar faces the viewer whichever way the desk is turned.
        return peeks(s,shot)?View(0,barLift):View(angle,deskLift);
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
        const bool peek=peeks(s,shot);
        Vec subject=pair?Vec{s.pan,0,0}:s.depart>0?Vec{}:s.root.origin;
        if(!pair && s.depart>0 && shot.layer==Shot::Whole) {
            // Look a little below a stretched jump. A view from the side also
            // has to follow the way to the front.
            const float fall=std::min(0.f,s.root.origin.y);
            subject={Visit::view(s.root.origin.x),fall-24*ease(-fall/50),s.root.origin.z*view.sine*view.sine};
        }
        float roll=s.pose.bodyRoll;
        float rest=pair?0:ease(-s.root.origin.z/78)*ease(s.pose.chest)*(1-s.depart);
        // A single picture steps back a little to keep a walking cat inside.
        float room=!pair && shot.layer==Shot::Whole?.05f*s.depart:0;
        float zoom=peek?barZoom:deskZoom-s.margin-room-.05f*rest-.33f*s.wide;
        Vec focus=subject+Vec{0,144-14*s.wide,25};
        // A lying cat is longer than it is tall. Centre the whole flank.
        float coil=s.pose.coil;
        focus=focus-Vec{0,20*rest,0}+turn({-24*roll-26*coil,0,-15*std::abs(roll)-26*coil},pair?0:s.root.heading);
        const Vec right{view.cosine,0,view.sine},front{-view.sine*view.tilt,view.lift,view.cosine*view.tilt};
        const Vec up=cross(front,right);
        // Zoom about the bar so that it never leaves its line.
        Vec anchor=Vec{0,150,0}+right*shot.x-up*shot.y;
        if(peek) {focus=brim;anchor=anchor+up*(170-edge);}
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
        size_t offset=out.size();
        out.insert(out.end(),props.begin(),props.end());
        for(auto group:groups) {
            if(group.key.row<0) {
                for(size_t i=group.first;i<group.last;i++) {
                    auto& v=out[offset+i];
                    v.p=s.bench.mouse+turn(props[i].p-Bench::mouseRest,s.bench.mouseYaw);
                    v.n=turn(props[i].n,s.bench.mouseYaw);
                }
                continue;
            }
            Vec delta{0,-s.bench.drop(group.key),0};
            for(size_t i=group.first;i<group.last;i++) out[offset+i].p=props[i].p+delta;
        }
        // The keyboard and the console trade places. A hidden prop shrinks to
        // a point, so the immutable index buffer still draws nothing for it.
        float swap=std::max(s.deck.swap,s.arcade.swap),away=1-ease(swap/.55f),here=ease((s.deck.swap-.45f)/.55f);
        auto shrink=[&](size_t from,size_t to,Vec about,float k) {
            if(k!=1) for(size_t i=from;i<to;i++) out[offset+i].p=about+(out[offset+i].p-about)*k;
        };
        auto mouse=groups.back();
        shrink(0,mouse.first,{Board::centerX,0,106},away);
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
            for(size_t i=sliderStart;i<arcadeStart;i++) out[offset+i].p.x+=slide;
        }
        shrink(consoleStart,arcadeStart,{0,0,105},here);
        float show=ease((s.arcade.swap-.45f)/.55f);
        if(show>0) for(int k=0;k<PadState::Count;k++) {
            auto button=buttons[k];
            float amount=s.arcade.press[k];
            if(amount<=0) continue;
            for(size_t i=button.light;i<button.top;i++) out[offset+i].p.y+=1.8f*ease(amount*6);
            for(size_t i=button.top;i<button.end;i++) out[offset+i].p.y-=3*amount;
        }
        if(show>0) for(int j=0;j<2;j++) {
            auto delta=s.arcade.offset[j];
            for(size_t i=shaft[j];i<(j?rimStart:shaft[1]);i++) {
                auto& v=out[offset+i];
                // The bottom stays in the socket while the knob moves as one piece.
                v.p=v.p+delta*(i<knob[j]?(v.p.y-ArcadePose::pivot(j).y)/18:1.f);
            }
        }
        shrink(arcadeStart,rimStart,{0,0,102},show);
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
