// Shared by the D3D11 pass and the offline C++ reference rasterizer.
// Colours are authored in display space for the UNORM composition surface.
float sq(float a) { return a*a; }
float3 coat(float3 p,float3 n,float u,float v,int region,float floorHeight,float blink) {
    float3 sable=float3(.241f,.198f,.195f);
    float3 milk=float3(1.f,.926f,.824f);
    float3 ink=float3(.168f,.123f,.121f);
    float3 base=sable;

    if(region==Head){
        // Small offset blaze, broad on one cheek and tapering up to the nose.
        float x=p.x+.17f*(p.y-154.f);
        float y=p.y-145.f;
        float cheek=sq((x+10.f)/18.f)+sq(y/13.f);
        float chin=sq((x-7.f)/17.f)+sq((y+11.f)/23.f);
        float blaze=abs(x)*1.12f+y;
        float mask=max(1.f-min(cheek,chin),(1.f-smoothstep(20.f,22.f,blaze))*.6f);
        if(p.z>44.f) {
            base=lerp(sable,milk,smoothstep(.005f,.14f,mask));
            float mouth=abs(p.x)-.13f*sq(max(0.f,155.f-p.y));
            float lineWidth=1.f-smoothstep(0.f,1.5f,abs(mouth));
            if(p.y>147.f && p.y<160.f) base=lerp(base,ink,lineWidth);
        }
    } else if(region==Bib){
        float tuft=sin(p.x*1.6f)+.6f*sin(p.x*2.5f);
        float chest=p.y-111.f-1.36f*abs(p.x+2.f)+tuft;
        float wrap=smoothstep(.35f,.42f,v);
        base=lerp(sable,milk,wrap*smoothstep(-1.f,1.f,chest));
    } else if(region==Ear){
        float height=(p.y-207.f)/95.f;
        float inner=smoothstep(.665f,.725f,v)*smoothstep(.265f,.3f,height)
                    *smoothstep(0.f,.06f,.91f-height-.5f*sq(u-.16f));
        base=lerp(sable,float3(.81f,.472f,.399f),inner);
    } else if(region==Tail){
        float tip=u+.018f*v+.006f*sin(15.f*v);
        base=lerp(sable,milk,smoothstep(.797f,.803f,tip));
    } else if(region==Eye){
        float r=sq(u)+sq(v);
        float3 gold=lerp(float3(1.f,.752f,.355f),float3(.773f,.448f,.167f),
                         smoothstep(-.55f,1.14f,v));
        float pupil=sq((u+.19f)/.46f)+sq((v-.01f)/.725f);
        float3 iris=lerp(lerp(ink,gold,smoothstep(.92f,1.f,pupil)),ink,
                         smoothstep(.79f,.89f,r+.08f*v));
        float glint=sq(u+.33f)+sq(v-.41f);
        float3 eye=lerp(iris,float3(1.f,.985f,.873f),1.f-smoothstep(.009f,.018f,glint));
        float lid=v+.17f-.23f*sq(u);
        float lidLine=1.f-smoothstep(.045f,.12f,abs(lid));
        float cover=smoothstep(1.42f,1.54f,abs(lid)+1.54f*blink);
        return lerp(eye,lerp(sable,ink,lidLine),cover);
    } else if(region==Cream){
        base=milk;
        if(p.z>78.f) {
            float crease=abs(abs(abs(p.x)-21.f)-3.5f-.012f*sq(p.y-9.f));
            float seam=(1.f-smoothstep(.1f,.91f,crease))*(1.f-smoothstep(10.f,15.f,p.y));
            base=lerp(milk,float3(.63f,.44f,.33f),seam);
        }
    } else if(region==Nose){
        base=lerp(float3(.71f,.31f,.27f),float3(.994f,.674f,.54f),smoothstep(-.7f,.89f,v));

    } else if(region==Whisker){
        return lerp(milk,float3(.46f,.345f,.289f),smoothstep(.35f,.69f,u));
    }
    // Two soft light bands and a warm reflected edge. Darken under the
    // chin and at the floor without baking the key light into the markings.
    float light=dot(n,float3(-.393f,.703f,.593f));
    float value=.83f+.09f*smoothstep(-.22f,-.04f,light)+.08f*smoothstep(.41f,.64f,light);
    if(region==Bib||region==Fur)
        value*=1.f-.24f*smoothstep(98.f,136.f,p.y);
    value*=.77f+.23f*smoothstep(0.f,15.f,floorHeight);
    float rim=1.f-smoothstep(.04f,.36f,n.z);
    float3 bounce=float3(.15f,.114f,.093f)*(.46f+.54f*smoothstep(-.3f,.6f,n.y));
    float3 shade=base*value+bounce*rim;
    if(region==Fur || region==Head || region==Bib || region==Tail || region==Ear) {
        // A narrow reflected contour keeps dark fur legible on dark desktops.
        if(base.x<.4f) {
            float edge=1.f-smoothstep(.06f,.18f,n.z);
            if(region==Fur) edge*=1.f+.9f*(1.f-smoothstep(60.f,120.f,p.y));
            return shade+float3(.093f,.072f,.069f)*edge;
        }
    }
    return lerp(shade,ink,.83f*(1.f-smoothstep(.065f,.224f,n.z)));
}
