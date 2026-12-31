#ifndef TOUR_PEER_RENDER29_H
#define TOUR_PEER_RENDER29_H
// Include after twin29/twin.h. The ordinary AI continues to use rival/battle.h.
enum { PEER_ANGLES29=11, PEER_FRAMES29=38*PEER_ANGLES29 };
extern const u32 peerAtlas29[];

// A 16-bit mask covers two 8x8 tiles. Emit all 256 row pairs, including
// transparent ones, so a narrower replacement never inherits old pixels.
#if defined(__arm__) && !defined(__thumb__) && !defined(PEER_ROM29)
#define PEER_FAST29 __attribute__((noinline,section(".iwram")))
#else
#define PEER_FAST29 __attribute__((noinline))
#endif
#if defined(__arm__) && !defined(__thumb__)
__attribute__((naked))
#endif
static PEER_FAST29 __attribute__((unused)) void peerRows29(volatile u32 *dst,const u16 *src,const u32 *rows){
#if defined(__arm__) && !defined(__thumb__)
    __asm__ volatile(
        "stmdb sp!,{r4-r7}\n\t"
        "mov r12,#16\n\t"
        "1:\n\tldrh r4,[r1],#2\n\tmov r5,#16\n\t"
        "2:\n\tmovs r4,r4,lsr #1\n\t"
        "movcc r6,#0\n\tmovcc r7,#0\n\t"
        "ldrhcs r3,[r1],#2\n\taddcs r3,r2,r3,lsl #2\n\tldmiacs r3,{r6,r7}\n\t"
        "stmia r0!,{r6,r7}\n\t"
        "subs r5,r5,#1\n\tbne 2b\n\t"
        "subs r12,r12,#1\n\tbne 1b\n\t"
        "ldmia sp!,{r4-r7}\n\tbx lr");
#else
    for(int i=0;i<16;i++){
        unsigned mask=*src++;
        for(int j=0;j<16;j++,mask>>=1){
            u32 a=0,b=0;
            if(mask&1){
                const u32 *r=rows+(*src++);
                a=r[0];b=r[1];
            }
            *dst++=a;*dst++=b;
        }
    }
#endif
}
#undef PEER_FAST29

static inline unsigned peerFrame29(unsigned model,unsigned lamps,int relative){
    // Stock states are separate geometry on the Trueno only. For other
    // cars the lamp indices receive the same colours as the local player.
    unsigned bank=model;
    if(!model && lamps!=1)bank=lamps?34+lamps:35;
    unsigned v=relative<0?(unsigned)-relative:(unsigned)relative;
    // Angles in garage/render/player.bin units (360/256 degrees).
    // Pick the nearest from 0, +/-2, +/-5, +/-8, +/-13 and +/-20.
    int i=(v>=360)+(v>=1260)+(v>=2340)+(v>=3780)+(v>=5940);
    return bank*PEER_ANGLES29+5+(relative<0?-i:i);
}
static inline int peerYaw29(int station){
    int n=clamp(station>>12,0,ROAD_END);
    int angle=route[n].angle;
    int diff=n<ROAD_END?(i16)(route[n+1].angle-angle):0;
    return angle+((diff*(station&4095))>>12);
}
static __attribute__((noinline)) void twinDraw29(void){
    rival.pose=-1;
    if(rival.s>=ROAD_END*4096)return;
#ifdef ORIGINAL_CAMERA39
    unsigned other=twinLocal29()^1u;
    const Car *remote=twinCar29(other);
    // Both sides draw from the last committed pair. No animation time
    // advances in this function when a serial reply has to be retried.
    lean43.p=angle43(remote->pitch,lean43.ip);
    lean43.r=angle43(remote->roll,lean43.ir);
    motion41.steer=clamp(remote->lock,-8,8)*32;
    peerColor54=twinSeat29(other)->paint;
    lowRemote9=remote;
    rivalDraw39(31+(int)otherCar29,remote->body);
#else
    int gap=rival.s-car.s-(frontView?12288:7373);
    if(gap<(frontView?3072:-3*4096)||gap>=80*4096)return;
    int idx=(gap>>10)+12,view=frontView?2:0;
    int a=depth[idx][view],b=depth[idx+1][view];
    int r=clamp(a+(((b-a)*(gap&1023))>>10),3*256,150*256);
    int base=(horizon+1)*256+r;
    int row=clamp(base>>8,horizon+4,158),frac=base-row*256;
    row-=VERGE_TOP;
    int u=visualX[row]+(((visualX[row+1]-visualX[row])*frac)>>8);
    int sc=visualScale[row]+(((visualScale[row+1]-visualScale[row])*frac)>>8);
    int cx=(u+((rival.x*sc)>>12)+128)>>8;
    // New bank is a half-width sample of the full player; 40 px nominal
    // body width in the 64x32 OBJ, rear contact still at row 30.
    int width=clamp((sc*175+12800)/25600,3,80);
    int cy=((base+128)>>8)-(14*width+20)/40;
    if(cx < -64 || cx>=304 || cy>=192 || cy<0 || items>=128)return;
    unsigned peer=twinLocal29()^1u;
    int delta=(i16)(peerYaw29(rival.s)-peerYaw29(car.s));
    // 8192 route units per turn, Q8 degrees for both body and camera.
    int relative=twinCar29(peer)->body+delta*45/4-(frontView?car.path:lookYaw);
    rival.pose=(int)peerFrame29(twinSeat29(peer)->model,rival.lamps,relative);
    matrix(31,(40*256+width/2)/width);
    int large=width>40;
    Obj *o=obj+items++;
    o->a=0x6100|(large?512:0)|((cy-(large?32:16))&255);
    o->b=0xc000|(31<<9)|((cx-(large?64:32))&511);
    o->c=448|0x400;
#endif
}

// Palette index zero in each 4bpp scenery bank is transparent and unused.
// In an 8bpp OBJ the same entries 48..208 are ordinary independent colours.
static inline void peerPaint29(volatile u16 *pal,unsigned model,unsigned paint,unsigned lamps){
    const u16 *ramp=(lamps&2)?paintNightRamp20[paintSlot20[model][paint]]:paintRamp20(model,paint);
    for(unsigned i=0;i<8;i++)pal[48+i*16]=ramp[i];
    pal[176]=(lamps&1)?0x35bf:((lamps&2)?0x109f:0x2139);
    pal[192]=(lamps&1)?0x109f:((lamps&2)?0x0875:0x1051);
    pal[208]=(lamps&1)?0x73ff:((lamps&2)?0x29ff:0x1d3e);
}
#ifndef PEER_PAL29
#define PEER_PAL29 ((volatile u16*)0x05000200)
#endif
static __attribute__((noinline)) void twinUpload29(void){
#ifdef ORIGINAL_CAMERA39
    rivalUpload();
#else
    if(rival.pose<0)return;
    const TwinSeat29 *seat=twinSeat29(twinLocal29()^1u);
    int tag=rival.pose|(seat->paint<<9)|(rival.lamps<<15);
    if(rival.shown==tag)return;
    if((rival.shown&511)!=rival.pose){
        const u8 *blob=(const u8*)peerAtlas29;
        const u16 *src=(const u16*)(blob+peerAtlas29[rival.pose]);
        peerRows29((volatile u32*)VR(0x13800),src,peerAtlas29+PEER_FRAMES29);
    }
    peerPaint29(PEER_PAL29,seat->model,seat->paint,rival.lamps);
    rival.shown=tag;
#endif
}
#endif
