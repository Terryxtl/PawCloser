cbuffer Camera : register(b0) { float cosine, sine, tilt, lift; float blink,attention,gazeX,gazeY; float4 spots[10]; float4 litPads; float4 mouth; /* jaw, green screen, pupil, spark */ float4 lids; /* wide, smile, wink, cross */ Fur fur; float4 hooks[2]; };

// A single triangle covers the ground strip. Its depth stays behind
// every solid surface. Black with fractional alpha is premultiplied.
struct Ground {
    float4 screen:SV_POSITION;
    float2 xy:TEXCOORD0;
};
Ground vsGround(uint id:SV_VertexID) {
    Ground g;
    g.xy=float2(id==1?800:0,id==2?100:340);
    g.screen=float4(g.xy.x/200-1,1-g.xy.y/170,.999,1);
    return g;
}
float4 psGround(Ground g):SV_TARGET {
    float transmission=1;
    [unroll] for(int i=0;i<10;i++) {
        float4 s=spots[i];
        transmission*=1-spotAlpha(g.xy.x-s.x,g.xy.y-s.y,s.z,s.w);
    }
    float shade=(1-transmission)*floorFade(g.xy.y)*edgeCoverage(g.xy.x,g.xy.y);
    return mouth.y>0?float4(0,1-shade,0,1):float4(0,0,0,shade);
}
struct Fragment {
    float4 screen:SV_POSITION;
    float3 rest:TEXCOORD0;
    float3 normal:TEXCOORD1;
    float3 uv:TEXCOORD2;
    nointerpolation uint region:TEXCOORD3;
    float height:TEXCOORD4;
    float2 xy:TEXCOORD5;
};
float3 rotateView(float3 p) {
    float z=p.z*cosine-p.x*sine;
    return float3(p.x*cosine+p.z*sine,p.y*tilt-z*lift,p.y*lift+z*tilt);
}
Fragment vsMain(float3 rest:POSITION0,float3 p:POSITION1,float3 n:NORMAL,float3 paint:TEXCOORD,float seam:BLENDWEIGHT) {
    Fragment f;
    float3 q=rotateView(p-float3(0,150,0));
    f.screen=float4(q.x/200,q.y/170,.5-q.z/viewDepth,1);
    f.normal=rotateView(n);
    f.rest=rest;
    if(paint.z==Prop && paint.x>0 && any(paint.x==litPads))
        f.rest=paint.y>0?rest*1.35+.12:rest*float3(1,.48,.18);
    f.height=p.y;
    f.xy=float2(200+q.x,170-q.y);
    f.uv=float3(paint.xy,seam);
    f.region=(uint)paint.z;
    return f;
}
// Shadow of the paws that hold the taskbar.
float hooked(float2 xy) {
    float transmission=1;
    [unroll] for(int i=0;i<2;i++)
        transmission*=1-spotAlpha(xy.x-hooks[i].x,xy.y-hooks[i].y,hooks[i].z,hooks[i].w);
    return 1-transmission;
}
// Cuts the desk and the taskbar out of a picture that lies over the real ones.
float4 psHold(Fragment f):SV_TARGET {
    return float4(0,0,0,hooked(f.xy)*edgeCoverage(f.xy.x,f.xy.y));
}
float4 psMain(Fragment f):SV_TARGET {
    float3 rgb=coat(f.rest,normalize(f.normal),f.uv.x,f.uv.y,(int)f.region,f.height,blink,attention,mouth.z,gazeX,gazeY,lids,mouth.w,mouth.x,f.uv.z,fur);
    float cover=edgeCoverage(f.xy.x,f.xy.y);
    if(mouth.y>0) return float4(lerp(float3(0,1,0),awayFromGreen(saturate(rgb)),cover),1);
    return float4(saturate(rgb),1)*cover;
}
