cbuffer Camera : register(b0) { float cosine, sine, tilt, lift; float blink; };
struct Fragment {
    float4 screen:SV_POSITION;
    float3 rest:TEXCOORD0;
    float3 normal:TEXCOORD1;
    float2 uv:TEXCOORD2;
    nointerpolation uint region:TEXCOORD3;
    float height:TEXCOORD4;
    float eyelid:TEXCOORD5;
};
float3 rotateView(float3 p) {
    float z=p.z*cosine-p.x*sine;
    return float3(p.x*cosine+p.z*sine,p.y*tilt-z*lift,p.y*lift+z*tilt);
}
Fragment vsMain(float3 rest:POSITION0,float3 p:POSITION1,float3 n:NORMAL,float3 paint:TEXCOORD) {
    Fragment f;
    float3 q=rotateView(p-float3(0,150,0));
    f.screen=float4(q.x/200,q.y/170,.5-q.z/512,1);
    f.normal=rotateView(n);
    f.rest=rest;
    f.height=p.y;
    f.eyelid=blink;
    f.uv=paint.xy;
    f.region=(uint)paint.z;
    return f;
}
float4 psMain(Fragment f):SV_TARGET {
    return float4(saturate(coat(f.rest,normalize(f.normal),f.uv.x,f.uv.y,(int)f.region,f.height,f.eyelid)),1);
}
