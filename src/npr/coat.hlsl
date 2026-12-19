// Shared by the D3D11 pass and the offline C++ reference rasterizer.
// Colours are authored in display space for the UNORM composition surface.
float sq(float a) { return a*a; }
float spotAlpha(float dx,float dy,float radius,float opacity) {
    float falloff=max(0.f,1.f-sq(dx/radius)-sq(dy/(3.f+.12f*radius)));
    return opacity*sq(falloff);
}
// Leave a transparent margin even at 40% scale as props enter the frame.
float edgeCoverage(float x,float y) {
    return smoothstep(3.f,12.f,min(200.f-abs(x-200.f),170.f-abs(y-170.f)));
}
float floorFade(float y) {
    return 1.f-smoothstep(333.f,337.f,y);
}
float3 coat(float3 p,float3 n,float u,float v,int region,float floorHeight,float blink,float focus,
            float gazeX,float gazeY) {
    if(region==Prop) {
        float sun=dot(n,float3(-.393f,.703f,.593f));
        return p*(.72f+.27f*smoothstep(-.3f,.65f,sun));
    }
    float3 sable=float3(.241f,.198f,.195f);
    float3 milk=float3(1.f,.926f,.824f);
    float3 ink=float3(.168f,.123f,.121f);
    float3 base=sable;

    bool leg=region==Foreleg || region==Hindleg;
    if(region==Head){
        if(p.z>40.f) {
            // Twin whisker pads, with the white patch trailing down the chin.
            float x=p.x+.065f*(p.y-170.f);
            float left=sq((x+10.f)/16.f)+sq((p.y-156.f)/14.f);
            float right=sq((x-9.f)/16.f)+sq((p.y-154.f)/16.f);
            float pads=min(left,right);
            float chin=sq((x-1.f)/20.f)+sq((p.y-141.f)/19.f);
            float blaze=abs(x)*.94f+abs(p.y-161.f)-15.f;
            float white=max(1.f-smoothstep(.92f,1.08f,min(pads,chin)),
                            1.f-smoothstep(-1.f,1.f,blaze));
            base=lerp(sable,milk,white*smoothstep(40.f,65.f,p.z));
            float d=abs(p.x);
            float smile=abs(p.y-159.f-.06f*sq(d-7.f))+max(0.f,d-12.f);
            float split=d+max(0.f,162.f-p.y)+max(0.f,p.y-171.f);
            base=lerp(base,ink,1.f-smoothstep(.24f,1.24f,min(split,smile)));
        }
    } else if(region==Bib){
        float tuft=sin(p.x*1.6f)+.6f*sin(p.x*2.5f);
        float chest=p.y-111.f-1.75f*abs(p.x+2.f)+tuft;
        float wrap=smoothstep(.65f,.8f,v);
        base=lerp(sable,milk,wrap*smoothstep(-1.f,1.f,chest));
    } else if(region==Ear){
        float height=(p.y-205.f)/97.f;
        float fold=height+.024f*sin(18.f*u)+.055f*u;
        float inner=smoothstep(.56f,.63f,v)*smoothstep(.37f,.41f,fold)
                    *smoothstep(0.f,.06f,.91f-height-.24f*sq(u-.10f));
        float3 pink=lerp(float3(.62f,.29f,.26f),float3(.98f,.62f,.51f),
                         smoothstep(.34f,.94f,height));
        base=lerp(sable,pink,inner);
    } else if(region==Tail){
        float tip=u+.018f*v+.006f*sin(15.f*v);
        base=lerp(sable,milk,smoothstep(.797f,.803f,tip));
    } else if(region==Eye){
        float r=sq(u)+sq(v);
        float3 gold=lerp(float3(1.f,.752f,.355f),float3(.773f,.448f,.167f),
                         smoothstep(-.55f,1.14f,v));
        // Briefly look up at the request. Keep the rim and lids fixed.
        float dx=(p.x<0.f?-1.f:1.f)*.32f*gazeX;
        float dy=-.22f*gazeY;
        float pupil=sq((u+.19f-dx)/(.46f+.055f*focus))+sq((v-.01f-.15f*focus-dy)/.725f);
        float3 iris=lerp(lerp(ink,gold,smoothstep(.92f,1.f,pupil)),ink,
                         smoothstep(.79f,.89f,r+.08f*v));
        float glint=sq(u+.33f-dx)+sq(v-.41f-dy-.08f*focus);
        float fleck=sq(u+.05f-dx)+sq(v+.47f-dy-.08f*focus);
        float3 eye=lerp(iris,float3(1.f,.985f,.873f),1.f-smoothstep(.009f,.018f,glint));
        eye=lerp(eye,float3(1.f,.83f,.54f),.75f*(1.f-smoothstep(.001f,.006f,fleck)));
        float lid=v+.17f-.23f*sq(u);
        float lidLine=1.f-smoothstep(.045f,.12f,abs(lid));
        float cover=smoothstep(1.42f,1.54f,abs(lid)+1.54f*blink);
        return lerp(eye,lerp(sable,ink,lidLine),cover);
    } else if(leg){
        float sock=p.y-24.f-2.8f*v-1.2f*sin(5.f*u+v);
        float crease=min(abs(u),abs(abs(u)-.39f-.001f*sq(p.y-8.f)));
        float seam=(1.f-smoothstep(.004f,.078f,crease))*(1.f-smoothstep(8.f,15.f,p.y));
        float3 toes=lerp(milk,float3(.66f,.47f,.37f),seam*smoothstep(.64f,.85f,v));
        base=lerp(toes,sable,smoothstep(-1.1f,1.1f,sock));
    } else if(region==Nose){
        base=lerp(float3(.71f,.31f,.27f),float3(.994f,.674f,.54f),smoothstep(-.7f,.89f,v));

    } else if(region==Whisker){
        return lerp(milk,float3(.46f,.345f,.289f),smoothstep(.35f,.69f,u));
    }
    // Two soft light bands and a warm reflected edge. Darken under the
    // chin and at the floor without baking the key light into the markings.
    float light=dot(n,float3(-.393f,.703f,.593f));
    float value=.83f+.09f*smoothstep(-.22f,-.04f,light)+.08f*smoothstep(.41f,.64f,light);
    if(region==Bib) value*=1.f-.24f*smoothstep(98.f,136.f,p.y);
    // Carry the under-chin shadow over the shoulder. The haunch
    // meets the brighter rump, outside that shadow.
    if(region==Foreleg) value*=1.f-.24f*smoothstep(54.f,104.f,p.y);
    value*=.77f+.23f*smoothstep(0.f,15.f,floorHeight);
    float rim=1.f-smoothstep(.04f,.36f,n.z);
    float3 bounce=float3(.15f,.114f,.093f)*(.46f+.54f*smoothstep(-.3f,.6f,n.y));
    float3 shade=base*value+bounce*rim;
    if(region==Head || region==Ear) {
        shade=shade+float3(.056f,.041f,.032f)*smoothstep(.56f,1.f,light);
    }
    if(leg || region==Head || region==Bib || region==Tail || region==Ear) {
        // A narrow reflected contour keeps dark fur legible on dark desktops.
        if(base.x<.4f) {
            float edge=1.f-smoothstep(.06f,.18f,n.z);
            if(leg) edge*=1.6f-1.3f*smoothstep(44.f,96.f,p.y);
            return shade+float3(.093f,.072f,.069f)*edge;
        }
    }
    return lerp(shade,ink,.83f*(1.f-smoothstep(.065f,.224f,n.z)));
}
