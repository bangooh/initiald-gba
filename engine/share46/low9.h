#ifndef BUMPER_BODY9
#define BUMPER_BODY9
#include "lowpoints.h"
#include "lowdata.h"
// 64x32 texture inside one 64x64 affine object. Blank margins leave room
// for road pitch at the near plane. Tail lights use the peer palette.
static const Car *lowRemote9;
static __attribute__((noinline,section(".run9"))) void unpackLow9(int index){
    const u8 *src=lowArt+lowOfs[index];
    u32 *dst=(u32*)(canvas46+4096);
    unsigned i=0;
    do {
        unsigned v=*src++;
        if(v<16){i+=v+1;continue;}
        u32 a,b;
        if(v<LOW_PAIR){
            unsigned r=v<LOW_LARGE?v-16:LOW_LARGE-16+((v-LOW_LARGE)<<8)+*src++;
            a=lowPair[2*r];b=lowPair[2*r+1];
        }else{
            unsigned r=((v-LOW_PAIR)<<16)+(src[0]<<8)+src[1];src+=2;
            a=lowRow[r/LOW_INDEX];b=lowRow[r%LOW_INDEX];
        }
        unsigned k=i*2-(i&1);
        dst[k]=a;dst[k+2]=b;++i;
    }while(i<256);
}
static inline unsigned pixelLow9(int x,int y){
    return (y>>3)*512+(x>>3)*64+(y&7)*8+(x&7);
}
static volatile int lowLens9[32];
#include "lowmap.h"
// The beam raster owns DMA3 outside VBlank. All of these are CPU stores.
static __attribute__((noinline,section(".run9"))) void lowZero9(u8 *dst,int n){
    __asm__ volatile(
    "mov r0,#0\n mov r1,#0\n mov r2,#0\n mov r3,#0\n"
    "1:\n.rept 16\n stmia %0!,{r0-r3}\n.endr\n subs %1,%1,#1\n bne 1b"
    :"+&r"(dst),"+&r"(n)::"r0","r1","r2","r3","cc","memory");
}
// In the flat spans of the car, eight columns share a depth. No DMA in the
// active display. Blend only where the 3D wheelbase actually covers the columns.
static __attribute__((noinline,section(".run9"))) void projectRows9(int extent,int reload,int k9){
    if(reload){
        lowZero9(canvas46,2);
        if(extent<=24){
            for(int j=1;j<8;j++){
                u32 *left=(u32*)(canvas46+512*j),*right=left+112;
                for(int i=0;i<16;i++)left[i]=right[i]=0;
            }
        }
    }
    const u8 *base=canvas46+4096;
    int lo=extent<=24?4:0,hi=32-lo;
    for(int k=lo;k<hi;){
        unsigned x=(k>>2)*64+2*(k&3);
        const u8 *s=base+x;
        u8 *d=canvas46+x+512;
        int scale=lowLens9[k];
        const u16 *map=lowMap9+(scale-32)*56;
        unsigned rows=7;
        if(!(k&3) && scale==lowLens9[k+3]){
            __asm__ volatile(
             "1:\n .set row9a,0\n .rept 8\n"
             "ldrh r12,[%2],#2\n add r12,%1,r12\n ldmia r12,{r3,r4}\n"
             "stmia %0!,{r3,r4}\n"
             ".endr\n add %0,%0,#448\n subs %3,%3,#1\n bne 1b"
             :"+&r"(d),"+&r"(s),"+&r"(map),"+&r"(rows)::"r3","r4","r12","cc","memory");
            k+=4;
        }else if(!(k&1) && scale==lowLens9[k+1]){
            __asm__ volatile(
             "1:\n .set row9b,0\n .rept 8\n"
             "ldrh r12,[%2],#2\n ldr r12,[%1,r12]\n str r12,[%0,#row9b]\n"
             ".set row9b,row9b+8\n .endr\n add %0,%0,#512\n subs %3,%3,#1\n bne 1b"
             :"+&r"(d),"+&r"(s),"+&r"(map),"+&r"(rows)::"r12","cc","memory");
            k+=2;
        }else{
            __asm__ volatile(
             "1:\n .set row9c,0\n .rept 8\n"
             "ldrh r12,[%2],#2\n ldrh r12,[%1,r12]\n strh r12,[%0,#row9c]\n"
             ".set row9c,row9c+8\n .endr\n add %0,%0,#512\n subs %3,%3,#1\n bne 1b"
             :"+&r"(d),"+&r"(s),"+&r"(map),"+&r"(rows)::"r12","cc","memory");
            ++k;
        }
    }
    (void)k9;
}

