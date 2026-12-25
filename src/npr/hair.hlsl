// Locks of fur lie on a lattice stretched along the hair. `around` wraps after
// `cells`, so the lattice closes behind a limb. The hash stays on small whole
// numbers, which the GPU and the offline renderer round alike.
float tuftAt(float column,float row,float cells) {
    column-=cells*floor(column/cells);
    float h=column*17.f+row*31.f;
    h-=289.f*floor(h/289.f);
    h=(h*34.f+1.f)*h;
    h-=289.f*floor(h/289.f);
    return h/144.f-1.f;
}
float locks(float around,float along,float cells) {
    // Each column starts at its own height, so no rows show across the coat.
    float column=floor(around),a=around-column;
    a=a*a*(3.f-2.f*a);
    float value=0.f;
    for(int i=0;i<2;i++) {
        float c=column+(float)i;
        float shifted=along+.5f*tuftAt(c,7.f,cells);
        float row=floor(shifted),b=shifted-row;
        b=b*b*(3.f-2.f*b);
        float strand=tuftAt(c,row,cells)*(1.f-b)+tuftAt(c,row+1.f,cells)*b;
        value+=strand*(i==0?1.f-a:a);
    }
    return value;
}
// Broad locks with finer hair between them, from -1 to 1. Hair runs down the
// trunk and the limbs, along the tail and away from the nose.
float hair(float3 p,float u,float v,int region) {
    float turn=atan2(u,v)/6.2831853f,along=p.y,cells=76.f,reach=1.f;
    if(region==Tail) {
        turn=atan2(sqrt(max(0.f,1.f-v*v)),v)/6.2831853f;
        along=230.f*u;cells=24.f;
    } else if(region==Foreleg || region==Hindleg) {
        cells=30.f;
    } else if(region==Ear) {
        turn=p.x/200.f;cells=44.f;
    } else if(region==Head) {
        // Behind the ears the lines run on down the nape instead of meeting.
        float x=p.x,y=p.y-168.f+1.8f*max(0.f,24.f-p.z);
        turn=atan2(x,y)/6.2831853f;
        float away=sqrt(x*x+y*y);
        along=away-.8f*p.z;cells=104.f;
        // The locks converge on the nose, where the hair is short anyway.
        reach=smoothstep(16.f,58.f,away);
    }
    float broad=locks(turn*cells,along/27.f,cells);
    float fine=locks(turn*cells*2.f,along/17.f+3.f,cells*2.f);
    return reach*(.5f*broad+.5f*fine);
}
