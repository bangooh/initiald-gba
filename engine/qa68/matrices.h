// Trees and parked cars share the remaining affine matrices after the HUD.
static __attribute__((noinline)) unsigned usedMatrices68(void){
    unsigned used=0;
    for(int i=0;i<items;i++)if(obj[i].a&256)used|=1u<<((obj[i].b>>9)&31);
    return used;
}

// Conservative bound per 16-line strip, including the HUD. This is
// R71 checks tree admission with the original parked-car boxes.
// Then test the actual expanded boxes against the full line budget.
static __attribute__((noinline)) int available68(int planTrees){
    static const u8 widths[]={8,16,32,64,16,32,32,64,8,8,16,32};
    static const u8 heights[]={8,16,32,64,8,8,16,32,16,32,32,64};
    int d[11]={0};
    for(int i=0;i<items;i++){
        unsigned a=obj[i].a;
        if((a&768)==512)continue;
        unsigned k=((a>>14)<<2)|(obj[i].b>>14);
        if(k>=12)continue;
        int twice=(a>>9)&1;
        int w=widths[k]<<twice,h=heights[k]<<twice;
        int y=a&255;
        if(y>=160)y-=256;
        // A pending car has no matrix number yet. Recover the ordinary
        // R70 bounds for this estimate without modifying the OAM list.
        if(planTrees && (a&0xff00)==0x4300 && (obj[i].c>>12)==14 && (k==4||k==6)){
            for(int j=0;j<stretchCount70;j++)if(stretch70[j].slot==i){
                int rate=stretch70[j].rate&127;
                w>>=1;h>>=1;
                int x=obj[i].b&511;
                if(x>=256)x-=512;
                x+=w+(stretch70[j].rate>>7);
                if(x<=-w/2 || x>=240+w/2)w=0;
                y+=(rate>>(h==16?2:3))+(rate<64);
                a&=~256u;
                break;
            }
            if(!w)continue;
        }
        int end=(y+h+15)>>4;
        if(end<=0)continue;
        int cost=a&256?10+2*w:w;
        d[y<0?0:y>>4]+=cost;
        if(end<10)d[end]-=cost;
    }
    int peak=0,now=0;
    for(int i=0;i<10;i++){now+=d[i];if(now>peak)peak=now;}
    // Bumper view advances faster through dense roadside rows.
    return (frontView?920:1100)-peak;
}
// The default ordinary OBJ is valid even if all affine slots are occupied.
static __attribute__((noinline)) void commitTrees68(void){
    int fresh=0,old=0;
    for(int j=0;j<queued68;j++){
        TreeRequest68 *q=requests68+j;
        if(q->first)fresh++;else old+=q->thin?138:266;
    }
    int space=fresh?available68(1)-old:0;
    if(!old && space<138){
        for(int j=0;j<queued68;j++)requests68[j].m=0;
        return;
    }
    unsigned used=usedMatrices68()|0x80000001u;
    int m=1;
    for(int j=0;j<queued68;j++){
        TreeRequest68 *q=requests68+j;
        q->m=0;
        if(q->first){
            int cost=q->thin?138:266;
            if(space<cost)continue;
            space-=cost;
        }
        while(m<31&&(used&(1u<<m)))++m;
        if(m>=31)continue;
        q->m=m;Obj *mat=obj+4*m;
        q->oldX=mat[0].d;q->oldY=mat[3].d;
        mat[0].d=q->mirror?-256:256;mat[3].d=q->inv;
        Obj *o=obj+q->slot;
        o->a=q->a;o->b=q->b|(m++<<9);o->c=q->c;
        history68[q->index]=q->stamp|1;
    }
}
