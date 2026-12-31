// Raised W-beam: project top and bottom at two different heights, then
// bin scanlines into 32 x 8 variable-coverage 4bpp objects. One upload per
// frame; the upper limit leaves headroom for the car and scenery. The
// markers remain ground-anchored at their actual distances.
#ifdef DUSK_RIDGE
#define RAIL_TILE RIDGE_RAIL
#ifdef DUSK_AKINA
#define RAIL_WIDTH 152
#else
#define RAIL_WIDTH 112
#endif
#else
#define RAIL_TILE (512+(OBJBYTES>>5))
#define RAIL_WIDTH 64
#endif
#define RAIL_SLOTS ((1024-RAIL_TILE)/4)
static u32 railImage[RAIL_SLOTS][32];
static int railCount;
static inline unsigned railsAt(unsigned m){
    return ACTIVE.rails[m>>2]>>((m&3)*2);
}
static inline int edgeAt(int y,int side){
#ifdef DUSK_RIDGE
    if(y<160)return (verge[side>0][y-VERGE_TOP]+128)>>8;
#endif
    int i=y<160?y:159;
    int width=side>0?edges[scanMeter[(i)-VERGE_TOP]].r:edges[scanMeter[(i)-VERGE_TOP]].l;
    int x=visualX[(i)-VERGE_TOP]+side*((visualScale[(i)-VERGE_TOP]*width)>>12);
    if(y>=160)x+=(y-159)*(visualX[(159)-VERGE_TOP]-visualX[(158)-VERGE_TOP]+side*(((visualScale[(159)-VERGE_TOP]-visualScale[(158)-VERGE_TOP])*width)>>12));
    return (x+128)>>8;
}
#ifdef P23_RAILS
extern const u32 railMask[];
extern const u16 railIndex23[8][65];
_Static_assert(RAIL_WIDTH==64,"pack23 requires the 64-pixel R22 rail bank");
#else
extern const u32 railMask[8][RAIL_WIDTH+1][RAIL_WIDTH+32];
#endif
#if defined(DUSK_BEAM)
// Only the projected steel is visible. No extrapolation.
#elif defined(DUSK_BEND)
// The road direction is shared by both shoulders. Spend one fewer
// scanline on the rising tip for each eight pixels away from centre.
static __attribute__((noinline)) int railBend(int side,int toe,int *a,int *b,int *lo,int *hi){
    int h=horizon-VERGE_TOP,mask=side<0?1:2;
    int centre=(visualX[h+4]+128)>>8;
    int offset=centre>120?centre-120:120-centre;
    int rise=(offset<=12)+(offset<=20)+(offset<=28);
    int reach=!(railsAt(scanMeter[h+4])&mask)?0:
              !(railsAt(scanMeter[h+3])&mask)?1:
              !(railsAt(scanMeter[h+1])&mask)?2:3;
    int step=clamp(centre-toe,-24,24);
    int flat=reach<3-rise?reach:3-rise;
    int tip=toe+((step*flat+2)>>2),prev=tip;
    for(int n=flat+1;n<=reach;n++){
        int x=toe+((step*n+2)>>2),z=prev+(prev<x)-(prev>x);
        prev=x;
        if(z<x){int tmp=z;z=x;x=tmp;}
        if(x>=240||z<0)continue;
        int j=3+flat-n;
        a[j]=x;b[j]=++z;
        if(x<*lo)*lo=x;
        if(z>*hi)*hi=z;
    }
    return tip;
}
#elif defined(DUSK_ANCHOR)
// The road starts at horizon+4. The three farther samples describe the
// length of a one-pixel cap on that row, never three steps into the sky.
// For both camera heights r=3,2,1 round to ground rows 4,3,1. Stop at
// the first missing segment instead of drawing a detached continuation.
static __attribute__((noinline)) int railTip(int side,int toe){
    int h=horizon-VERGE_TOP;
    int mask=side<0?1:2;
    if(!(railsAt(scanMeter[h+4])&mask))return toe;
    int n=!(railsAt(scanMeter[h+3])&mask)?1:
           !(railsAt(scanMeter[h+1])&mask)?2:3;
    int step=clamp(((visualX[h+4]+128)>>8)-toe,-24,24);
    return toe+((step*n+2)>>2);
}
#endif
#ifdef DUSK_REACH
static __attribute__((noinline)) void distantRail(int bottom,int side,int *a,int *b,int *low,int *high){
    int lo=*low,hi=*high;
    // Reuse the three empty rows. Sample adjacent projected
    // road contacts and stop at the first break in the steel.

    int h=horizon-VERGE_TOP, k=(bottom*4+128)>>8;
    int m=scanMeter[h+k], x=edgeAt(horizon+k,side);
    for(int i=3;i>=1;i--){
        k=(bottom*i+128)>>8;
        int next=scanMeter[h+k];
        if((unsigned)(next-m)>=railRuns[side>0][m])break;
        int z=edgeAt(horizon+k,side);
        if(z-x>16||x-z>16)break;
        int l=z<x?z:x, u=(z>x?z:x)+1;
        if(l>=240||u<=0)break;
        a[i-1]=l;b[i-1]=u;
        if(l<lo)lo=l;
        if(u>hi)hi=u;
        x=z;m=next;
    }
    // Reserve up to a screen width for the second shoulder.
    int spare=RAIL_SLOTS-railCount;
    if(128-items<spare)spare=128-items;
    if(side<0)spare-=8;
    if((hi>240?240:hi)-(lo<0?0:lo)>spare*32){
        for(int j=0;j<3;j++)a[j]=b[j]=0;
        return;
    }
    *low=lo;*high=hi;
}
#endif
#if defined(R22_PROJECT_RAILS) && !defined(DUSK_NATIVE) && !defined(DUSK_SCENE)
#define R23_RAIL_STYLE
// Material varies every 128 m. Markers repeat every 16 m. One ROM byte
// selects the original four styles on both sides. Low nibble is left.
// An unsigned 15-bit station admits 256 groups, even on longer routes.
#define R23_PAIR(left,right) (((left)*2)|(((right)*2+1)<<4))
#define R23_GROUP(a,b,c) {a,b,b,b,c,b,b,b,b,b,b,b,c,b,b,b}
#define R23_STEEL R23_GROUP(R23_PAIR(1,1),R23_PAIR(0,0),R23_PAIR(3,3))
#define R23_LEFT  R23_GROUP(R23_PAIR(2,1),R23_PAIR(2,0),R23_PAIR(2,3))
#define R23_RIGHT R23_GROUP(R23_PAIR(1,2),R23_PAIR(0,2),R23_PAIR(3,2))
#define R23_BLOCK R23_STEEL,R23_LEFT,R23_STEEL,R23_STEEL,R23_RIGHT,R23_STEEL
#define R23_QUAD R23_BLOCK,R23_BLOCK,R23_BLOCK,R23_BLOCK
#define R23_DOZEN R23_QUAD,R23_QUAD,R23_QUAD
static const u8 railPattern23[256][16]={
    R23_DOZEN,R23_DOZEN,R23_DOZEN,R23_QUAD,R23_BLOCK,R23_BLOCK,
    R23_STEEL,R23_LEFT,R23_STEEL,R23_STEEL
};
#undef R23_DOZEN
#undef R23_QUAD
#undef R23_BLOCK
#undef R23_RIGHT
#undef R23_LEFT
#undef R23_STEEL
#undef R23_GROUP
#undef R23_PAIR
#endif
#ifdef FAST_RAIL33
// R64. The bumper lens advances 364/256 road rows per rail scanline.
// At a physical endpoint it can skip the only in-frame sample. Consult
// the intervening row only when the normal pass emitted no beam. Both
// rays must belong to the SAME occupied metre, with no beam on the
// preceding ray. Never bridge different sections or reuse an old frame.
static __attribute__((noinline)) void railEnd64(void){
    if(!frontView || !railBits33 || items>=128)return;
    // Pairs (r,at) where round(r*364/256)-round((r-1)*364/256)==2.
    static const u8 gaps[][2]={
        {6,9},{9,13},{11,16},{14,20},{16,23},{18,26},{21,30},{23,33},
        {25,36},{28,40},{30,43},{32,46},{35,50},{37,53},{40,57},
        {42,60},{44,63},{47,67},{49,70},{51,73},{54,77},{56,80},{59,84}
    };
    for(unsigned j=0;j<sizeof gaps/sizeof gaps[0];j++){
        int at=horizon+gaps[j][1];
        if(at>=160)break;
        int row=at-64;
        unsigned starts=railSides[row]&railSides[row-1]&~railSides[row-2]&0x88;
        if(!starts || scanMeter[at-1]!=scanMeter[at])continue;
        for(int side=0;side<2;side++){
            if(!(starts&(8u<<(4*side))))continue;
            int x=(verge[side][row-1]+128)>>8;
            int next=(verge[side][row]+128)>>8;
            int span=side?240-x:x+1;
            if((unsigned)(span-1)>=16 || (side?next<240:next>=0))continue;
            // Only the part between the last visible endpoint and the
            // screen edge survives clipping. Preserve the road-facing lip.
            unsigned style=(railSides[row-1]>>(4*side))&7;
            const u32 *ink=railMask+railIndex23[style][64]+8+(side?0:64-span);
            u32 *dst=railImage[0];
            for(int n=0;n<32;n++)dst[n]=0;
            dst[0]=ink[0];
            if(span>8)dst[8]=ink[8];
            Obj *o=&obj[items++];
            o->a=(horizon+gaps[j][0]-hillShift((gaps[j][0]-1)*256))|(span>8?0x4000:0);
            o->b=side?x:0;
            o->c=RAIL_TILE|0xd400;
            railCount=1;
            return;
        }
    }
}
static FAST void rail(void){
    railCount=0;
    int bottom=frontView?364:328,top=frontView?614:439;
    for(int side=-1;side<=1;side+=2){
        int shift=side<0?0:4;
        if(!(railBits33&(side<0?1:2)))continue;
        const int *trace=verge[side>0];
        const Edge *last=edges+scanMeter[159];
        int width=side>0?last->r:last->l;
        int slope=visualX[159]-visualX[158]+side*(((visualScale[159]-visualScale[158])*width)>>12);
        int origin=trace[95]-159*slope;
        // r counts display lines here. hillRow gives the flat row on each.
        for(int r=hillTop+1;r+horizon<160;r+=8){
            const i16 *flat=hillRow+HILL_UP-1+r;
            int first=horizon+((bottom*((flat[0]>>4)+16)+2048)>>12);
            if(first>=159){
                if(!(railSides[95]&(8<<shift)))break;
                int v=origin+first*slope+128;
                if((v>=(240<<8)&&slope>=0) || (v<0&&slope<=0))break;
            }
            // Keep eight scanlines together in fast stack memory. A clipped
            // row uses a sentinel start beyond every possible output tile.
            struct Band {int a,b;unsigned material;} p[8];
            _Static_assert(sizeof(struct Band)==12,"rail row layout");
            int lo=240,hi=0;
            for(int j=0;j<8;j++){
                if(horizon+r+j>=160){p[j].a=32<<15;continue;}
                int q=(flat[j]>>4)+16; // flat rows start at horizon+1
                int at=horizon+((bottom*q+2048)>>12),bt=horizon+((top*q+2048)>>12);
                unsigned style=railSides[(at<160?at:159)-64]>>shift;
                if(!(style&8)){p[j].a=32<<15;continue;}
                int x=((at<160?trace[at-64]:origin+at*slope)+128)>>8;
                int z=((bt<160?trace[bt-64]:origin+bt*slope)+128)>>8;
                if(z<x){int temp=x;x=z;z=temp;}
                if(x>=240||z<0){p[j].a=32<<15;continue;}
                // The 64-pixel mask starts at x. Offscreen pixels used to
                // consume the mask and erase even the road-facing edge.
                if(x<0 && z-x>=64)x=z<64?z-63:0;
                p[j].a=x;p[j].b=++z;p[j].material=style&7;
                if(x<lo)lo=x;
                if(z>hi)hi=z;
            }
            for(int base=lo<0?0:lo;base<hi && base<240;base+=32){
                if(railCount==RAIL_SLOTS||items>=128)return;
                Obj *o=&obj[items++];
                // hi is exclusive. The tail only needs leading tiles of
                // the 32x8 strip. Keep the four-tile upload and OBJ index.
                int span=(hi>240?240:hi)-base;
                o->a=(horizon+r)|(span>8?0x4000:0);
                o->b=base|(span>16?0x4000:0);
                o->c=(RAIL_TILE+railCount*4)|0xd400;
                u32 *dst=railImage[railCount++];
                // Load a row in one LDM. The unclipped coverage and the
                // mask index are identical to the portable P23 path below.
                // Clear every tile the current OBJ can read. The tail
                // after an 8- or 16-pixel strip is never referenced.
                struct Band *q=p;
                __asm__ volatile(
                    "mov r4,#8\n"
                    "1:\n"
                    "ldm %1!,{r5,r6,r7}\n"
                    "sub r8,r5,%2\n"
                    "cmp r8,#32\n"
                    "bge 3f\n"
                    "cmp r6,%2\n"
                    "ble 3f\n"
                    "sub r6,r6,r5\n"
                    "cmp r6,#64\n"
                    "movgt r6,#64\n"
                    "add r7,r7,r7,lsl #6\n"
                    "add r7,r7,r6\n"
                    "add r7,%3,r7,lsl #1\n"
                    "ldrh r7,[r7]\n"
                    "add r7,%4,r7,lsl #2\n"
                    "add r6,r6,#8\n"
                    "rsb r8,r8,#8\n"
                    "cmp r8,r6\n"
                    "ldrlo r5,[r7,r8,lsl #2]\n"
                    "movhs r5,#0\n"
                    "str r5,[%0]\n cmp %5,#8\n ble 2f\n"
                    "add r8,r8,#8\n"
                    "cmp r8,r6\n"
                    "ldrlo r5,[r7,r8,lsl #2]\n"
                    "movhs r5,#0\n"
                    "str r5,[%0,#32]\n cmp %5,#16\n ble 2f\n"
                    "add r8,r8,#8\n"
                    "cmp r8,r6\n"
                    "ldrlo r5,[r7,r8,lsl #2]\n"
                    "movhs r5,#0\n"
                    "str r5,[%0,#64]\n"
                    "add r8,r8,#8\n"
                    "cmp r8,r6\n"
                    "ldrlo r5,[r7,r8,lsl #2]\n"
                    "movhs r5,#0\n"
                    "str r5,[%0,#96]\n"
                    "2:\n"
                    "add %0,%0,#4\n"
                    "subs r4,r4,#1\n"
                    "bne 1b\n"
                    "b 4f\n"
                    "3:\n"
                    "mov r5,#0\n"
                    "str r5,[%0]\n cmp %5,#8\n ble 2b\n"
                    "str r5,[%0,#32]\n cmp %5,#16\n ble 2b\n"
                    "str r5,[%0,#64]\n"
                    "str r5,[%0,#96]\n"
                    "b 2b\n"
                    "4:\n"
                    : "+&r"(dst), "+&r"(q)
                    : "r"(base), "r"(railIndex23), "r"(railMask), "r"(span)
                    : "r4","r5","r6","r7","r8","cc","memory");
            }
        }
    }
}
#else
static FAST void rail(void){
    railCount=0;
    int bottom=frontView?364:328;
    int top=frontView?614:439;
#ifdef DUSK_BEAM
    // Near rows own the finite tile pool first, alternating shoulders.
    for(int r=((158-horizon)&~7)+1;r>0;r-=8){
        for(int side=-1;side<=1;side+=2){
#else
    for(int side=-1;side<=1;side+=2){
#ifdef R22_PROJECT_RAILS
        // The extrapolation uses row 159's width on BOTH scale samples.
        // Differencing the projected positions themselves would introduce
        // visible kinks at width changes and change fixed-point rounding.
        const int *trace=verge[side>0];
        const Edge *last=edges+scanMeter[159];
        int width=side>0?last->r:last->l;
        int slope=visualX[159]-visualX[158]+side*(((visualScale[159]-visualScale[158])*width)>>12);
        int origin=trace[159-64]-159*slope;
#endif
#ifdef DUSK_VERGE
#ifndef DUSK_ANCHOR
        // At r=1..3 individual depth samples can face opposite sides of
        // a hairpin. Join the first full beam to the visible road direction.
        int toe=edgeAt(horizon+((bottom*4+128)>>8),side);
        int towards=((visualX[horizon+4-VERGE_TOP]+128)>>8)-toe;
        int step=clamp(towards,-24,24);
#endif
        for(int r=1;r+horizon<160;r+=8){
#else
        for(int r=4;r+horizon<160;r+=8){
#endif
#endif
#ifdef R23_RAIL_STYLE
            // From sample 159 onward both endpoints use the same straight
            // continuation and the same final flag. Once the nearer one
            // exits moving outward, no later row can re-enter the display.
            int first=horizon+((bottom*r+128)>>8);
            if(first>=159){
                if(!(railSides[95] & (side<0?1:2)))break;
                int v=origin+first*slope+128;
                if((v>=(240<<8)&&slope>=0) || (v<0&&slope<=0))break;
            }
#endif
            int a[8],b[8],lo=240,hi=0;
#ifdef R23_RAIL_STYLE
            int sample[8];
#endif
            for(int j=0;j<8;j++){
                int y=horizon+r+j;
#ifdef DUSK_ANCHOR
                // Retain the existing 8-row OBJ bins and their budgets.
                if(r+j<4){a[j]=b[j]=0;continue;}
#endif
                if(y>=160){a[j]=b[j]=0;continue;}
#ifdef R22_PROJECT_RAILS
                int at=horizon+((bottom*(r+j)+128)>>8);
                if(!(railSides[(at<160?at:159)-64] & (side<0?1:2))){
                    a[j]=b[j]=0;
                    continue;
                }
                int bt=horizon+((top*(r+j)+128)>>8);
                int x=((at<160?trace[at-64]:origin+at*slope)+128)>>8;
                int z=((bt<160?trace[bt-64]:origin+bt*slope)+128)>>8;
#else
#if defined(DUSK_NATIVE) || defined(ACTIVE)
                int at=horizon+((bottom*(r+j)+128)>>8);
                if(!(railsAt(scanMeter[(at<160?at:159)-VERGE_TOP]) & (side<0?1:2))){
                    a[j]=b[j]=0;
                    continue;
                }
#endif
                int x=edgeAt(horizon+((bottom*(r+j)+128)>>8),side);
                int z=edgeAt(horizon+((top*(r+j)+128)>>8),side);
#endif
#if defined(DUSK_BEAM)
                // Both endpoints are sampled from the road.
#elif defined(DUSK_ANCHOR)
                int toe=x;
#elif defined(DUSK_VERGE)
                if(r+j<4){
                    int n=4-r-j;
                    x=toe+((step*n+2)>>2);
                    z=toe+((step*(n-1)+2)>>2);
                    z+=(z<x)-(z>x); // next scanline owns its start pixel
                }
#endif
                if(z<x){int t=x;x=z;z=t;}
#if defined(DUSK_ANCHOR) && !defined(DUSK_BEAM)
                if(r+j==4){
#ifdef DUSK_BEND
                    int tip=railBend(side,toe,a,b,&lo,&hi);
#else
                    int tip=railTip(side,toe);
#endif
                    if(tip<x)x=tip;
                    if(tip>z)z=tip;
                }
#endif
                if(x>=240||z<0){a[j]=b[j]=0;continue;}
                z++;
#ifdef DUSK_RIDGE
                // Keep the edge facing the road even on extreme camera angles.
                if(z-x>RAIL_WIDTH){
                    if(side<0)x=z-RAIL_WIDTH;
                    else z=x+RAIL_WIDTH;
                }
#endif
#ifdef R23_RAIL_STYLE
                sample[j]=at<160?at:159;
#endif
                a[j]=x;b[j]=z;
                if(x<lo)lo=x;
                if(z>hi)hi=z;
            }
#ifdef DUSK_REACH
            if(r==1)distantRail(bottom,side,a,b,&lo,&hi);
#endif
#ifdef DUSK_BEAM
            // Omit the rest of the distance range if the next full
            // band cannot fit, without leaving a partial strip.
            int span=(hi<240?hi:240)-(lo>0?lo:0);
            if(span>(RAIL_SLOTS-railCount)*32 || span>(128-items)*32)return;
#endif
            for(int base=clamp(lo,0,240);base<hi && base<240;base+=32){
                if(railCount==RAIL_SLOTS||items>=128)return;
                Obj *o=&obj[items++];
                o->a=(horizon+r)|0x4000;
                o->b=base|0x4000;
                o->c=(RAIL_TILE+railCount*4)|0xd400;
                u32 *p=railImage[railCount++];
                for(int j=0;j<8;j++){
                    int begin=a[j]-base,end=b[j]-base;
                    int size=end-begin;
                    if(size<=0 || end<=0 || begin>=32){
                        p[j]=p[8+j]=p[16+j]=p[24+j]=0;
                        continue;
                    }
                    size=clamp(size,1,RAIL_WIDTH);
#ifdef R23_RAIL_STYLE
                    unsigned m=scanMeter[sample[j]-VERGE_TOP];
                    unsigned pair=railPattern23[m>>7][m&15];
                    unsigned material=(pair>>(side<0?0:4))&7;
#else
                    int line=clamp(horizon+((bottom*(r+j)+128)>>8),0,159);
                    int m=scanMeter[(line)-VERGE_TOP];
#ifdef DUSK_NATIVE
                    // Material 26 is corrugated metal even beside masonry.
                    int stone=0;
#elif defined(DUSK_SCENE)
                    int stone=sceneSides[m>>3] & (side<0?1:2);
#else
                    int stone=((m>>7)%6==1&&side<0)||((m>>7)%6==4&&side>0);
#endif
                    int style=stone?2:((m&15)==0?1:(m&7)==4?3:0);
                    unsigned material=style*2+(side>0);
#endif
#ifdef P23_RAILS
                    const u32 *mask=railMask+railIndex23[material][size];
                    unsigned count=(unsigned)size+8;
#else
                    const u32 *mask=railMask[material][size];
                    unsigned count=RAIL_WIDTH+32;
#endif
                    for(int k=0;k<4;k++){
                        int offset=k*8-begin+8;
                        p[k*8+j]=(unsigned)offset<count?mask[offset]:0;
                    }
                }
            }
        }
    }
}

#endif
