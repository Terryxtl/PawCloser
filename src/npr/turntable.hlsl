cbuffer Camera : register(b0) { float cosine, sine, tilt, lift; float blink,attention,gazeX,gazeY; float4 spots[5]; };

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
    [unroll] for(int i=0;i<5;i++) {
        float4 s=spots[i];
        transmission*=1-spotAlpha(g.xy.x-s.x,g.xy.y-s.y,s.z,s.w);
    }
    return float4(0,0,0,(1-transmission)*floorFade(g.xy.y)*edgeCoverage(g.xy.x,g.xy.y));
}
struct Fragment {
    float4 screen:SV_POSITION;
    float3 rest:TEXCOORD0;
    float3 normal:TEXCOORD1;
    float2 uv:TEXCOORD2;
    nointerpolation uint region:TEXCOORD3;
    float height:TEXCOORD4;
    float2 xy:TEXCOORD5;
};
float3 rotateView(float3 p) {
    float z=p.z*cosine-p.x*sine;
    return float3(p.x*cosine+p.z*sine,p.y*tilt-z*lift,p.y*lift+z*tilt);
}
Fragment vsMain(float3 rest:POSITION0,float3 p:POSITION1,float3 n:NORMAL,float3 paint:TEXCOORD) {
    Fragment f;
    float3 q=rotateView(p-float3(0,150,0));
    f.screen=float4(q.x/200,q.y/170,.5-q.z/viewDepth,1);
    f.normal=rotateView(n);
    f.rest=rest;
    f.height=p.y;
    f.xy=float2(200+q.x,170-q.y);
    f.uv=paint.xy;
    f.region=(uint)paint.z;
    return f;
}
float4 psMain(Fragment f):SV_TARGET {
    float3 rgb=coat(f.rest,normalize(f.normal),f.uv.x,f.uv.y,(int)f.region,f.height,blink,attention,gazeX,gazeY);
    return float4(saturate(rgb),1)*edgeCoverage(f.xy.x,f.xy.y);
}
