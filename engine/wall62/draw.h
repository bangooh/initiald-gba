// R62. The two route pairs with surveyed mesh faces use the finished BG1
// silhouette as the footing. Neither the solid bank nor OBJ contacts move.
#include "../build/mesh62.h"
static u8 wireHeight62[32] __attribute__((aligned(4)));
static int wireLive62;
// P14. Each nibble of the edge mask gates one BG1 pixel, including
// the post, top rail and the transparent wire holes in a partial tile.
static u32 wireBits14[32];
static u8 exposed14[32];
static int shift14;
// Valid only when exposed14 holds a nonempty previous span.
static u8 wirePost17[32] __attribute__((section(".scratch"), aligned(4)));
// One marker per surveyed seam. Every 83m window contains at most
// 30 markers, so the low five slot bits never alias within one pass.
// Keep six more tag bits to reject a marker arriving at the far end.
// Rows 0..23 store rail flags. Projection begins at 64.
_Static_assert(VERGE_TOP==0,"sky scratch");
#define pinHistory18 ((u16*)(void*)(visualX+24))
static u32 pinSeen18 __attribute__((section(".scratch")));
// Last four committed changes of each shared vertex in world azimuth.
// A pair of bits is zero when stationary, 01 when moving up, 10 down.
static u8 motion18[32] __attribute__((section(".scratch")));
static u8 rail15[32] __attribute__((section(".scratch")));
// P17. Project both ends of each visible interval, then sample its
// height at the common 8-pixel vertices. A fractional station is clipped
// before rasterisation. Overlaps choose the tallest visible footprint.
static __attribute__((noinline)) void paint17(int x,int a,int nearH,int farH){
    if(x>a){int q=x;x=a;a=q;q=nearH;nearH=farH;farH=q;}
    int lo=x<0?0:x,hi=a>248?248:a;
    if(lo>=hi)return;
    int first=lo>>3,end=(hi-1)>>3;
    u32 left=0xffffffffu<<((lo&7)*4),right=0xffffffffu>>(((-hi)&7)*4);
    int width=a-x;
    int inv=step17[width<1024?width:1023];
    int delta=((farH-nearH)*inv+128)>>8;
    for(int k=first;k<=end;k++){
        u32 bits=k==first?left:0xffffffffu;
        if(k==end)bits&=right;
        wireBits14[k]|=bits;
    }
    for(int k=first;k<=end+1;k++){
        int f=k*8-x;
        int h=f<=0?nearH:f>=width?farH:nearH+((f*delta+128)>>8);
        h=clamp((h+8)>>4,1,12);
        if(wireHeight62[k]<h)wireHeight62[k]=h;
    }
    wireLive62=1;
}
// P16. All distances come from the surveyed cross sections. Directory
// addresses are biased by one so that zero can denote an empty window.
static const u16 *lookup16(int m,int *side){
    const u16 *packed;
    unsigned flag;
    switch(courseId){
        case 0:packed=wire0_62;flag=near0_62[m>>3];break;
        case 1:packed=wire1_62;flag=near1_62[m>>3];break;
        case 4:packed=wire4_62;flag=near4_62[m>>3];break;
        case 5:packed=wire5_62;flag=near5_62[m>>3];break;
        default:return 0;
    }
    if(!flag)return 0;
    *side=flag>>15;
    return packed+(flag&32767)+(m&7);
}
// Bit 7 certifies that all nine stations, including both ends, carry
// fence. Short openings still go through the exact one-metre clipper.
static inline int projectH17(int word,int scale){
    return clamp(((((word&127)*scale)>>5)*invSky+8192)>>14,16,192);
}
static __attribute__((noinline)) void clip15(const u16 *src,int n,int fraction,int x,int a,int scale,int farScale){
    if(src[0]&128){
        paint17(x,a,projectH17(src[0],scale),projectH17(src[n],farScale));
        return;
    }
    if(!((src[0]|src[n])&127))return;
    int shift=n==8?11:n==4?10:9;
    int delta=a-x,start=0;
    for(int i=0;i<=n;i++){
        if(!(src[i]&127)){start=i+1;continue;}
        if(i<n && (src[i+1]&127))continue;
        int bias=n<<7;
        int l=start?start*256-fraction:0,r=i<n?(i+1)*256-fraction:n*256;
        int lo=x+((delta*l+bias)>>shift),hi=x+((delta*r+bias)>>shift);
        int dl=scale+(((farScale-scale)*l+bias)>>shift);
        int dr=scale+(((farScale-scale)*r+bias)>>shift);
        paint17(lo,hi,projectH17(src[start],dl),projectH17(src[i],dr));
    }
}
// The original mesh provides the vertical seams. Start at the farthest
// visible seam and walk towards the car. Q2 table, Q8 interpolation.
static const u16 *findPost17(unsigned q){
    const u16 *p;int n;
#define PIN17(I) case I:p=pins##I##_17;n=sizeof(pins##I##_17)/2-1;break
    switch(courseId){PIN17(0);PIN17(1);PIN17(4);default:p=pins5_17;n=sizeof(pins5_17)/2-1;break;}
#undef PIN17
    int lo=0;
    while(n-lo>1){int k=(lo+n)>>1;if(p[k]<=q)lo=k;else n=k;}
    return p+lo;
}
static __attribute__((noinline)) void project62(void){
    shift14=wireLive62 && pending==0 && !freshLensT2?
            ((32+(samplePan>>3)-(activePan>>3))&63)-32:(pending==0&&!freshLensT2?33:32);
    wireLive62=0;
    int m=clamp(car.s>>12,0,ROAD_END),s=-1;
    const u16 *src=lookup16(m,&s);
    cutBanks(src,s);
    int far=80;
    if(!src){
        // The last fence behind the car may precede an empty directory
        // block. Read only this tail, never the next 80 m from that block.
        if(frontView || m<3 || (m&7)>=3)return;
        src=lookup16(m-3,&s);
        if(!src || !((src[0]|src[1]|src[2])&127))return;
        src+=3;far=0;
    }
    // Three aligned spans. Clear the bit plane and the two byte planes
    // with word stores, also on the first frame before radio sync.
    for(int i=0;i<8;i++){
        ((u32*)(void*)wireHeight62)[i]=0;
        ((u32*)(void*)wirePost17)[i]=0;
        wireBits14[4*i]=wireBits14[4*i+1]=wireBits14[4*i+2]=wireBits14[4*i+3]=0;
    }
    // Use the same rim, Q5 lateral coordinate and projected near rays as
    // the solid support. At sub-three-row depth, narrow the image about
    // the last usable road centre instead of stopping at the 3-row clamp.
    int last=0,prev=80,lastScale=0;
    int origin=car.s>>4;
    u32 was=shift14<32?pinSeen18:0,seen=0;
    const u16 *post=findPost17((origin+far*256)>>6);
    for(int d=far;d>=-3;d-=d>24?8:d>12?4:d<0?1:2){
        int r=depth[d*4+12][frontView?2:0];
        // The chase lens can still see over two metres behind the axle.
        // Use the last interpolable road row for the clipped near ray.
        if(d==-3)r=((158-horizon)<<8)-1;
        int t=r<768?768:r;
        int j=horizon+1+(t>>8)-VERGE_TOP;
        if((unsigned)j>=159-VERGE_TOP)break;
        int sc=visualScale[j]+(((visualScale[j+1]-visualScale[j])*(t&255))>>8);
        int cx=visualX[j]+(((visualX[j+1]-visualX[j])*(t&255))>>8);
        if(r<768)sc=(sc*r*85+32768)>>16;
        const Edge *e=edges+clamp(m+d,0,ROAD_END);
        int gap=(src[d]>>8)<<7;
        int offset=s?e->r+gap:-e->l-gap;
        int x=(cx+((offset*sc)>>12)+((samplePan&7)<<8)+128)>>8;
        int scale=frontView?sc:((sc*228+128)>>8);
        if(d==-3){
            // Continue only an unbroken installation into the final sliver.
            if((src[-3]&127)&&(src[-2]&127))
                paint17(x,last,projectH17(src[-3],scale),projectH17(src[-2],lastScale));
            break;
        }
        if(d!=far){
            int start=origin+256*d;
            while(*post && (*post<<6)>=start){
                int f=(*post--<<6)-start;
                int shift=prev-d==8?11:prev-d==4?10:9;
                int sx=x+(((last-x)*f+((prev-d)<<7))>>shift);
                if((unsigned)sx<248){
                    // A cold projection has no motion history. Use the
                    // unfiltered marker, then seed tracking on the next
                    // complete refresh. The first RFU exchange is timed.
                    if(shift14==32){
                        wirePost17[sx>>3]|=1u<<(sx&7);
                        continue;
                    }
                    u32 id=(u32)(post+1)>>1;
                    int k=id&31;
                    u32 tag=(id<<5)&0xfc00,bit=1u<<k;
                    int dx=0;
                    if(was&bit){
                        u32 prior=pinHistory18[k];
                        if((prior&0xfc00)==tag){
                            // Compare in world bearing, not in screen X.
                            // A one-pixel return to the previous location
                            // must last one update. Never hold a larger turn.
                            int before=(int)(prior&255)-shift14*8;
                            int d=sx-before;
                            if((unsigned)(d+1)<=2){
                                if(d+((prior>>8)&3)==1 && (unsigned)before<248)sx=before;
                                else dx=d;
                            }
                        }
                    }
                    pinHistory18[k]=tag|((dx+1)<<8)|sx;
                    seen|=bit;
                    wirePost17[sx>>3]|=1u<<(sx&7);
                }
            }
            if(x!=last && (x>0||last>0) && (x<248||last<248))
                clip15(src+d,prev-d,(car.s>>4)&255,x,last,scale,lastScale);
        }
        if(!d){
            if(frontView || m<3 || (s?x>=248:x<=0))break;
            if((m&7)<3){
                const u16 *tail=lookup16(m-3,&s);
                if(!tail)break;
                src=tail+3;
            }
            if(!((src[-1]|src[-2])&127))break;
        }
        lastScale=scale;
        last=x;
        prev=d;
    }
    pinSeen18=seen;
}

