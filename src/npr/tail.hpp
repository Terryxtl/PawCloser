#pragma once
#include "motion.hpp"
#include "chance.hpp"

namespace paw::npr {
// A damped spring that may ring. Semi-implicit steps, 240 Hz only.
struct Whip {
    float x=0,v=0;
    float follow(float target,float rate,float damping,float dt) {
        v+=dt*(rate*rate*(target-x)-2*damping*rate*v);
        return x+=v*dt;
    }
};
// What the tail does by itself. It is carried in one of four ways for a while:
// loose with the end up, down on the floor, straight up, or wrapped round the
// feet. On top of that it rests, swishes or lifts its tip. Each link follows its
// neighbour, so a move starts at the root and reaches the tip last and largest.
// Twitches belong to the tip alone and skip the chain.
// The seated tail stands on its end beside the cat. Turning it about the
// vertical (sweep) hardly shows from the front, so there it swings in the plane
// of its curl and sweep only adds depth. A walking cat has the two swapped, and
// so has a tail that lies on the floor.
class TailLife {
public:
    enum Carriage { Loose, Down, Up, Wrap };
private:
    static constexpr float dt=1.f/240;
    static constexpr int links=6;
    Chance chance;
    Whip sweep[links],curl[links];
    Spring size,lean,hook;       // swish amplitude, resting direction, raised tip
    float sizeTo=.10f,leanTo=0,hookTo=0;
    float moodWait=2.5f;
    // A burst alternates sides and fades, like a tip that taps the floor.
    float twitchAge=1,twitchLength=.4f,twitchSize=0;
    int burst=0;
    // Cats that settle down to watch or wait put the tail round their feet or on
    // the floor. Up is a greeting, so without anyone to greet it is rare.
    Carriage carriage=Loose;
    Spring laid[links],stood[links],wound[links];
    bool greeting=false;
    void carry(Carriage c) {
        carriage=c;
        switch(c) {
        case Loose:
            leanTo=chance(-.34f,.24f);
            if(chance()<.65f) {sizeTo=chance(.24f,.40f);hookTo=chance(0,.12f);}
            else {sizeTo=chance(.10f,.18f);hookTo=chance(.30f,.55f);}
            moodWait=chance(6.f,11.f);break;
        case Down:
            sizeTo=chance()<.6f?chance(.16f,.30f):chance(.03f,.07f);
            hookTo=chance(0,.45f);leanTo=0;moodWait=chance(7.f,13.f);break;
        case Up: sizeTo=chance(.10f,.16f);hookTo=leanTo=0;moodWait=chance(3.f,5.f);break;
        case Wrap:
            sizeTo=chance(.03f,.08f);hookTo=chance(0,.30f);leanTo=0;
            moodWait=chance(8.f,16.f);break;
        }
    }
    void choose(bool busy) {
        // Never the same twice in a row.
        float weight[]={.32f,.30f,busy?0:.12f,busy?.40f:.22f},sum=0;
        weight[carriage]=0;
        for(float w:weight) sum+=w;
        float pick=chance()*sum;
        int c=0;
        while(c<Wrap && (pick-=weight[c])>=0) ++c;
        carry(Carriage(c));
    }
    void twitch(float start) {
        twitchAge+=dt;
        if(start) {
            burst=1+int(chance(0,2.99f));
            twitchSize=.75f*start;
        } else if(burst && twitchAge>=twitchLength+links*lag) twitchSize*=-.72f;
        else return;
        --burst;
        twitchLength=chance(.34f,.48f);twitchAge=0;
    }
    static constexpr float lag=.028f;
    float snap(int i) const {
        const float u=(twitchAge-lag*i)/twitchLength;
        return twitchSize*ease(u/.32f)*(1-ease((u-.32f)/.68f));
    }
    static constexpr double carryRate=10;
    float loose=1;
    float gait=0;
public:
    struct Input {
        float drive=0;    // sweep asked of the whole tail by a turn or a response
        float stride=0;   // phase of the current step
        float swing=0;    // phase of the swish
        float flick=0;    // size of a twitch, on the tick it starts
        float alert=0;    // something has caught the eye
        float shift=0;    // speed of the weight from haunch to haunch
        bool walking=false,busy=false,asleep=false,acting=false;
        bool homeward=false; // walking back to the desk
    };
    Carriage carried() const {return carriage;}
    // For the review tool. Holds one carriage.
    void hold(Carriage c) {carry(c);moodWait=1e9f;}
    explicit TailLife(uint32_t seed=0x7A11u):chance(seed) {}
    void tick(const Input& in) {
        // Someone calls: the tail goes up, and stays up on the way to them.
        const bool noticed=in.alert>.5f;
        if(noticed && !greeting) carry(Up);
        greeting=noticed;
        if(in.homeward && carriage!=Down) carry(Down);
        if((moodWait-=dt)<=0) choose(in.busy);
        // A gesture that uses the tail starts from the loose one.
        const bool own=!in.acting && !in.asleep && (!in.walking || in.homeward);
        float down=own && carriage==Down,up=own && carriage==Up,wrap=own && carriage==Wrap;
        // Unwind along the floor first. Straight up from the feet the tip would
        // have to pass through the haunch and flips from one side to the other.
        if(!wrap && wound[links-1].x>.05) {down=1;up=0;}
        for(int i=0;i<links;i++) {
            down=float(laid[i].follow(down,carryRate,dt));
            up=float(stood[i].follow(up,carryRate,dt));
            wrap=float(wound[i].follow(wrap,carryRate,dt));
        }
        twitch(in.flick);
        // Leave room for a gesture or a gait that moves the tail itself.
        const float free=in.asleep?.25f:in.acting?.35f:in.walking?.45f:1;
        loose+=(free-loose)*dt*3;
        gait+=(float(in.walking)-gait)*dt*5;
        const float amount=float(size.follow(sizeTo*(in.busy?.6f:1),1.3,dt));
        const float rest=float(lean.follow(leanTo,1.1,dt));
        const float raised=float(hook.follow(std::max(hookTo,.40f*in.alert),3.2,dt));
        const float step=2*pi*in.stride;
        float side=in.drive-.09f*loose*in.shift;
        for(int i=0;i<links;i++) {
            const float t=i/float(links-1);
            const float grow=.25f+1.0f*t,k=loose*amount*grow;
            const float phase=in.swing-.48f*i;
            // The outer links are lighter and looser, so they overshoot.
            const float speed=26-10*t,damping=1-.38f*t;
            side=sweep[i].follow(side,speed,damping,dt);
            // The step swings an unfolded tail and bounces it once per paw.
            swish[i]=main[i].follow(k*std::sin(phase)-.17f*gait*(.6f+.7f*t)*std::sin(step-.40f*i),speed,damping,dt);
            depth[i]=cross[i].follow(k*std::cos(phase)+.12f*gait*t*std::sin(2*step-.5f*i),speed,damping,dt);
            lift[i]=curl[i].follow(loose*(raised*ease((t-.15f)/.6f)+rest*(1-.5f*t))+.5f*in.drive,speed,damping,dt);
        }
    }
    // Unfold runs from the seated tail at 0 to the tail of a walk at 1.
    TailJoint joint(int i,float unfold,float raise) const {
        constexpr float tip[links]={0,0,.10f,.40f,.75f,1};
        const float s=loose*tip[i]*snap(i),swung=swish[i]+s;
        // On its feet, a fully lowered tail would leave the picture in a turn, and
        // the thick ones would drag along the floor.
        const float down=float(laid[i].x)*(1-.35f*unfold),up=float(stood[i].x),wrap=float(wound[i].x);
        const float flat=unfold+(1-unfold)*(down+wrap); // how far it swings by sweep
        TailJoint j{unfold,raise};
        j.down=down;j.up=up;j.wrap=wrap;
        j.sweep=sweep[i].x+swung*flat+.55f*depth[i]*(1-flat);
        j.curl=lift[i]+swung*(1-flat)+(.5f*depth[i]+.45f*std::abs(s))*flat;
        return j;
    }
private:
    Whip main[links],cross[links];
    float swish[links]{},depth[links]{},lift[links]{};
};
} // namespace paw::npr
