#pragma once
#include "model.hpp"
#include "../autonomy.hpp"
#include <algorithm>
#include <iterator>

namespace paw::npr {
using float3=Vec;
#include "fur.hlsl"
static_assert(sizeof(Fur)==7*16);
enum Pattern { Solid, Tabby, Patched, Rosettes, Points };

// Applied while deforming the shared mesh. Joints, contacts and paint
// coordinates never change, so every cat keeps the calibrated gait.
struct Physique {
    float cheek=0;  // wider lower face
    float ear=0;    // taller or shorter pinna
    float trunk=0;  // rib and hip width
    float ruff=0;   // chest fur
    float tail=0;   // tail fur
};
// What the cat does on the spot before it gets up to answer a call.
struct Greeting {
    Behavior leaf=Behavior::None;
    float seconds=0;
    bool raisePaw=false;
};
enum class CatCall { None, Arrive, Answer };
struct Breed {
    const wchar_t* name;
    const wchar_t* pet; // default name
    Fur fur;
    Physique shape;
    Autonomy::Personality nature;
    Behavior habit;     // chosen more often while unattended
    Greeting greeting;
    float pace;         // travel time relative to the tuxedo
    float linger;       // extra seconds at the rim after petting
    bool snatch;        // whips the paw back after touching a finger
    float voice;        // base pitch in Hz
};
namespace coats {
inline constexpr Vec milk{1,.926f,.824f},charcoal{.241f,.198f,.195f};
struct Eyes {Vec light,dark;};
inline constexpr Eyes amber{{1,.752f,.355f},{.773f,.448f,.167f}},
    lime{{.86f,.93f,.42f},{.52f,.66f,.20f}}, ice{{.60f,.85f,1},{.24f,.52f,.86f}},
    gold{{1,.83f,.36f},{.86f,.56f,.14f}}, sapphire{{.38f,.62f,.98f},{.13f,.29f,.70f}},
    olive{{.79f,.83f,.45f},{.47f,.54f,.21f}}, mint{{.74f,.95f,.70f},{.40f,.70f,.42f}},
    emerald{{.45f,.93f,.62f},{.10f,.58f,.36f}}, copper{{1,.66f,.27f},{.80f,.36f,.09f}};
constexpr Fur make(Vec base,Pattern pattern,Vec mark,float strength,Vec patch,
                   float face,float chest,float sock,float tip,Eyes left,Eyes right,float nose=0) {
    return {base,float(pattern),mark,strength,patch,face,left.light,chest,left.dark,sock,
            right.light,tip,right.dark,nose};
}
inline constexpr float none=-60;
}
// No green eye survives a green screen: OBS removes every colour closer to
// the key than a neutral grey. Warm greens turn gold and cool ones ice blue,
// so the whole iris keeps one clean colour.
inline Fur forGreenScreen(Fur fur) {
    auto swap=[](Vec& light,Vec& dark) {
        if(light.y<=std::max(light.x,light.z)) return;
        auto eyes=light.x-light.z>.15f?coats::gold:coats::ice;
        light=eyes.light;dark=eyes.dark;
    };
    swap(fur.leftLight,fur.leftDark);
    swap(fur.rightLight,fur.rightDark);
    return fur;
}
// Order matches the saved cat numbers. Append, never reorder.
inline constexpr Breed breeds[]={
    {L"奶牛猫",L"凑凑",coats::make(coats::charcoal,Solid,{},0,{},1,1,24,.8f,coats::amber,coats::amber),
     {},{},Behavior::Tilt,{},1,0,false,560},
    {L"黑猫",L"黑猫",coats::make({.205f,.180f,.200f},Solid,{},0,{},0,0,coats::none,2,coats::lime,coats::lime,1),
     {-.02f,.05f,-.04f,0,0},{.9f,.8f,.9f,.85f,1.3f},Behavior::Look,{Behavior::Look,1.9f},1.2f,0,false,500},
    {L"暹罗猫",L"暹罗猫",coats::make({.965f,.880f,.765f},Points,{.330f,.232f,.200f},.95f,{},0,0,coats::none,2,coats::ice,coats::ice,1),
     {-.07f,.14f,-.07f,0,-.12f},{1.3f,1.2f,1.4f,1.25f,.7f},Behavior::Approach,{},.72f,0,false,700},
    {L"橘白猫",L"橘白猫",coats::make({.955f,.640f,.330f},Tabby,{.800f,.425f,.165f},.9f,{},2,2,34,2,coats::gold,coats::gold),
     {.04f,-.03f,.05f,0,.05f},{.8f,.9f,1.1f,.85f,1.2f},Behavior::Stretch,{Behavior::Stretch,3.0f},1.08f,0,false,520},
    {L"白猫",L"白猫",coats::make({.985f,.945f,.890f},Solid,{},0,{},0,0,coats::none,2,coats::ice,coats::gold),
     {},{.9f,.8f,1.5f,.9f,1.1f},Behavior::SlowBlink,{Behavior::SlowBlink,1.7f},1.08f,1,false,600},
    {L"布偶猫",L"布偶猫",coats::make({.955f,.895f,.815f},Points,{.400f,.300f,.270f},1,{},2,2,30,2,coats::sapphire,coats::sapphire),
     {.05f,-.02f,.05f,1.5f,.48f},{.8f,.7f,1.7f,.85f,1.3f},Behavior::Knead,{},1.12f,6,false,480},
    {L"狸花猫",L"狸花猫",coats::make({.655f,.530f,.395f},Tabby,{.255f,.195f,.160f},.95f,{},.62f,.35f,coats::none,2,coats::olive,coats::olive),
     {},{1.4f,1.1f,.8f,1,1},Behavior::EarFlick,{Behavior::EarFlick,.7f},.95f,0,false,530},
    {L"三花猫",L"三花猫",coats::make({.990f,.940f,.865f},Patched,{.225f,.185f,.185f},1,{.930f,.560f,.245f},0,0,coats::none,2,coats::mint,coats::mint),
     {},{1.2f,1.4f,.9f,1.1f,.8f},Behavior::TailPlay,{},1,0,true,620},
    {L"豹猫",L"豹猫",coats::make({.900f,.660f,.375f},Rosettes,{.270f,.165f,.110f},.95f,{.720f,.440f,.205f},.70f,.45f,coats::none,2,coats::emerald,coats::emerald),
     {-.04f,-.06f,-.03f,0,0},{1.4f,1.7f,.8f,1.2f,.7f},Behavior::Pounce,{Behavior::Pounce,1.7f},.8f,0,false,450},
    {L"蓝猫",L"蓝猫",coats::make({.485f,.515f,.570f},Solid,{},0,{},0,0,coats::none,2,coats::copper,coats::copper,.8f),
     {.07f,-.16f,.07f,0,.10f},{.9f,.6f,.9f,.8f,1.4f},Behavior::TailFlick,{Behavior::Observe,1.9f},1.15f,0,false,420},
    {L"蓝白猫",L"蓝白猫",coats::make({.500f,.530f,.585f},Solid,{},0,{},2,2,32,2,coats::gold,coats::gold),
     {.05f,-.13f,.05f,0,.08f},{1,.9f,1.1f,.95f,1.1f},Behavior::Observe,{Behavior::None,1.25f,true},1.05f,0,false,440}
};
inline constexpr int breedCount=int(std::size(breeds));
static_assert(breedCount==11);
} // namespace paw::npr