// Tile storage is shared by the wall coping and the wire. A full
// unmodified tile is copied only once, and only when an edge crosses it.
static __attribute__((noinline)) u32 *edit17(u16 *slot,int *next){
    int tile=*slot&1023;
    if(tile>=384)return silhouette[tile-384];
    if(*next>=128)return 0;
    u32 *dst=silhouette[*next];
    const u32 *src=(const u32*)skyImage+8*tile;
    __builtin_memcpy(dst,src,32);
    *slot=(*slot&0xfc00)|(384+(*next)++);
    return dst;
}
// The top stone course is one texel wide. Its mask uses the exact
// pixel-centre interpolation of the opaque trapezoid and its wire.
// Bit zero brightens index 14 to 15 but retains the stone grain.
static __attribute__((noinline)) void capWall17(void){
    int next=changes;
    for(int i=0;i<31;i++){
        int a=wall58[i],b=wall58[i+1];
        if(a>=63&&b>=63)continue;
        int col=((samplePan>>3)+i)&63;
        u16 *map=vistaMap[col>>5]+(col&31);
        int y=a<b?a:b,last=(a>b?a:b)+1;
        if(last>64)last=64;
        const u32 *pat=lip17+(b-a+5)*6;
        while(y<last){
            u32 *dst=edit17(map+((y>>3)<<5),&next);
            if(!dst)break;
            int end=(y|7)+1;
            if(end>last)end=last;
            do {dst[y&7]|=*pat++;}while(++y<end);
        }
    }
    changes=next;
}
// Each nontransparent nibble is in [8, 15]. Its high bit expands to
// an opaque nibble, allowing one ROM word per trapezoid row.
static __attribute__((noinline)) void span17(u32 *dst,const u32 *pat,int count,u32 clip,u32 posts){
    for(int j=0;j<count;j++){
        u32 ink=pat[j]&clip;
        u32 hi=ink&0x88888888u;
        u32 mask=hi|(hi-(hi>>3));
        dst[j]=(dst[j]&~mask)|(ink&~posts);
    }
}
static __attribute__((noinline)) void compose62(void){

    int next=changes;
    // Retain the exposure of the same world column across panning.
    // A bank moving down while the wall rises can reveal four rows in
    // one update. Bound the exposed height and rail while keeping the base on the wall.
    int dir=shift14<0?-1:1;
    int behind=0;
    if(shift14==32){
        // No previous mesh to align on a cold projection.
        for(int i=0;i<32;i++){
            int h=wireHeight62[i],a=wall58[i];
            motion18[i]=0;
            rail15[i]=a-h;
            exposed14[i]=h?(h<<4)+clamp(h+3-a+support[i],0,15):0;
        }
    }else for(int i=dir<0?31:0;(unsigned)i<32;i+=dir){
        int h=wireHeight62[i];
        int prev=i+shift14;
        int memory=(unsigned)prev<32?motion18[prev]:0;
        int tail=behind;
        behind=memory;
        if(!h){exposed14[i]=motion18[i]=0;continue;}
        int motion=0;
        // W4. The roadside wire follows the top of the stone wall or
        // the shoulder when there is no wall. Do not use the distant bank.
        int a=wall58[i];
        // The left endpoint owns the column. Also retain the approach
        // through the three texels directly below the skyline.
        int cover=a-support[i];
        // Remember both the wire height and its visible part. A new
        // station starts with a short rail, even on the first live span.
        if(shift14!=32){
            int old=(unsigned)prev<32?exposed14[prev]:0;
            // When fully backed by hillside, introduce the wire below
            // the silhouette rather than stretching a tiny rail across it.
            int cap=old?(old>>4)+1:(cover>10?cover-8:2);
            if(old){
                int rel=a-rail15[prev];
                // P16. Round against the last top edge at the same bearing.
                // A rising wall already consumes one row of the allowance.
                // Leave two rows for catching up with a tall mesh on a bend.
                int rate=h-rel>2?2:1;
                if((unsigned)(h-rel+1)<=2 && rel>=2)h=rel>12?12:rel;
                if(rel+rate<cap)cap=rel+rate;
                if(cap<1)cap=1;
                if(h<rel-1)h=clamp(rel-1,1,12);
                int rise=cover+(old&15)-2;
                if(rise<2)rise=2;
                if(rise<cap)cap=rise;
                if(h>cap)h=cap;
                // Keep some headroom at the top of the original table
                // when the support is falling away. Do not force an
                // established rail down just to fit this rise budget.
                int guard=(unsigned)(i-4)>=24?6:8;
                if(h>rel && rel>=guard)h=rel;
                // Both interpolated panels touch this vertex. Opposing a
                // recent move at either end can make an interior texel jump
                // back even when the vertex itself was motionless.
                int ahead=prev+dir;
                int recent=memory|tail;
                if((unsigned)ahead<32)recent|=motion18[ahead];
                if((h>rel && (recent&170)) || (h<rel && (recent&85)))
                    h=clamp(rel,1,12);
                motion=(memory<<2)|(h>rel?1:h<rel?2:0);
            }else if(h>cap)h=cap;
        }
        wireHeight62[i]=h;
        motion18[i]=motion;
        rail15[i]=a-h;
        exposed14[i]=(h<<4)+clamp(h+3-cover,0,15);
    }
    for(int i=0;i<31;i++){
        u32 mask=wireBits14[i];if(!mask)continue;
        int a=wall58[i],b=wall58[i+1],leftH=wireHeight62[i],rightH=wireHeight62[i+1];
        int end=a>b?a:b;
        int y=a-leftH<b-rightH?a-leftH:b-rightH;
        if(y<1)y=1;
        int col=((samplePan>>3)+i)&63;
        int index=(b-a+5)*144+(leftH-1)*12+rightH-1;
        const u32 *pat=ink17+ends17[index];
        u16 *map=vistaMap[col>>5]+(col&31);
        // A post fills one pixel column all the way from its own
        // interpolated lower vertex to the roof, including mesh holes.
        unsigned dots=wirePost17[i];
        while(dots){
            int x=__builtin_ctz(dots);dots&=dots-1;
            if(!(mask&(15u<<(x*4))))continue;
            int r=x*2+1;
            int bot=a+(((b-a)*r+8)>>4);
            int top=a-leftH+(((b-a+leftH-rightH)*r+8)>>4);
            if(top<1)top=1;
            while(top<bot){
                u32 *dst=edit17(map+((top>>3)<<5),&next);
                if(!dst)break;
                int lim=(top|7)+1;
                if(lim>bot)lim=bot;
                u32 clear=15u<<(4*x),post=8u<<(4*x);
                do {dst[top&7]=(dst[top&7]&~clear)|post;}while(++top<lim);
            }
            mask&=~(15u<<(x*4));
        }
        for(int q=y&~7;q<end;q+=8){
            u32 *dst=edit17(map+4*q,&next);
            if(!dst)break;
            int limit=end<q+8?end:q+8;
            span17(dst+(y&7),pat-(end-y),limit-y,mask,0);
            y=limit;
        }
    }
    changes=next;
}
