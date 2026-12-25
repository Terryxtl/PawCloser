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
// OBS keys on the distance to pure green in the Cb Cr plane and makes
// anything within .48 see-through at its default settings, .50 with spill
// removal. Push nearer colours straight out to .512 at the same luma, for
// blends the eye palettes do not cover. Neutral grey is already at .523.
float3 awayFromGreen(float3 c) {
    for(int i=0;i<3;i++) {
        float cb=-.100644f*c.x-.338572f*c.y+.439216f*c.z;
        float cr=.439216f*c.x-.398942f*c.y-.040274f*c.z;
        float dx=cb+.338572f,dy=cr+.398942f;
        float d=sqrt(dx*dx+dy*dy);
        float luma=.2126f*c.x+.7152f*c.y+.0722f*c.z;
        float push=max(1.f,.512f/max(d,.001f));
        // Whatever the gamut clips off is made up by the next round, and the
        // last one also gives up some colour.
        float keep=i<2?1.f:1.f-smoothstep(1.001f,1.02f,push);
        cb=(dx*push-.338572f)*keep;cr=(dy*push-.398942f)*keep;
        if(push>1.f) {
            float r=luma+1.792770f*cr,b=luma+2.112450f*cb;
            c=float3(r,(luma-.2126f*r-.0722f*b)/.7152f,b);
        }
        c=float3(min(1.f,max(0.f,c.x)),min(1.f,max(0.f,c.y)),min(1.f,max(0.f,c.z)));
    }
    return c;
}
float floorFade(float y) {
    return 1.f-smoothstep(333.f,337.f,y);
}
float band(float d,float width) {
    return 1.f-smoothstep(width-1.1f,width+1.1f,abs(d));
}
float blob(float3 p,float3 c,float3 r,float edge) {
    float d=sq((p.x-c.x)/r.x)+sq((p.y-c.y)/r.y)+sq((p.z-c.z)/r.z);
    return 1.f-smoothstep(.92f,1.08f,d+edge);
}
// Brow lines rising over the crown, and two whisker lines behind each eye.
float browMarks(float3 p) {
    float d=abs(p.x),h=p.y-224.f;
    float crown=max(band(d-9.f-.10f*h,2.6f),band(d-23.f-.30f*h,3.f))*smoothstep(0.f,7.f,h);
    crown=max(crown,band(d,2.2f)*smoothstep(12.f,20.f,h));
    float side=max(band(p.y-194.f+.20f*(d-70.f),2.4f),band(p.y-174.f+.42f*(d-66.f),2.4f));
    return max(crown,side*smoothstep(71.f,76.f,d));
}
// Broken rings on a staggered grid, or the warm centre inside each ring.
float rosette(float a,float b,float cell,float centre) {
    float row=floor(b/cell);
    float shifted=a/cell+.5f*(row-2.f*floor(row*.5f));
    float column=floor(shifted);
    float dx=shifted-column-.5f+.10f*sin(column*2.7f+row*5.1f);
    float dy=b/cell-row-.5f+.10f*sin(column*4.3f-row*1.9f);
    float r=sqrt(sq(dx)+1.35f*sq(dy))+.035f*sin(3.f*(dx-dy)/(.08f+abs(dx)+abs(dy))+column);
    if(centre>.5f) return 1.f-smoothstep(.17f,.23f,r);
    float gap=smoothstep(.10f,.20f,dx*sin(row*3.1f+column)+dy*sin(column*2.3f));
    return smoothstep(.17f,.22f,r)*(1.f-smoothstep(.33f,.39f,r))*(1.f-.85f*gap);
}
// The coat before any white is laid over it. All markings are evaluated in
// rest space, so bending a limb or turning the head never slides them. Stripes
// thin out where a limb joins the trunk, as the two sets of lines do not meet.
float3 pelt(float3 p,float u,float v,int region,float seam,Fur fur) {
    int pattern=(int)fur.pattern;
    if(pattern==Solid) return fur.base;
    bool leg=region==Foreleg || region==Hindleg;
    float wobble=.16f*sin(.21f*p.x+.13f*p.y)+.13f*sin(.31f*p.y-.17f*p.z);
    if(pattern==Points) {
        float amount=0.f;
        if(region==Head) {
            float d=sq(p.x/60.f)+sq((p.y-174.f)/50.f);
            amount=(1.f-smoothstep(.35f,1.45f,d))*smoothstep(10.f,60.f,p.z);
        } else if(region==Ear) amount=1.f;
        else if(leg) amount=1.f-smoothstep(28.f,100.f,p.y);
        else if(region==Tail) amount=smoothstep(.02f,.30f,u);
        else if(region==Bib) amount=.16f*(1.f-smoothstep(-.6f,.5f,v));
        return lerp(fur.base,fur.mark,amount*fur.strength);
    }
    if(pattern==Patched) {
        // Authored patches. A calico must not look like a mirrored mask.
        float black=max(blob(p,float3(58.f,262.f,0.f),float3(46.f,56.f,74.f),wobble),
                        blob(p,float3(66.f,70.f,-24.f),float3(58.f,50.f,62.f),wobble));
        float ginger=max(blob(p,float3(-56.f,250.f,8.f),float3(50.f,58.f,82.f),wobble),
                         max(blob(p,float3(-66.f,118.f,-22.f),float3(56.f,46.f,58.f),wobble),
                             blob(p,float3(34.f,158.f,-46.f),float3(48.f,34.f,44.f),wobble)));
        if(region==Tail) {
            black=smoothstep(.06f,.09f,u)*(1.f-smoothstep(.36f,.39f,u+.02f*v));
            ginger=smoothstep(.36f,.39f,u+.02f*v)*(1.f-smoothstep(.70f,.73f,u-.02f*v));
        }
        return lerp(lerp(fur.base,fur.patches,ginger),fur.mark,black);
    }
    float mark=0.f,centre=0.f;
    if(region==Head) mark=browMarks(p);
    else if(region==Ear) mark=.55f*smoothstep(262.f,285.f,p.y);
    else if(region==Tail) mark=max(smoothstep(-.10f,.28f,sin(46.f*u+.5f*v)-.35f),smoothstep(.86f,.90f,u));
    else if(leg) {
        float rings=sin(.235f*p.y+.7f*u+1.1f);
        mark=smoothstep(.30f,.62f,rings)*smoothstep(26.f,40.f,p.y)*(1.f-.55f*smoothstep(.55f,.9f,v));
        if(pattern==Rosettes && p.y>58.f) {
            mark=rosette(26.f*atan2(u,v),p.y,15.f,0.f);
            centre=rosette(26.f*atan2(u,v),p.y,15.f,1.f);
        }
    } else if(region==Bib) {
        float back=1.f-smoothstep(.30f,.74f,v);
        if(pattern==Rosettes) {
            float around=62.f*atan2(u,v);
            mark=back*rosette(around,p.y,19.f,0.f);
            centre=back*rosette(around,p.y,19.f,1.f);
        } else {
            // Mackerel lines leave a dark spine and thin out towards the belly.
            float lines=sin(.29f*p.y+1.7f*sin(2.2f*abs(u))+.8f*sin(5.f*u));
            mark=back*smoothstep(.12f+.3f*v,.50f+.3f*v,lines);
            mark=max(mark,1.f-smoothstep(.10f,.20f,abs(u)+max(0.f,v+.4f)*4.f));
        }
    }
    float fade=1.f-smoothstep(.30f,.85f,seam);
    return lerp(lerp(fur.base,fur.patches,centre*fade),fur.mark,mark*fur.strength*fade);
}
float3 coat(float3 p,float3 n,float u,float v,int region,float floorHeight,float blink,float focus,
            float pupilSize,float gazeX,float gazeY,float4 lids,float spark,float jaw,float seam,Fur fur) {
    if(region==Prop) {
        float sun=dot(n,float3(-.393f,.703f,.593f));
        return p*(.72f+.27f*smoothstep(-.3f,.65f,sun));
    }
    bool furry=region==Head || region==Ear || region==Bib || region==Tail || region==Foreleg || region==Hindleg;
    float lock=0.f;
    if(furry) lock=hair(p,u,v,region);
    // Markings end in locks of hair instead of a drawn line.
    float3 grown=p+float3(0.f,2.2f*lock,0.f);
    float3 sable=pelt(grown,u+(region==Tail?.012f*lock:0.f),v,region,seam,fur);
    float3 milk=float3(1.f,.926f,.824f);
    float3 ink=float3(.168f,.123f,.121f);
    float3 base=sable;

    bool leg=region==Foreleg || region==Hindleg;
    if(region==Head){
        if(p.z>40.f) {
            // Twin whisker pads, with the white patch trailing down the chin.
            float x=p.x+.065f*(p.y-170.f);
            float left=sq((x+13.f)/21.f)+sq((p.y-157.f)/17.f);
            float right=sq((x-10.f)/18.f)+sq((p.y-154.f)/18.f);
            float pads=min(left,right);
            float chin=sq((x-1.f)/24.f)+sq((p.y-141.f)/21.f);
            float blaze=abs(x)*.94f+abs(p.y-161.f)-22.f;
            float white=max(1.f-smoothstep(.92f,1.08f,min(pads,chin)),
                            1.f-smoothstep(-1.f,1.f,blaze));
            if(fur.face>1.5f) {
                // Bicolour cats carry the white over the cheeks and up the brow.
                float mask=sq(p.x/50.f)+sq((p.y-147.f)/33.f);
                float brow=abs(p.x+1.5f)-max(0.f,13.f-.17f*(p.y-172.f));
                white=max(white,max(1.f-smoothstep(.92f,1.08f,mask),
                                    (1.f-smoothstep(-1.f,1.f,brow))*(1.f-smoothstep(238.f,248.f,p.y))));
            }
            base=lerp(sable,milk,white*min(1.f,fur.face)*smoothstep(40.f,65.f,p.z));
            float d=abs(p.x);
            float smile=abs(p.y-159.f-.06f*sq(d-7.f))+max(0.f,d-12.f);
            float split=d+max(0.f,162.f-p.y)+max(0.f,p.y-169.f);
            base=lerp(base,ink,1.f-smoothstep(.24f,1.24f,min(split,smile)));
            // A dropped jaw opens the mouth below the lip line, with the
            // tongue resting on its floor.
            float gape=min(1.f,max(0.f,jaw));
            float mouth=sq(d/(3.f+8.5f*gape))+sq((p.y-159.f+7.f*gape)/(.6f+7.6f*gape));
            float tongue=sq(d/(2.f+6.f*gape))+sq((p.y-146.f)/(1.f+6.5f*gape));
            float3 inside=lerp(float3(.93f,.50f,.47f),float3(.34f,.13f,.14f),smoothstep(.85f,1.1f,tongue));
            base=lerp(base,inside,smoothstep(.05f,.25f,gape)*(1.f-smoothstep(.86f,1.08f,mouth)));
        }
    } else if(region==Bib){
        float tuft=sin(p.x*1.6f)+.6f*sin(p.x*2.5f);
        float belly=max(0.f,fur.chest-1.f);
        float chest=p.y-82.f+70.f*belly-(1.62f-.95f*belly)*abs(p.x+2.f)+tuft+7.f*lock;
        float wrap=smoothstep(.65f-.06f*belly,.8f-.06f*belly,v);
        base=lerp(sable,milk,wrap*smoothstep(-1.f,1.f,chest)*min(1.f,fur.chest));
    } else if(region==Ear){
        float height=(p.y-205.f)/89.f;
        // Fur grows over the root and the rim, so the bare skin has no hard edge.
        float fold=height+.024f*sin(18.f*u)+.055f*u+.07f*lock;
        float inner=smoothstep(.54f,.69f,v+.05f*lock)*smoothstep(.35f,.47f,fold)
                    *smoothstep(0.f,.10f,.91f-height-.24f*sq(u-.10f));
        // Deep in the hollow and thin towards the tip, where light shines through.
        float3 skin=lerp(float3(.76f,.41f,.37f),float3(1.f,.75f,.66f),
                         smoothstep(.36f,.86f,height));
        // Skin follows the coat: dusky under dark fur and with a dark nose,
        // peach under ginger, pale under white.
        float shadow=1.f-smoothstep(.20f,.80f,.30f*sable.x+.59f*sable.y+.11f*sable.z);
        skin=lerp(skin,sable,.26f-.14f*shadow+.24f*fur.nose);
        base=lerp(sable,skin,inner);
    } else if(region==Tail){
        float tip=u+.018f*v+.030f*lock;
        base=lerp(sable,milk,smoothstep(fur.tip-.003f,fur.tip+.003f,tip));
    } else if(region==Eye){
        float r=sq(u)+sq(v);
        float3 gold=lerp(p.x<0.f?fur.leftLight:fur.rightLight,p.x<0.f?fur.leftDark:fur.rightDark,
                         smoothstep(-.55f,1.14f,v));
        // Briefly look up at the request. Keep the rim and lids fixed.
        // A wide pupil has less room to move before it meets the rim.
        float room=1.f-.35f*pupilSize;
        float dx=(p.x<0.f?-1.f:1.f)*.44f*room*gazeX-.23f*lids.w;
        float dy=-.31f*room*gazeY;
        // The slit opens sideways. Its height hardly changes.
        float pupil=sq((u+.09f-dx)/(.13f+.67f*pupilSize))+sq((v-.01f-.10f*focus-dy)/(.74f+.08f*pupilSize));
        float3 iris=lerp(lerp(ink,gold,smoothstep(.92f,1.f,pupil)),ink,
                         smoothstep(.79f,.89f,r+.08f*v));
        float glint=sq(u+.27f-.7f*dx)+sq(v-.38f-.7f*dy-.06f*focus);
        float fleck=sq(u-.22f-.7f*dx)+sq(v+.38f-.7f*dy-.06f*focus);
        float3 eye=lerp(iris,float3(1.f,.985f,.873f),1.f-smoothstep(.034f+.026f*spark,.050f+.030f*spark,glint));
        eye=lerp(eye,float3(1.f,.83f,.54f),.70f*(1.f-smoothstep(.007f+.018f*spark,.014f+.022f*spark,fleck)));
        // Excitement and tears add a third light.
        float tear=sq(u-.30f-.7f*dx)+sq(v-.20f-.7f*dy);
        eye=lerp(eye,float3(1.f,.985f,.873f),.85f*smoothstep(.15f,.6f,spark)*(1.f-smoothstep(.006f,.013f,tear)));
        // The upper lid does most of the travel. It keeps a soft arch until
        // the lashes meet, so a sleepy eye never slants into a frown.
        // A smile pushes the lower lid up, and shut eyes then arch upwards.
        float wide=lids.x,smile=min(1.f,max(0.f,lids.y));
        float shut=min(1.f,max(0.f,blink));
        shut=shut+(1.f-shut)*min(1.f,max(0.f,(p.x<0.f?-1.f:1.f)*lids.z));
        float lash=(.30f*sq(u)-.27f)*(1.f-smile)+(.10f-.62f*sq(u))*smile;
        // At rest the upper lid just covers the top of the iris.
        // It follows the gaze, down more than up.
        float awake=.98f-.26f*sq(u)-.17f*max(0.f,gazeY)+.07f*max(0.f,-gazeY)+(wide>0.f?.16f:.62f)*wide;
        float upper=awake+(lash-awake)*shut-2.8f*shut*(1.f-shut)*sq(u);
        float rest=-1.60f+(1.26f-.50f*sq(u))*smile*(2.f-smile);
        float lower=rest+(lash-rest)*shut*shut-.9f*shut*(1.f-shut)*sq(u);
        float open=min(upper-v,v-lower);
        // Open lids sit a little lower, and the lashes move with them.
        float lidLine=1.f-smoothstep(.045f,.12f,abs(open-.08f*(1.f-shut)));
        float cover=1.f-smoothstep(-.02f,.08f,open-.10f*(1.f-shut));
        return lerp(eye,lerp(sable,ink,lidLine),cover);
    } else if(leg){
        float sock=p.y-fur.sock-2.8f*v-1.2f*sin(5.f*u+v)+2.6f*lock;
        // Short lines between the toes, thinning out over the knuckles. They stop
        // at the edge of the sole, where the pads sit.
        float crease=min(abs(u),abs(abs(u)-.39f));
        float seam=(1.f-smoothstep(.012f,.100f-.0045f*min(p.y,14.f),crease))*(1.f-smoothstep(8.f,14.f,p.y))*
                   smoothstep(.4f,1.5f,p.y);
        float3 toes=lerp(milk,float3(.56f,.38f,.30f),seam*smoothstep(.55f,.80f,v));
        float3 bare=lerp(sable,lerp(sable,ink,.70f),seam*smoothstep(.55f,.80f,v));
        base=lerp(toes,bare,smoothstep(-1.1f,1.1f,sock));
        if(p.y<1.5f) {
            float x=abs(p.x)-(region==Foreleg?21.f:56.f),z=p.z-(region==Foreleg?67.f:35.f);
            float pad=sq(x/6.6f)+sq((z+3.f)/5.f);
            // One pad in the middle of each toe.
            float digit=min(sq((abs(x)-2.3f)/1.9f)+sq((z-8.6f)/2.5f),
                            sq((abs(x)-6.9f)/1.9f)+sq((z-5.2f)/2.3f));
            base=lerp(base,float3(.97f,.57f,.52f),1.f-smoothstep(.75f,1.15f,min(pad,digit)));
        }
    } else if(region==Nose){
        base=lerp(float3(.71f,.31f,.27f),float3(.994f,.674f,.54f),smoothstep(-.7f,.89f,v));
        base=lerp(base,float3(.36f,.27f,.27f),fur.nose);
    } else if(region==Tongue){
        // Paler towards the tip, with a shallow line down the middle.
        float3 flesh=lerp(float3(.86f,.38f,.38f),float3(.99f,.62f,.58f),smoothstep(.45f,.95f,u));
        float top=smoothstep(-.1f,.4f,n.y+.5f*n.z);
        flesh=lerp(flesh,float3(.80f,.34f,.36f),.55f*top*(1.f-smoothstep(.04f,.20f,abs(v)))*(1.f-smoothstep(.82f,.95f,u)));
        float sun=dot(n,float3(-.393f,.703f,.593f));
        flesh=flesh*(.84f+.16f*smoothstep(-.25f,.45f,sun));
        return lerp(flesh,float3(.55f,.20f,.22f),.62f*(1.f-smoothstep(.08f,.30f,n.z)));
    } else if(region==Whisker){
        return lerp(milk,float3(.46f,.345f,.289f),smoothstep(.35f,.69f,u));
    }
    // One broad, wrapped light. The locks catch it unevenly, which breaks up the
    // edge of the shadow. Shade falls towards a warmer colour, never to grey, as
    // light scatters inside fur.
    float light=dot(n,float3(-.393f,.703f,.593f))+.10f*lock;
    float lit=smoothstep(-.62f,.78f,light);
    float value=.80f+.20f*lit;
    if(region==Bib) value*=1.f-(base.x<.4f?.20f:.10f)*smoothstep(112.f,158.f,p.y);
    // Carry the under-chin shadow over the shoulder. The haunch
    // meets the brighter rump, outside that shadow.
    if(region==Foreleg) value*=1.f-(.18f-.10f*seam)*smoothstep(70.f,128.f,p.y);
    value*=.80f+.20f*smoothstep(-4.f,22.f,floorHeight);
    if(furry) value*=1.f+.034f*lock;
    float dim=1.f-value;
    float3 shade=float3(base.x*(1.f-.80f*dim),base.y*(1.f-1.04f*dim),base.z*(1.f-1.16f*dim));
    if(!furry) return lerp(shade,ink,.83f*(1.f-smoothstep(.065f,.224f,n.z)));
    // Loose hair at the outline scatters the light. The glow is wide and its
    // edge follows the locks.
    float grazing=1.f-smoothstep(.02f,.62f,n.z+.07f*lock);
    float down=grazing*grazing*(.50f+.50f*smoothstep(-.5f,.7f,n.y));
    if(base.x<.4f) {
        float edge=1.f-smoothstep(.04f,.24f,n.z+.05f*lock);
        if(leg) edge*=1.6f-1.3f*smoothstep(44.f,96.f,p.y);
        return shade+float3(.150f,.117f,.104f)*down+float3(.075f,.058f,.055f)*edge
              +float3(.040f,.031f,.027f)*lit;
    }
    // A pale coat ends in a darker tone of its own colour, not in ink.
    float3 outline=float3(base.x*.62f,base.y*.49f,base.z*.43f);
    shade=shade+float3(.060f,.050f,.042f)*down;
    return lerp(shade,outline,.62f*(1.f-smoothstep(.03f,.25f,n.z+.05f*lock)));
}