// The player canvas is dormant during a bumper draw. Back up its borrowed
// region and restore it after the last front-view kernel, before VBlank.
// The hardware beam uses DMA3, so all transfers are from the CPU.
extern u32 __run9_start[],__run9_src[],__run9_end[];
static u32 canvasBack9[384] __attribute__((aligned(4)));
// The lens changes on a view switch, when the VBlank upload is also
// expensive. Run the three exact 32-byte copy loops from internal RAM.
static FAST void burst9(u32 *dst,const u32 *src){
    unsigned n=((unsigned)__run9_end-(unsigned)__run9_start)>>5;
    __asm__ volatile(
        "1:\n ldmia %1!,{r2-r8,r12}\n stmia %0!,{r2-r8,r12}\n"
        "subs %2,%2,#1\n bne 1b"
        :"+&r"(dst),"+&r"(src),"+&r"(n)::"r2","r3","r4","r5","r6","r7","r8","r12","cc","memory");
}
static __attribute__((noinline)) void prepareLow9(int m,int q,const LowAnchor9 *p,int k,int sign){
    static u16 dot[2];
    static u8 previous[2];
    unsigned a=phase41(motion41.front,4),b=phase41(motion41.rear,4);
    int lock=steer51();
    motion41.key=a+(b<<5)+((lock+8)<<10)+((k+35)<<16);
    rival.pose=q+26;
    int tag=tag41();
    if(rival.shown==tag)return;
    int reload=((rival.shown^tag)&(63|(1<<23)))!=0 || rival.shown<0;
    int project9=reload || ((rival.shown^tag)&0x7f000000);
    if(project9){
        burst9(canvasBack9,__run9_start);
        burst9(__run9_start,__run9_src);
    }
    if(reload){
        lowZero9(canvas46+4096,10);
        unpackLow9(m*53+q+26);
    }
    if(project9) {
        int f=sign*p->u[0],r=sign*p->u[1];
        int inc=(k && f!=r)?ratioW5(65536,r-f):0;
        // Straight-on views have one common scale. Saturated outer
        // rays are exactly the two endpoints of the original cubic.
        if(!inc){
            for(int j=0;j<32;j++)lowLens9[j]=64-k;
        }else{
            int u=(-124-f)*inc;
            for(int j=0;j<32;j++,u+=8*inc){
                int t=rnd(u,8);
                if(t<=0)lowLens9[j]=64-k;
                else if(t>=256)lowLens9[j]=64+k;
                else{
                    int s=rnd(t*t*(768-2*t),16);
                    lowLens9[j]=64-k+rnd(2*k*s,8);
                }
            }
        }
        projectRows9(p->extent,reload,k);
        burst9(__run9_start,canvasBack9);
    }else{
        if(dot[0])canvas46[dot[0]]=previous[0];
        if(dot[1])canvas46[dot[1]]=previous[1];
    }
    dot[0]=dot[1]=0;
    if(mag(q)>=5)for(int i=0;i<2;i++){
        int u=32+sign*rnd(p->u[i],2);
        int v=p->v[i]+40-(i?40:32);
        int phase=i?(int)b:(int)a;
        u+=i?0:rnd(lock,3);
        int x=clamp(u+(phase==1)-(phase==3),0,63);
        int y=27+rnd(v*lowLens9[x>>1],9)+(phase==2)-(phase==0);
        unsigned off=pixelLow9(x,y),ink=canvas46[off];
        if((ink>=4 && ink<=7)||ink==37||ink==46||ink==24||ink==34){
            dot[i]=off;previous[i]=ink;canvas46[off]=(phase&1)?6:7;
        }
    }
}
static __attribute__((noinline)) void drawLow9(int model,int pose,int heading,int distance){
    int q=pose-26,n=mag(q);
    const LowAnchor9 *p=lowAnchor9+model*27+n;
    const GripShape21 *g=shapes21+model;
    int sign=q>0?-1:1;
    // Linear scale is exact at the authoring plane. The visible rear panel
    // is closer than the model centre, especially for nearly straight views.
    int radius=6500-n*120;
    int inv=ratioW5((clamp(distance,4096,84*4096)-radius)*256,36864-radius);
    int pa=clamp(inv,4*p->extent+4,3500),z=inverse7(pa);
    int ax[2],ay[2],road[2],hand=q<0?-1:1;
    int sn=sine12(heading),cs=sine12(23040-heading);
    for(int i=0;i<2;i++){
        int l=i?g->rear:g->front;
        int r=hand*(i?g->rearTrack:g->halfTrack);
        int depth=distance+rnd(l*cs-r*sn,15);
        int across=rival.x+rnd(r*cs+l*sn,15);
        if(mode19==LINK_VS29 && lowRemote9){
            int j=i*2+(q<0);
            depth=lowRemote9->wheelZ[j]-car.s;
            across=lowRemote9->wheelX[j];
        }
        Ground44 foot=section44(depth,across,2);
        // depth[] is relative to the horizon, lens[r] starts one row lower.
        road[i]=foot.y-(flatW5?0:hillCar(foot.y-(horizon+1)*256));
        ax[i]=sign*p->u[i];ay[i]=p->v[i];
    }
    int dx=rnd((ax[0]-ax[1])*z,2);
    int gap=road[1]-road[0];
    int base=rnd((ay[1]-ay[0])*z,3);
    int span=rnd((ay[0]+ay[1]+80)*z,3);
    int k=0;
    // Nearly coincident wheel columns share the same depth lookup.
    // Keep the occluded front from displacing the visible back tire.
    if(n>5 && span>256){
        int gain=clamp((n-4)*8,0,32);
        k=clamp(ratioW5((gap-base)*64,span),-gain,gain);
    }
    int af=(ay[0]+40)*(64-k)-2560;
    int ar=(ay[1]+40)*(64+k)-2560;
    int rise=rnd((ar-af)*z,9);
    int tilt=0;
    if(n>=5 && mag(dx)>384){
        int limit=clamp((n-4)*4,0,31);
        tilt=clamp(ratioW5((rise-gap)*256,dx),-limit,limit);
    }
    // One orthogonal matrix applies to all materials on this car.
    int pc=-rnd(pa*tilt,8);
    int det=pa*pa+pc*pc;
    int co=ratioW5(65536*pa,det),si=ratioW5(-65536*pc,det);
    int yf=road[0]-rnd(128*ax[0]*si+af*co,9);
    int yr=road[1]-rnd(128*ax[1]*si+ar*co,9);
    int mx=rnd(cameraSample44[3]+rnd(sign*p->shift*co,4)-rnd(40*si,3),8);
    int rx=mx+rnd(128*ax[1]*co-ar*si,17);
    int fx=mx+rnd(128*ax[0]*co-af*si,17);
    int hidden=clamp((road[1]-156*256)>>3,0,256);
    hidden=clamp(hidden+clamp((mag(rx-120)-117)*32,0,256),0,256);
    int visible=clamp((129-mag(fx-120))*32,0,256);
    int blend=clamp((n-5)*24,0,124);
    blend=rnd(blend*visible,8);
    blend+=rnd((256-blend)*hidden,8);
    int my=rnd(yr+rnd((yf-yr)*blend,8),8);
    int large=pa<266;
    int r=large?64:32;
    int half=(p->extent*z+255)/256+4;
    cameraSample44[8]=mx;cameraSample44[9]=my;
    cameraSample44[10]=2*half;cameraSample44[11]=(26*z+128)>>8;
    if(mx+half<=0||mx-half>=240||my+r<=0||my-r>=160||items>=128)return;
    matrix(31,pa);
    obj[125].d=-pc;obj[126].d=pc;
    Obj *o=obj+items++;
    o->a=0x2100|(large?512:0)|((my-r)&255);
    o->b=0xc000|(31<<9)|((mx-r)&511);
    o->c=0x400|384;
    prepareLow9(model,q,p,k,sign);
}
#endif

