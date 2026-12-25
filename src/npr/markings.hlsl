// The pattern of a coat. Read before coat.hlsl, which lays the white over it.
float sq(float a) { return a*a; }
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
