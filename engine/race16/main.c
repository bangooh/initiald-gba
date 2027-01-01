// DUSK RUN • Haruna descent • GBA, 240 x 160, Mode 1
// No emulator services or external engine. Startup and asset labels in boot.s.
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short i16;
typedef struct {u16 a,b,c,d;} Obj;
#define ENABLE_PREFS34 1
#include "../prefs34/card.h"
#include "../garage/catalog.h"
#include "../build/p23/options.h"
#include "../build/s31/options.h"
#include "../build/x31/options.h"
#include "../build/s30/options.h"
#ifdef P23_PLAYER
#include "../build/p23/player23.h"
#else
#include "../build/player20.h"
#endif
#include "../garage/turn22/turn.h"
extern const u16 playerArt20[];
extern const u32 playerWords20[],truenoArt[];
static int drivingModel20;
#define REG(n) (*(volatile u16*)(0x4000000+(n)))
#define DISPLAY REG(0)
#define LINE REG(6)
#define TICK REG(0x108)
#define VR(n) ((volatile void*)(0x06000000+(n)))
#define report ((volatile u32*)0x02000000)
#define FAST __attribute__((section(".iwram"),noinline))
#if defined(__arm__) && !defined(__thumb__)
#define HILL_ROM __attribute__((noinline,target("thumb"))) // 16-bit ROM bus
#else
#define HILL_ROM __attribute__((noinline))
#endif
#define A 1
#define B 2
#define SELECT 4
#define START 8
#define RIGHT 16
#define LEFT 32
#define UP 64
#define DOWN 128
#define R 256
#define L 512
enum {MENU,COUNT,RUN,PAUSE,RESULT};
static int mag(int n){return n<0?-n:n;}
static int clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
#ifdef DUSK_AKINA
#include "../build/title_v3/akina/assets.h"
#else
#include "../build/race16/assets.h"
#ifndef DUSK_SCENE
#include "../build/objects70/cards.h"
#define SIGN36_BAKED
#endif
#endif
#if defined(DUSK_AKINA)
#include "../build/title_v3/akina/shapes.h"
#include "../build/title_v3/akina/ridge.h"
#include "../build/title_v3/akina/walls.h"
#include "../build/title_v3/akina/roadmarks.h"
#ifdef DUSK_NATIVE
#include "../build/title_v3/akina/native_road.h"
#endif
#elif defined(DUSK_WALL)
#include "../build/title_v3/wall/shapes.h"
#include "../build/title_v3/wall/ridge.h"
#include "../build/title_v3/wall/walls.h"
#include "../build/title_v3/vista/roadmarks.h"
#elif defined(DUSK_RIDGE)
#include "../build/title_v3/ridge/shapes.h"
#include "../build/title_v3/ridge/ridge.h"
#include "../build/title_v3/vista/roadmarks.h"
#elif defined(DUSK_VISTA)
#include "../build/title_v3/vista/shapes.h"
#include "../build/title_v3/vista/roadmarks.h"
#elif defined(DUSK_SCENE)
#include "../build/title_v3/scene/shapes.h"
#endif
#include "tour.h"
static int rainMode,timedMode,autoBrake,timeUp;
#define ROAD_WET (rainMode||courseId>=16)
#define FORCED_STOP autoBrake
#define TOUR21 1
#define TOUR22 1
#include "../tune22/tune.h"
static Tune22 tuning22;
#define TWIN_VS_BOOST29 1
static int twinPenalty29(int penalty);
#define TWIN_DIRECT30 1
#include "handling.h"
#include "feedback.h"
#include "../build/tour/extensions.h"
static GateClock gateClock;

#ifdef DUSK_AUDIO
#include "../title_v3/audio.h"
#else
#include "sound.h"
#endif

typedef struct { i16 step,tex,scale,fade; } Lens;
typedef struct {u32 pa,pc,x,y;} Scan;
extern const u8 gameColors[],letters[],trees[],moonColors[];
#ifndef DUSK_PROFILES
extern const u8 roadTexture[],mountains[],titleTiles[],titleMap[],menuColors[],moon[],nightMenu[],nightTitle[];
#endif
static int night=1;
static int startAt,endAt,stage,manual,cursor,pausedFrom,pausedTick,navId=-1;
static int lookYaw,swing,flash,sector;
#ifdef DUSK_CROWN
extern const Lens lens[][2];
extern const u16 depth[][2];
#else
extern const Lens lens[][3];
extern const u16 depth[][3];
#endif
extern const i16 sines[];
#ifndef DUSK_AUDIO
extern const u32 offsets[],stacks[],patchOffsets[],patches[];
#endif
static Scan scan[2][161];
#ifdef DUSK_RIDGE
static Obj obj[128] __attribute__((section(".data.ridgeOam"),aligned(4)));
#ifdef DUSK_LAYOUT
// Both cameras start the ground below row 64. Reuse the sky rows for
// ARM instructions to keep the distant tree pass in internal RAM.
#define VERGE_TOP 64
#else
#define VERGE_TOP 0
#endif
static short scanMeter[160-VERGE_TOP] __attribute__((section(".data.ridgeMeter")));
static int verge[2][160-VERGE_TOP] __attribute__((section(".data.verge")));
#else
static Obj obj[128] __attribute__((aligned(4)));
#endif
static int mapDirty=1;
static u16 map[32*20] __attribute__((aligned(4)));
static int state,tick,frame,event,best,newBest,angle,wheel,carX,carY,horizon,pan,bank,items,debug;
#ifndef VERGE_TOP
#define VERGE_TOP 0
#endif
#ifdef DUSK_CREST
static int crestAim;
#endif
static int visualX[161-VERGE_TOP] __attribute__((section(".data.camX")));
#ifdef DUSK_LAYOUT
// Each sample is an unmodified signed Lens.scale.
static i16 visualScale[161-VERGE_TOP] __attribute__((section(".data.camScale")));
#else
static i16 visualScale[161] __attribute__((section(".data.camScale")));
#endif
#ifndef DUSK_RIDGE
static short scanMeter[160];
#if defined(TOUR21) && !defined(DUSK_VERGE) && !defined(DUSK_BEAM) && !defined(DUSK_LAYOUT)
#define R22_PROJECT_RAILS
// Keep the projected Q8 shoulder positions in EWRAM. Both rail heights
// read the same road sample, which project() already has in registers.
// The horizon is >=64. Only rows initialized below it in this frame
// are read, so these arrays require no startup clear.
static int verge[2][96] __attribute__((section(".scratch")));
#if defined(P23_RAILS) && defined(__arm__) && !defined(__thumb__) && !defined(DUSK_VISTA) && !defined(DUSK_NATIVE) && !defined(DUSK_CROWN) && !defined(DUSK_CREST) && !defined(DUSK_SCENE)
#define FAST_RAIL33 1
static unsigned railBits33;
static const u8 railPattern23[256][16];
// One occupancy bit and three material bits per side. Only the current
// visible road rows are read. The union of all occupied sides skips
// scanning an entire shoulder when its rail is absent.
// P16. The road raster begins at y >= 64. Reuse 24 unused sky
// rows of its 32-bit centre array for the 96 per-row rail flags.
_Static_assert(VERGE_TOP==0 && 24*sizeof(int)==96,"IWRAM sky prefix");
#define railSides ((u8 *)(void *)visualX)
#else
static u8 railSides[96] __attribute__((section(".scratch")));
#endif
#endif
#endif
static int activeArt,oldAngle,oldLock,dirty,key,prev,shown=-1;
#ifdef DUSK_AUDIO
#include "../garage/wheels25/spin.h"
#include "../spin44/rear.h"
#endif
static int dialTicks;
static int updateCycles,copyCycles,period,miss,endLine;
static void dma(const void *src,volatile void *dst,int n){
    volatile u32 *d=(volatile u32*)0x040000d4;
    d[0]=(u32)src;d[1]=(u32)dst;d[2]=0x84000000u|(n>>2);
    __asm__ volatile("nop\n nop\n nop":::"memory");
}
#ifdef DUSK_CROWN
#ifdef DUSK_SKY
#include "../title_v3/sky.h"
#else
#include "../title_v3/crown.h"
#endif
#elif defined(DUSK_WORLD)
#include "../title_v3/akina_sky.h"
#else
#include "sky5.h"
#define SKY_TOP 0
#define SKY_ROWS 64
#endif
static inline void videoBlank(void){while(LINE>=160){}while(LINE<160){}}
#ifdef DUSK_AUDIO
static void blank(void){videoBlank();audioPump(1);}
#else
#define blank videoBlank
#endif
#ifndef DUSK_PROFILES
// Two byte-wide SRAM slots. Publish the marker last so an interrupted
// write cannot invalidate the last completed personal best.
static int slot;
static unsigned check(unsigned time){
    return (time^0x864b52c1u)*0x149b2d1fu;
}
static unsigned getWord(volatile u8 *p){
    unsigned v=0;
    for(int i=0;i<4;i++)v|=(unsigned)p[i]<<(i*8);
    return v;
}
static void saveWord(volatile u8 *p,unsigned n){
    for(int i=0;i<4;i++)p[i]=(u8)(n>>(8*i));
}
static void load(void){
    for(int i=0;i<2;i++){
        volatile u8 *p=(volatile u8*)(0x0e000000u+i*16);
        unsigned n=getWord(p+4);
        if(getWord(p)==0x354b5244u && n>=9400 && n<357900 && getWord(p+8)==check(n)
                && (!best || n<(unsigned)best)){best=n;slot=i;}
    }
}
#endif
static void keep(int time){
    best=time;newBest=1;
#ifndef DUSK_PROFILES
    slot^=1;
    volatile u8 *p=(volatile u8*)(0x0e000000u+slot*16);
    saveWord(p,0);saveWord(p+4,time);saveWord(p+8,check(time));saveWord(p,0x354b5244u);
#endif
}
#ifdef DUSK_AUDIO
#include "../lamp34/lamp.h"
#else
// Each car layer is a list of opaque horizontal spans. Composite in fast RAM.
static FAST void layer(const u32 *src,int n){
    for(int i=0;i<n;i++)for(;;){
        unsigned h=*src++;
        if(!h)break;
        u8 *dst=(u8*)0x03000000+(h&16383);
        unsigned len=h>>16;
        for(;len>=4;len-=4){
            unsigned bits=*src++;
            dst[0]=bits;dst[1]=bits>>8;dst[2]=bits>>16;dst[3]=bits>>24;dst+=4;
        }
        if(len){
            unsigned bits=*src++;
            dst[0]=bits;
            if(len>1)dst[1]=bits>>8;
            if(len>2)dst[2]=bits>>16;
        }
    }
}
#endif
#ifdef ORIGINAL_CAMERA39
#include "../ride42/ride.h"
#include "../player32/driver_plate.h"
#include "../corner43/tire.h"
#endif
#ifdef PLAYER_SPLIT32
#include "../player32/player.h"
#elif defined(P23_PLAYER)
#include "../pack23/player.h"
#else
// Each halfword draws four words. Keep the two sequential bursts together.
// The decoder writes only the car canvas. DMA3 remains available for WIN0H.
static FAST void bodySpans20(const u16 *src,const u32 *tiles){
    for(;;){
        u32 *dst=(u32*)(0x03000000u+src[0]);
        unsigned n=src[1];src+=2;
        if(!n)return;
        __asm__ volatile(
            "1:\n\tldrh r12,[%0],#2\n\t"
            "add r12,%3,r12,lsl #4\n\t"
            "ldmia r12,{r4-r7}\n\t"
            "stmia %1!,{r4-r7}\n\t"
            "subs %2,%2,#1\n\tbne 1b"
            : "+&r"(src), "+&r"(dst), "+&r"(n) : "r"(tiles)
            : "r4","r5","r6","r7","r12","cc","memory");
    }
}
#endif
#if defined(DUSK_LAYOUT) || defined(SUMMIT_TILES)
static __attribute__((noinline)) void prepareCar(void){
#else
static FAST void prepareCar(void){
#endif
    // Bake the light state into the dirty key for all player bodies.
    int lights=2*night+(state==RUN && (autoBrake || (key&B)));
    int lockKey=wheel+32*lights;
#ifdef DUSK_AUDIO
    unsigned pose=clamp(angle,166,218)-166;
    SpinPair25 spin={0};
    unsigned phase=state!=MENU?
        choose44(drivingModel20,pose,wheel,&spin):0;
    int sameBody=angle==oldAngle && !((oldLock-lockKey)&255);
    unsigned prior=sameBody?(unsigned)(oldLock-lockKey)>>8:0;
    lockKey+=(int)(phase<<8);
#endif
    dirty=angle!=oldAngle||lockKey!=oldLock;
#ifdef ORIGINAL_CAMERA39
    const u8 *g43=layout43(drivingModel20,pose);
    unsigned before43=sameBody?rim43.code:0;
    unsigned after43=travel43(g43,before43);
    int moved43=before43!=after43;
    int moved42=plan42(drivingModel20,pose,sameBody,dirty||moved43);
    if(!dirty&&!moved43){dirty=moved42;return;}
    dirty=1;
    if(before43)moveRims43(g43,before43,1);
    rim43.code=after43;
#else
    if(!dirty)return;
#endif
    oldAngle=angle;oldLock=lockKey;
#ifdef DUSK_AUDIO
    if(sameBody){
        apply44(drivingModel20,(u8*)0x03000000u,spin,phase,prior);
#ifdef ORIGINAL_CAMERA39
        if(after43)moveRims43(g43,after43,0);
        finish42();
#endif
        return;
    }
    // During visible lines DMA3 owns WIN0H. Clear the car canvas
    // from the CPU, in blocks of 4 x 8 words.
    u32 *dst=(u32*)0x03000000;
#if defined(DUSK_VISTA) || defined(SUMMIT_TILES)
    unsigned blocks=20;
#else
    unsigned blocks=32;
#endif
    __asm__ volatile(
        "mov r0,#0\n\tmov r1,#0\n\tmov r2,#0\n\tmov r3,#0\n\t"
        "mov r4,#0\n\tmov r5,#0\n\tmov r6,#0\n\tmov r12,#0\n"
        "1:\n\t"
        ".rept 16\n\tstmia %0!,{r0-r6,r12}\n\t.endr\n\t"
        "subs %1,%1,#1\n\tbne 1b"
        : "+r"(dst), "+r"(blocks)
        :
        : "r0","r1","r2","r3","r4","r5","r6","r12","cc","memory");
    unsigned id=playerPose20[drivingModel20][pose];
    bodySpans20(playerArt20+id,playerWords20+playerBank20[drivingModel20]);
    applyBody34(drivingModel20, pose, wheel, lights, (u8 *)0x03000000u);
#ifdef ORIGINAL_CAMERA39
    drawDriverPlate(drivingModel20,pose);
#endif
    if(phase)apply44(drivingModel20,(u8*)0x03000000u,spin,phase,0);
#ifdef ORIGINAL_CAMERA39
    if(after43)moveRims43(g43,after43,0);
    finish42();
#endif
#else
    volatile u32 *d=(volatile u32*)0x040000d4;
    static u32 zero __attribute__((section(".data.fastClear")))=0;
    d[0]=(u32)&zero;d[1]=0x03000000;d[2]=0x85001000;
    __asm__ volatile("nop\n nop\n nop":::"memory");
    layer(stacks+(offsets[angle]>>2),17);
    if(wheel){
        int idx=angle*16+wheel+8-(wheel>0);
        layer(patches+(patchOffsets[idx]>>2),1);
    }
#endif
}
// Swizzle quadrants to the GBA OBJ tile order. Run only in VBlank.
static __attribute__((noinline)) void uploadCar(void){
#if defined(DUSK_VISTA) || defined(SUMMIT_TILES)
    dma((const void*)0x03000000,VR(0x10000),10240);
#elif defined(DUSK_AUDIO)
    dma((const void*)0x03000000,VR(0x10000),16384);
#else
    volatile u32 *out=(volatile u32*)0x06010000;
    for(int q=0;q<4;q++){
        u32 *src=(u32*)0x03000000+(q&1)*16+(q>>1)*2048;
        for(int y=0;y<8;y++){
            for(int x=0;x<8;x++){
                #pragma clang loop unroll(full)
                for(int r=0;r<8;r++){
                    out[2*r]=src[32*r];out[2*r+1]=src[32*r+1];
                }
                src+=2;out+=16;
            }
            src+=240;
        }
    }
#endif
}
static int interpolate(int a,int b,int frac){return a+(((b-a)*frac+2048)>>12);}
static int curveAtS30(int s){
    const Route *here=route+(s>>12);
    return interpolate(here[0].curve,here[1].curve,s&4095);
}
static int curveAt(void){return curveAtS30(car.s);}
// Focal length and distance are varied together in the chase view.
// The road, reflectors and trees share the same pass so the anchors agree.
static int frontView,shake,invSky,mapCam,mapLateral;
// Panorama has one fixed vertical focal length per lens. Only the road
// and the rock/bank cuts follow the local grade. Never sample beam rows.
static inline int skyBase(void){ return frontView?84:80; }
// Keep the angular panorama fixed. Spread the final texels over the
// low shoulder instead of extending its last row as vertical stripes.
#include "optics.h"
static u8 skyLines33[2],hillBankDrop[2];
static const u8 *hillSkyRows;
static int hillDrop;
static void prepareLamp27(void);
static void skyPrepare(void){
    skyLines33[0]=skyLines33[1]=0;
    prepareLamp27();
    hillSkyRows=skyLookup[frontView][0];
}
static void switchLensT2(void){
    frontView^=1;
    // Leave the visible angular ring intact until its replacement is complete.
    pending=0;
    freshLensT2=1;
    skyPrepare();
}
static inline int mix(int a,int b){(void)b;return a;}
#ifndef HILL_RIVAL
#define HILL_RIVAL 72
#endif
#ifndef HILL_LATE
#define HILL_LATE (courseId>=16?65:80) // scanline after which the panorama waits one frame
#endif
enum { HILL_UP=20, HILL_ROWS=96, HILL_NEAR=48, HILL_STEPS=24, HILL_DROP=18 };
static i16 hillRow[HILL_UP+HILL_ROWS+8]; // Q8 flat row, by display line+HILL_UP
static int hillTop,hillSink;
static int hillPitch1(void);
#include "lamps.h"
#if defined(DUSK_LAYOUT) && !defined(DUSK_CROWN)
static int layoutAim;
#endif
// One adjacent pair of 4 m road samples. Never decode a block per scanline.
#ifdef P23_BENDS
extern const u16 bendDict[][4];
extern const u32 bendWord23[];
#else
extern const u32 bendDict[][4];
#endif
static u32 bendCache[40] __attribute__((section(".scratch")));
static const u16 *lastBend;
static __attribute__((noinline)) void unpackBend(const u16 *key){
    lastBend=key;
    for(int i=0;i<10;i++){
#ifdef P23_BENDS
        const u16 *p=bendDict[key[i]];
        for(int j=0;j<4;j++)bendCache[4*i+j]=bendWord23[p[j]];
#else
        const u32 *p=bendDict[key[i]];
        for(int j=0;j<4;j++)bendCache[4*i+j]=p[j];
#endif
    }
}
#if defined(R22_PROJECT_RAILS) && !defined(DUSK_CROWN) && !defined(DUSK_CREST)
#define R23_TOUR_LENS
#endif
#if defined(ROAD43)
#include "../qa69/step.h"
#endif
#if defined(R23_TOUR_LENS) && defined(__arm__) && !defined(__thumb__) && !defined(DUSK_VISTA) && !defined(DUSK_NATIVE)
#define ARM_RASTER27
// One stack record per frame. The ARM7 loop uses 32-bit fields at offsets
// 0..76. The portable loop below remains the definition of the arithmetic.
typedef struct {
    int limit,position,metres,roadEnd;
    const Edge *widths;
    const u8 *flags;
    int lateral,cam;
    const u8 *bends;
    const i16 *decode;
    int frac,finish;
    const u16 *cues;
    const Cue *markers;
    int *x;
    i16 *z,*meter;
    int *shoulder;
    u8 *sides;
    Scan *rows;
#ifdef FAST_RAIL33
    const u8 *styles;
#endif
#if defined(ROAD43) && defined(FAST_RAIL33)
    int firstFine; // Q6 anchor from y=100 in bumper; unreachable in chase
#endif
} Raster27;
#ifdef FAST_RAIL33
#ifdef ROAD43
#define RASTER_BYTES33 88
#else
#define RASTER_BYTES33 84
#endif
#else
#define RASTER_BYTES33 80
#endif
#ifdef ROAD43
_Static_assert(sizeof(Raster27)==RASTER_BYTES33 && sizeof(Lens)==8 && sizeof(Edge)==4 && sizeof(Cue)==8 && sizeof(Scan)==16,"raster record layout");
#elif defined(P28_EDGES)
_Static_assert(sizeof(Raster27)==RASTER_BYTES33 && sizeof(Lens)==8 && sizeof(Edge)==6 && sizeof(Cue)==8 && sizeof(Scan)==16,"raster record layout");
#else
_Static_assert(sizeof(Raster27)==RASTER_BYTES33 && sizeof(Lens)==8 && sizeof(Edge)==10 && sizeof(Cue)==8 && sizeof(Scan)==16,"raster record layout");
#endif
// r0 holds this record, r1 reads the selected lens in 24-byte steps,
// r2 is the horizon-relative row and r3 caches the last clamped station.
// Scratch at sp+0..16 holds left, right, difference, stretch and rail bits.
// sp+20..24 holds the last cue index and paint position. sp+28 is row 39.
static FAST __attribute__((naked)) unsigned raster27(const Raster27 *state,const Lens *it){
    __asm__ volatile(
        "push {r4-r11,lr}\n"
        "sub sp,sp,#36\n"
        "mov r2,#3\n"
        "mvn r3,#0\n"
        "str r3,[sp,#20]\n"
        "mov lr,#0\n"

        // Rows 3..39 decode both bend samples. The remaining rows taper
        // from the rounded row 39 shift, independent of previous output.
        "1:\n"
        "ldm r1,{r4,r5}\n"
        "add r1,r1,#24\n"
        "cmp r2,#40\n"
        "bge 2f\n"
        "add r6,r0,#32\n"
        "ldm r6,{r6-r8}\n"
        "add r6,r6,r2,lsl #1\n"
        "ldrb r9,[r6]\n"
        "ldrb r10,[r6,#80]\n"
        "add r9,r7,r9,lsl #1\n"
        "add r10,r7,r10,lsl #1\n"
        "ldrsh r9,[r9]\n"
        "ldrsh r10,[r10]\n"
        "sub r10,r10,r9\n"
        "mul r8,r10,r8\n"
        "add r8,r8,#2048\n"
        "add r6,r9,r8,asr #12\n"
        "str r6,[sp,#28]\n"
        "b 3f\n"
        "2:\n"
        "ldr r6,[sp,#28]\n"
        "rsb r7,r2,#95\n"
        "mul r6,r7,r6\n"
        "mov r6,r6,asr #6\n"

        // Unpack signed lens fields. Keep the lateral shift and camera fade
        // separate so their original fixed-point rounding is unchanged.
        "3:\n"
        "mov r7,r4,asr #16\n"
        "mov r4,r4,lsl #16\n"
        "mov r4,r4,asr #16\n"
        "mov r8,r5,asr #16\n"
        "mov r5,r5,lsl #16\n"
        "mov r5,r5,asr #16\n"
        "add r9,r0,#24\n"
        "ldm r9,{r9,r10}\n"
        "mul r9,r5,r9\n"
        "mul r10,r8,r10\n"
        "rsb r6,r10,r6,lsl #4\n"
        "add r6,r6,#30720\n"
        "sub r6,r6,r9,asr #12\n"

        // Same camera tilt for the optical centre, edge coordinates,
        // reciprocal BG2 step and physical sprite scale. First two words
        // of hillLift hold pivot row and Q20 pitch coefficient.
        "ldr r10,=hillLift\n"
        "ldr r9,[r10]\n"
        "and r8,r9,#255\n"
        "mov r11,#0\n"
        "cmp r2,r8\n"
        "bge 71f\n"
        "add r10,r10,r2,lsl #1\n"
        "ldrsh r10,[r10]\n"
        "sub r8,r2,r8\n"
        "rsb r10,r10,r8,lsl #4\n"
        "mov r9,r9,asr #16\n"
        "mul r8,r9,r10\n"
        "mov r8,r8,asr #10\n"  // w-1 in Q14
        "mul r10,r8,r5\n"
        "add r5,r5,r10,asr #14\n"
        "sub r9,r6,#30720\n"
        "mul r10,r8,r9\n"
        "add r6,r6,r10,asr #14\n"
        "mul r10,r8,r8\n"
        "sub r11,r8,r10,asr #14\n"
        "mul r10,r11,r4\n"
        "add r10,r10,#8192\n"
        "sub r4,r4,r10,asr #14\n"
        "71:\n"
        "str r11,[sp,#32]\n"
        // The route station repeats across most near rows. Read the Edge
        // and packed rail flags from Game Pak ROM only when it changes.
        "add r8,r0,#8\n"
        "ldm r8,{r8,r9}\n"
        "mov r10,#102\n"
        "mla r10,r7,r10,r8\n"
        "movs r10,r10,asr #12\n"
        "movmi r10,#0\n"
        "cmp r10,r9\n"
        "movgt r10,r9\n"
        "cmp r3,r10\n"
        "beq 4f\n"
        "mov r3,r10\n"
        "add r8,r0,#16\n"
        "ldm r8,{r8,r9}\n"
#ifdef ROAD43
        "mov r10,r3,lsl #1\n"
#elif defined(P28_EDGES)
        "add r10,r3,r3,lsl #1\n"
#else
        "add r10,r3,r3,lsl #2\n"
#endif
        "add r8,r8,r10,lsl #1\n"
        "ldrb r12,[r9,r3,lsr #2]\n"
        "and r10,r3,#3\n"
        "mov r10,r10,lsl #1\n"
        "mov r12,r12,lsr r10\n"
#ifdef FAST_RAIL33
        // Compute the two material nibbles once per changed station.
        "and r12,r12,#3\n"
        "orr lr,lr,r12\n"
        "mov r10,r3,lsr #7\n"
        "ldr r9,[r0,#80]\n"
        "add r9,r9,r10,lsl #4\n"
        "and r10,r3,#15\n"
        "ldrb r10,[r9,r10]\n"
        "tst r12,#1\n"
        "orrne r10,r10,#8\n"
        "tst r12,#2\n"
        "orrne r10,r10,#128\n"
        "mov r12,r10\n"
#endif
#ifdef ROAD43
        // The width sum indexes the exact reciprocal used by tour.py.
        "ldr r9,[r8]\n"
        "mov r8,r9,lsl #16\n"
        "mov r8,r8,lsr #16\n"
        "mov r9,r9,lsr #16\n"
        "add r10,r8,r9\n"
        "ldr r11,=scale43-40952\n"
        "add r11,r11,r10,lsl #1\n"
        "ldrh r11,[r11]\n"
#else
        "ldrsh r11,[r8,#4]\n"
        "ldrsh r9,[r8,#2]\n"
        "ldrsh r8,[r8]\n"
#endif
        "sub r10,r9,r8\n"
        "stm sp,{r8-r12}\n"

        // Write the uncorrected optical ray and both Q8 shoulders.
        // Apply asymmetric width correction only to the asphalt centre.
        "4:\n"
        "add r8,r0,#56\n"
        "ldm r8,{r8-r10}\n"
        "str r6,[r8,r2,lsl #2]\n"
        "mov r8,r2,lsl #1\n"
        "strh r5,[r9,r8]\n"
        "strh r3,[r10,r8]\n"
        "ldm sp,{r8-r12}\n"
        "mul r8,r5,r8\n"
        "mul r9,r5,r9\n"
        "mul r10,r5,r10\n"
#if defined(ROAD43) && defined(FAST_RAIL33)
        "mul r4,r11,r4\n" // retain the width reciprocal in r11
#else
        "mul r11,r4,r11\n"
#endif
        "sub r8,r6,r8,asr #12\n"
        "add r9,r6,r9,asr #12\n"
        "add r6,r6,r10,asr #13\n"
#if defined(ROAD43) && defined(FAST_RAIL33)
        "add r4,r4,#8192\n"
        "mov r4,r4,asr #14\n"
        "ldr r5,[r0,#84]\n"
        "cmp r2,r5\n"
        "blt 7f\n"
        // Keep hardware PA, compute the source coordinate under screen
        // x=120 with 6 extra bits, then back up 120 integer PA steps.
        "ldr r5,=fineStep69\n"
        "add r5,r5,r2,lsl #1\n"
        "ldrh r5,[r5]\n"
        "ldr r10,[sp,#32]\n"
        "mul r10,r5,r10\n"
        "add r10,r10,#8192\n"
        "sub r5,r5,r10,asr #14\n"
        "mul r10,r5,r11\n"
        "add r10,r10,#8192\n"
        "mov r10,r10,asr #14\n"
        "rsb r6,r6,#30720\n"
        "smull r5,r11,r6,r10\n"
        "mov r5,r5,lsr #14\n"
        "orr r5,r5,r11,lsl #18\n"
        "add r5,r5,#131072\n"
        "sub r5,r5,r4,lsl #7\n"
        "add r5,r5,r4,lsl #3\n"
        "b 8f\n"
        "7:\n"
#else
        "add r11,r11,#8192\n"
        "mov r4,r11,asr #14\n"
#endif
        "mul r6,r4,r6\n"
        "mov r5,#131072\n"
        "sub r5,r5,r6,asr #8\n"
        "8:\n"
        "add r10,r0,#68\n"
        "ldm r10,{r10,r11}\n"
        "add r10,r10,r2,lsl #2\n"
        "str r8,[r10]\n"
        "str r9,[r10,#384]\n"
        "strb r12,[r11,r2]\n"

        // Select the finish strip before consulting the route paint cue.
        // The row is stored in Q8. LSL 23 then LSR 15 selects its low 9 bits.
        "ldr r6,[r0,#4]\n"
        "ldr r8,[r0,#44]\n"
        "add r7,r7,r6\n"
        "mov r7,r7,asr #2\n"
        "sub r8,r8,r7\n"
        "add r6,r8,#264\n"
        "mov r6,r6,lsl #23\n"
        "mov r6,r6,lsr #15\n"
        "add r8,r8,#100\n"
        "cmp r8,#200\n"
        "orrls r6,r6,#131072\n"
        "bls 6f\n"
        "cmp r7,#0\n"
        "blt 6f\n"
        "mov r9,#820\n"
        "orr r9,r9,#12288\n"
        "mul r8,r7,r9\n"
        "mov r8,r8,lsr #17\n"
        "add r9,sp,#20\n"
        "ldm r9,{r9,r10}\n"
        "cmp r8,r9\n"
        "beq 5f\n"
        "add r9,r0,#48\n"
        "ldm r9,{r9,r10}\n"
        "mov r11,r8,lsl #1\n"
        "ldrh r9,[r9,r11]\n"
        "add r10,r10,r9,lsl #3\n"
        "ldrsh r10,[r10,#6]\n"
        "add r10,r10,r10,lsl #2\n"
        "mov r10,r10,lsl #1\n"
        "str r8,[sp,#20]\n"
        "str r10,[sp,#24]\n"
        "5:\n"
        "cmp r10,#0\n"
        "beq 6f\n"
        "sub r10,r10,r7\n"
        "cmp r10,#128\n"
        "addlo r10,r10,#512\n"
        "movlo r6,r10,lsl #8\n"

        // Leave the zero PC word intact in both scan banks.
        "6:\n"
        "ldr r8,[r0,#76]\n"
        "add r8,r8,r2,lsl #4\n"
        "str r4,[r8]\n"
        "str r5,[r8,#8]\n"
        "str r6,[r8,#12]\n"
        "ldr r9,[r0]\n"
        "add r2,r2,#1\n"
        "cmp r2,r9\n"
        "blt 1b\n"
        "mov r0,lr\n"
        "add sp,sp,#36\n"
        "pop {r4-r11,lr}\n"
        "bx lr\n"
        ".ltorg\n"
    );
}
#endif
static int held46;
#include "../hill1/hill.h"
static FAST void project(void){
    int m=car.s>>12,f=car.s&4095;
    const Route *here=route+m;
#ifndef DUSK_WORLD
    const Route *next=here+1;
#endif
    if(state==COUNT || state==RUN){

        if(state==COUNT){shake=0;}
        else{

            int dive=(key&B)?-2:(car.wall?-1:0);
            shake=follow(shake,dive*64+hillNod1,19);
        }
    }
    // Integrate camera heading in world coordinates before converting to
    // the road frame. Keep the turn in view as the wheel passes centre.
    int body=car.body;
    if(state==COUNT || frontView)lookYaw=car.path;
    else if(state==RUN){
        int tangent=mul(here->curve*car.v,727,24);
        lookYaw-=tangent;
        int response=mag(car.rack)<256 && mag(car.slip)<512?37:17;
        lookYaw+=q8round((car.path-lookYaw)*response);
        lookYaw=clamp(lookYaw,car.path-4096,car.path+4096);
    }
    swing=clamp(body-lookYaw,-9472,9472);
    int cam=frontView?((car.path*3+car.slip)>>9):((lookYaw*570)>>16);
    cam+=here->curve*(frontView?21:11)>>8;
    // Feed the 1m cross-section to the Native chase response at sub-row
    // precision. Reset when switching views, starting, or recovering a car.
    // The road LUT continues to own the projected pitch and the sprite feet.
    static int slope43,station43;
    int near43=here->horizon,far43=route[m+(m<ROAD_END)].horizon;
    int target43=near43*4096+(far43-near43)*f;
    if(frontView||state==COUNT||mag(car.s-station43)>40960||!slope43)
        slope43=target43;
    else if(state==RUN){
        slope43+=((target43-slope43)*2)/31;
        slope43=clamp(slope43,target43-6144,target43+6144);
    }
    station43=car.s;
    int row43a=clamp((slope43+2048)>>12,50,59);
    horizon=frontView?clamp(81+(near43-51)/3+shake/64,75,86):clamp(row43a+23+shake/64-hillPitch1(),64,82);
#ifdef DUSK_WORLD
    pan=akinaSkyCamera(m,f,cam,frontView);
#else
    pan=(interpolate(here->angle,next->angle,f)>>4)+cam/2;
#endif
#ifdef ORIGINAL_CAMERA39
    carX=120;
#else
    carX=120+((car.x*3)>>12);
#endif
    // Keep the optical axis of every car ray on the road horizon.

    carY=horizon+40;
    bank^=1;
    Scan *row=scan[bank];
    // Rows below index 64 are sky in both cameras and remain zero in BSS.
    int y=64;
    for(;y<horizon+4;y++){
        // BG2PC is always zero. Both scan banks are zeroed on boot.
        row[y].pa=row[y].x=row[y].y=0;
#ifndef DUSK_LAYOUT
        visualX[(y)-VERGE_TOP]=120;visualScale[(y)-VERGE_TOP]=0;
#endif
    }
#ifdef DUSK_LAYOUT
    // Keep three virtual rows for distant surfaces, without overwriting sky.
    y=horizon+1;
#endif
    const u16 *keyB=(const u16*)sweep+(m>>2)*5;
    if(keyB!=lastBend)unpackBend(keyB);
    int tex=(car.s*40)>>12;
#ifdef DUSK_CREST
    crestAim=frontView?cam:(cam*242>>8);
#endif
    int lateral=frontView?car.x:(car.x*222)>>8;
#if defined(DUSK_LAYOUT) && !defined(DUSK_CROWN)
    layoutAim=cam;
#endif
#ifdef R23_TOUR_LENS
    const u8 *bend=(const u8*)bendCache+(frontView!=0);
    const i16 *decode=(const i16*)world_decode;
    int sf=(car.s>>2)&4095;
#endif
#ifdef ARM_RASTER27
    int h=horizon+1;
    hillApply(0);
    Raster27 data={
        160-h,tex+2,car.s+2048,ROAD_END,edges,ACTIVE.rails,lateral,cam,bend,decode,
        sf,endAt*10,turnIds,cueDict,visualX+h,visualScale+h,scanMeter+h,
        verge[0]+(h-64),railSides+(h-64),row+h,
#ifdef FAST_RAIL33
        railPattern23[0],
#ifdef ROAD43
        frontView ? 100-h : 160,
#endif
#endif
    };
#ifdef FAST_RAIL33
    railBits33=raster27(&data,lens[3]+(frontView?2:0));
#else
    raster27(&data,lens[3]+(frontView?2:0));
#endif
#else
#ifdef R23_TOUR_LENS
    int nearShift=0;
#endif
    for(;y<160;y++){
        int r=y-horizon-1;
#ifdef R23_TOUR_LENS
        // Each camera uses one lens for all rows. The R22 chase mix
        // returns its first argument. Read each aligned pair once.
        const Lens *l=lens[r]+(frontView?2:0);
        u32 words[2];
        __builtin_memcpy(words,__builtin_assume_aligned(l,4),8);
        int pa=(i16)words[0],d=(int)words[0]>>16;
        int sc=(i16)words[1],fade=(int)words[1]>>16;
        // The near strip tapers the same row 39 offset to zero. Keep
        // the rounded interpolation result, not the previous tapered row.
        int shift;
        if(r<40){
            const u8 *cur=bend+2*r;
            nearShift=interpolate(decode[*cur],decode[cur[80]],sf);
            shift=nearShift;
        }else shift=nearShift*(95-r)>>6;
#else
        const Lens *l=lens[r];
#if defined(DUSK_CREST) && !defined(WORLD_AUDIT)
        const i16 *cur=sweep[m*96+r],*nxt=sweep[(m+1)*96+r];
#else
        const u8 *cur=(const u8*)bendCache+(r<40?r:39)*2,*nxt=cur+80;
        const i16 *decode=(const i16*)world_decode;
        int sf=(car.s>>2)&4095;
#endif
        int sc,pa,d,fade,shift;
        if(frontView){
#if defined(DUSK_CROWN) && !defined(WORLD_AUDIT)
            l+=1;
#else
            l+=2;
#endif
            sc=l->scale;pa=l->step;d=l->tex;fade=l->fade;
#if defined(DUSK_LAYOUT) && !defined(WORLD_AUDIT)
            shift=interpolate(cur[1],nxt[1],f);
#else
            shift=interpolate(decode[cur[1]],decode[nxt[1]],sf);
#endif
        }else{
            sc=mix(l[0].scale,l[1].scale);
            pa=mix(l[0].step,l[1].step);
            d=mix(l[0].tex,l[1].tex);
            fade=mix(l[0].fade,l[1].fade);
            shift=interpolate(decode[cur[0]],decode[nxt[0]],sf);
        }
        if(r>=40)shift=shift*(horizon+96-y)>>6;
#endif
        int center=(120<<8)+shift*16-((lateral*sc)>>12)-fade*cam;
        int station=clamp((car.s+d*102+2048)>>12,0,ROAD_END);
        const Edge *e=edges+station;
        scanMeter[(y)-VERGE_TOP]=station;
        visualX[(y)-VERGE_TOP]=center;visualScale[(y)-VERGE_TOP]=sc;
#ifdef R22_PROJECT_RAILS
        verge[0][y-64]=center-((e->l*sc)>>12);
        verge[1][y-64]=center+((e->r*sc)>>12);
        railSides[y-64]=ACTIVE.rails[station>>2]>>((station&3)*2);
#elif defined(DUSK_RIDGE)
        // Preserve Q8 edge rounding and share these samples with the two
        // rail heights and the terrain rasterizer.
        verge[0][y-VERGE_TOP]=center-((e->l*sc)>>12);
        verge[1][y-VERGE_TOP]=center+((e->r*sc)>>12);
#endif
#ifdef DUSK_NATIVE
#ifdef DUSK_LAYOUT
        if(r<3)continue;
#endif
        // The original strip is centred on the driving path. Its two road
        // edges already include the local left/right widths in the atlas.
        int world=(tex+d+2)>>2;
        unsigned strip=nativeRows[(world>>3)+16];
        int origin=65536+((strip&128)<<10);
        int extent=center>(120<<8)?center>>8:240-(center>>8);
        if(extent*pa>=376*256){
            strip=124+((world>>3)&3);
            origin=131072;
        }
        int t=((strip&127)<<3) | (7-(world&7));
#else
        center+=((e->r-e->l)*sc)>>13;
#ifdef ROAD43
        pa=(pa*scale43[e->l+e->r-20476]+8192)>>14;
#else
        pa=(pa*e->stretch+8192)>>14;
#endif
        int world=(tex+d+2)>>2;
        int t=(endAt*10+264-world)&511;
        if(world>=endAt*10-100 && world<=endAt*10+100)t+=512;
        else if(world>=0){
            int sign=CUE_AT((world*13108)>>17).paint;
            if(sign && (unsigned)(sign*10-world)<128u)t=512+sign*10-world;
#ifdef DUSK_VISTA
            else t=vistaRoadRow(world,t);
#endif
        }
#endif
        row[y].pa=pa;
#ifdef DUSK_NATIVE
        row[y].x=origin-((center*pa)>>8);
#else
#ifdef ROAD43
        if(frontView && y>=100){
            int fine=(fineStep69[r]*scale43[e->l+e->r-20476]+8192)>>14;
            row[y].x=131072-120*pa+(int)(((long long)(30720-center)*fine)>>14);
        }else
#endif
        row[y].x=131072-((center*pa)>>8);
#endif
        row[y].y=t<<8;
    }
#endif
    hillApply(row+h);
    mapCam=cam;mapLateral=lateral;
    invSky=frontView?65536/84:65536/80;
}
#include "bank.h"
#include "../wall62/draw.h"
// About 120 cycles of its own per frame, so it does not need IWRAM.
static __attribute__((noinline)) void finishMap(int link,int initial,int entering){
    int cam=mapCam,lateral=mapLateral;
    // The time left to finish a panorama depends on the outgoing frame's
    // upload, the audio queue, both body decoders and this frame's weather.
    // During a burst of work keep the last complete image. Never discard
    // partially rendered columns or change the angle sampled by that job.
    int line=LINE;
    int limit=link==3 ? 83 : link==2 ? 78 : link ? 77 : (timedMode==2 && courseId<16 ? 89 : courseId>=16 ? 69 : night ? 70 : 76);
    // After a full two-body upload leave the current panorama job
    // intact. Continue its first unfinished column on the next refresh.
    static int lent9;
    // Preserve the existing single-device cadence.
    // During a linked countdown the cars and view are stationary.
    // Keep a complete ring in VRAM while the existing sample cache fills.
    // Rebuild immediately on a lens change or any change of bearing.
    if((link==1||link==2) && pending==0 && !freshLensT2 &&
       (state==COUNT || (state==RUN && car.frames<=1)) && pan==activePan){
        ready=0;
        if(night)headlamps(cam,lateral);
        else scrollSky33(160);
        return;
    }
    if((link==1 || link==2) && night && (0x33u>>courseId&1) && limit>66)limit=66;
    int guard9=(!frontView && !lent9 && (link==1||link==2) &&
            pending>=0 && line<160 && ((link==2 && line>=58 && copyCycles>=290) ||
            (dirty && (line>=71 || (line>=60 && copyCycles>=300)))));
    lent9=guard9;
    // A re-entering opponent needs the bumper source and lens table
    // decoded together. Preserve all background work until the next tick.
    // A large upload may immediately precede a lens change. Keep the
    // complete ring for this tick and resume at column zero with the
    // new lens. The moving road and cars never wait on the ring.
    if((pending==2 && (link==3||!link) && line>=(night?67:82) && line<160) ||
       (frontView && (link==1||link==2) && pending==0 &&
          ((ready && wireLive62 && !freshLensT2) ||
           (freshLensT2 && copyCycles>=500 && state==RUN))) ||
       (entering && pending>=0 && !freshLensT2) ||
       ((link==1 || link==2) && line>=76 && line<160 && !frontView) || guard9 || (pending>=0 && (link==1 || link==2) && copyCycles>=445 && line>=59 && line<160) ||
       (pending==0 && line>=limit && line<160)){
        ready=0;
        pan=activePan;
    }else if(pending==2){
        if(wireLive62)compose62();
        ready=1; pending=0; pan=activePan=samplePan;
    }else{
        int previous=activePan,stage=pending;
        if(pending<=0){samplePan=pan;project62();}
        terrainMap(car.s,cam,link);
        if(ready){
            // The first link handshake is phase-sensitive. Delay only the
            // opaque edge accent, which does not overlap the wire pixels.
            if(!initial)capWall17();
            if(wireLive62){
                int beam=LINE;
                if(stage>=0 && beam<160 && (((link==3 || (!link && !frontView)) && state==RUN && beam>=(night?56:62)) || ((link==1 || link==2) && beam>=(night?60:68)))){
                    ready=0; pending=2; activePan=previous; pan=activePan;
                }else compose62();
            }
        }
    }
    if(night)headlamps(cam,lateral);
    else scrollSky33(160);
}
static void matrix(int n,int z){
    obj[4*n].d=obj[4*n+3].d=z;
    obj[4*n+1].d=obj[4*n+2].d=0;
}
#include "../compact46/compact.h"
static int splitPlayer46(void);
static void carSprites(void){
#if defined(DUSK_VISTA) || defined(SUMMIT_TILES)
    items=0;
    if(frontView)return;
    if(splitPlayer46()){compactSprites46();return;}
    // The visible band of the 128px frame is rows 32..111 at every
    // heading and wheel position. Preserve its screen-space anchor.
    for(int i=0;i<8;i++){
        Obj *o=obj+items++;
        int y=carY-32+(i<4?(i>>1)*32:64);
        int x=carX-64+(i<4?(i&1)*64:(i-4)*32);
        o->a=(y&255)|0x6000;
        o->b=(x&511)|(i<4?0xc000:0x8000);
        o->c=(i<4?i*64:256+(i-4)*16)|0x400;
    }
#else
    items=4;
    if(frontView && state!=MENU)return;
    int size=64;
    for(int q=0;q<4;q++){
        int x=carX+(q&1)*size-size/2-32;
        int y=carY+(q>>1)*size-size/2-32-(state==MENU?16:0);
        obj[q].a=(y&255)|0x2000|(size==64?0:256);
        obj[q].b=(x&511)|0xc000;
        obj[q].c=(q*128)|0x400;
    }
    matrix(0,341);
    items=4;
#endif
}
#ifdef DUSK_STEADY
#include "../title_v3/steady.h"
#else
#ifdef DUSK_SIGN
static u32 signUsed;
#endif
#ifdef DUSK_PASS
// Matrix 0 and 31 belong to the car and overhead signs. Reuse the two
// banks of 15 only in chase view. Ratios are in sixteenths.
static __attribute__((noinline)) void passCamera(void){
    static int chase;
    if(chase==!frontView)return;
    chase=!frontView;
    static const u8 ratios[]={4,5,6,7,8,9,10,12,14,15,18,20,24,28,32};
    for(int i=1;i<=15;i++){
        int z=chase?4096/ratios[i-1]:8192/(32-i);
        matrix(i,z);matrix(i+15,z);obj[(i+15)*4].d=-z;
    }
}
#endif
#include "../tree58/contact.h"
static FAST void shape(int type,int x,int y,int target,int flip){
#ifdef DUSK_SCENE
    const Shape *s=sceneShapes[type];
#ifdef DUSK_RIDGE
    // Dense foliage at a distance can use the mip at native resolution.
    // This costs one cycle per pixel instead of a full affine rectangle.
    if(type<=2 || type==24 || type>=45){
        if(target>=14 && target<=19)target=16;
        if(target>=28 && target<=38)target=32;
        if(target>=7 && target<=9)target=8;
    }
#endif
#elif defined(SIGN36_BAKED)
    const Shape *s=signShapes[type];
#else
    const Shape *s=shapes[type];
#endif
#ifdef DUSK_PASS
    int wide=0,mat,w,h;
    if(!frontView){
        if(x<=-64||x>=304||items>=116||target<4||y<=0)return;
        // Reserve scanline time for panels behind dense roadside groups.
#ifdef DUSK_SIGN
        if((type==20 || type==21) && target>=14)target=16;
#endif
        if(type==22 && target>16)target=target<=21?16:32;
        if((type==20 || type==21) && target>=7 && target<=10)target=8;
        if(type==3){
            if(target>=7 && target<=9)target=8;
            if(target>=13 && target<=18)target=16;
            if(target>=27 && target<=34)target=32;
        }
        // Never switch a portrait to a square when its height crosses 8.
        while(s->h>8 && s[1].h>=target && !(s->w<s->h && s[1].h==8))++s;
        w=s->w;h=s->h;
        int u=(target*16)>>(h==64?6:h==32?5:h==16?4:3);
        // Quantize to the same ratios that passCamera installs.
        static const u8 slot[]={1,1,1,1,1,2,3,4,5,6,7,8,8,9,9,10,0,
                                11,11,12,12,12,13,13,13,13,14,14,14,14,15,15,15};
        static const u8 ratio[]={16,4,5,6,7,8,9,10,12,14,15,18,20,24,28,32};
        // Wide scenery already spans up to 64 pixels. Doubling its box
        // can starve wall panels on the same scanline.
        int k=(u>16 && (w>h || h==64))?0:slot[u>32?32:u];
        wide=k>10;
        target=(h*ratio[k])>>4;
        int half=(w*ratio[k]+31)>>5;
        if(x<=-half||x>=240+half)return;
        mat=k?k+(flip?15:0):0;
#ifdef DUSK_SIGN
        signUsed|=1u<<mat;
#endif
    }else{
#endif
    if(x<-36||x>275||items>=116||target<4)return;
    while(s[1].h && s[1].h>=target && s[0].h>8)++s;
#ifndef DUSK_PASS
    int w,h,mat;
#endif
    w=s->w;h=s->h;
    target=clamp(target,h>>1,h);
    if(x<=-w/2||x>=240+w/2||y<=0)return;
    // 15 shared scales per orientation. The size ratio is in [1/2,1].
    int k=((h-target)*32)>>(h==64?6:h==32?5:h==16?4:3);
    k=clamp(k,0,15);
#if defined(SUMMIT_TILES) && !defined(DUSK_PASS)
    // Matrices 1..15 and 16..30 shrink around the same centre.
    // A transformed sprite can be completely outside the road view
    // while its full OAM box still consumes cycles. Keep both endpoints.
    if(k){
        int radius=(w*(32-k))>>6;
        if((unsigned)(x+radius)>=(unsigned)(240+2*radius))return;
    }
#endif
    mat=k? k+(flip?15:0):0;
#ifdef DUSK_PASS
    }
#endif
    int a=(w==h?0:w>h?0x4000:0x8000);
    int b;
    if(w==h)b=h==64?3:h==32?2:h==16?1:0;
    else if(w>h)b=w==64?3:w==32?2:0;
    // Tall OBJ size 1 is 8x32, size 2 is 16x32.
    else b=h==64?3:h==32?1+(w==16):0;
    Obj *o=obj+items++;
#ifdef DUSK_PASS
    if(wide){a|=512;w*=2;h*=2;}
#endif
    o->a=(((y-(target+h)/2)&255)|a|(mat?256:0));
    o->b=((x-w/2)&511)|(b<<14)|(mat?mat<<9:(flip?4096:0));
#if defined(DUSK_SCENE) || defined(SIGN36_BAKED)
    o->c=s->attr;
    forest9.busy|=shapeMask10(s);
#else
    o->c=s->attr|((type==0||type==1||type==8)?0xc00:(type>=3&&type<=6)?0x400:0x800);
#endif
}
#ifdef DUSK_SCENE
#ifdef DUSK_SIGN
#include "../title_v3/sign.h"
#endif
#endif
#endif
#ifdef DUSK_SCENE
#include "../title_v3/race_scene.h"
#endif
#ifdef DUSK_VISTA
#include "../title_v3/race_vista.h"
#endif
#ifdef DUSK_RIDGE
#include "../title_v3/race_ridge.h"
#endif
#ifdef DUSK_WORLD
#include "../title_v3/world_project.h"
#else
#ifdef SIGN36_BAKED
#include "../sign36/mast37.h"
#include "../sign63/draw.h"
#endif
#include "../qa70/scale.h"
#include "../qa71/park.h"
#include "../qa68/canopy.h"
#include "shoulder_t1.h"
// The station is the authoritative longitudinal coordinate for every tree.
static FAST __attribute__((minsize)) void place(int type,int meter,int side,int tall,int flip,int rise,int record){
    int gap=meter*4096-car.s;
    if(gap<(frontView?4096:-3*4096)||gap>=80*4096)return;
    int idx=(gap>>10)+12;
    int ra=frontView?depth[idx][2]:mix(depth[idx][0],depth[idx][1]);
    int rb=frontView?depth[idx+1][2]:mix(depth[idx+1][0],depth[idx+1][1]);
    int r=ra+(((rb-ra)*(gap&1023))>>10);
    if(hillEnd>3)r-=256;
#ifdef DUSK_VISTA
    // The terrain renderer starts four rows below the horizon. Let the
    // treetops rise above that row gradually when they first come into view.
    if(r<3*256)return;
#ifdef DUSK_STEADY
    // Distant billboard scale uses camera depth below.
#else
    int reveal=clamp(r-3*256,0,512);
#endif
    if(r<4*256)r=4*256;
#else
    // Let the matching hillside enter a complete two-frame map
    // before a tree reaches the first projected row.
    int tree=type>=TREE_FIRST70;
    if(r<704 && (!tree || gap>=67*4096))return;
    int seed=r<768;
#ifdef SIGN36_BAKED
    if(type==5 || type==6){board63(record,r);return;}
    if(type==30||type==33){mast37(type,meter,side,r);return;}
#endif
    if(seed)r=768;
    // project() stores lens[r] at horizon + 1 + r. Sample the
    // identical row for the root and road; r=3 is already valid.
    int projectR=r;
#endif
    int row=horizon+1+(r>>8);
#ifdef DUSK_GROVE
    // A sign can still cover the screen after its foot has passed row 159.
    // Extend the last road tangent without reading beyond the scanline table.
    int foot=row,frac=r&255;
    if(row>=159){
        if(!frontView || !groundSign(type))return;
        frac+=(row-158)*256;
        row=158;
    }
    int pixels=visualScale[(row)-VERGE_TOP]+(((visualScale[(row+1)-VERGE_TOP]-visualScale[(row)-VERGE_TOP])*frac)>>8);
    int centre=visualX[(row)-VERGE_TOP]+(((visualX[(row+1)-VERGE_TOP]-visualX[(row)-VERGE_TOP])*frac)>>8);
    row=foot;
#else
    if(row>=159)return;
    int pixels=visualScale[(row)-VERGE_TOP]+(((visualScale[(row+1)-VERGE_TOP]-visualScale[(row)-VERGE_TOP])*(projectR&255))>>8);
    int centre=visualX[(row)-VERGE_TOP]+(((visualX[(row+1)-VERGE_TOP]-visualX[(row)-VERGE_TOP])*(projectR&255))>>8);
#endif
#ifdef DUSK_AKINA
    // Signed decimetres from the actual k_df centre, including objects
    // elevated over a driving lane. Shift first to protect the far buildings.
    int x=(centre+(((side*pixels>>4)*205)>>7)+128)>>8;
#else
    const Edge *e=edges+clamp(meter,0,ROAD_END);
    int pos=(side<0?-e->l:e->r)+((side-(side<0?-42:42))*410);
    int x=(centre+((pos*pixels)>>12)+128)>>8;
#endif
#ifdef DUSK_SCENE
    int base=row+1+((r>>7)&1);
    int height=(((tall*pixels>>6)*(frontView?205:182)+4096)>>13);
#ifdef DUSK_RIDGE
    // At a hairpin several far arrows can collapse onto the same marker.
    // Keep the closest one. Never combine opposite directions.
    if(type==3 && height>=4 && height<=9 && (unsigned)(x+4)<248){
        if(flip==ridgeArrowFlip && mag(x-ridgeArrowX)<=2 && mag(base-ridgeArrowBase)<=1)return;
        ridgeArrowX=x;ridgeArrowBase=base;ridgeArrowFlip=flip;
    }
#endif
#ifdef DUSK_VISTA
    if(type==43 || (unsigned)(type-37)<4){
        vistaMast(type,x,base,height,side,flip,pixels);
        return;
    }
#ifdef DUSK_AKINA
    if(type<=2 || type==24 || (unsigned)(type-45)<5 || (unsigned)(type-22)<2){
#else
    if(type<=2 || type==24 || type>=45 || (unsigned)(type-22)<2){
#endif
#ifdef DUSK_STEADY
        if(gap>=20*4096)height=(tall*distantScale[frontView][(gap+512)>>10]+2048)>>12;
#else
        int remain=(80*4096-gap)>>7;
        if(remain<reveal)reveal=remain;
        height=(height*reveal+256)>>9;
#endif
    }
#endif
    if(type==27){sceneBanner(meter,centre,pixels,base,height);return;}
    if(type==25){scenePost(x,base,height);return;}
#ifdef DUSK_SIGN
#ifdef DUSK_STEADY
#ifdef DUSK_GROVE
#ifdef DUSK_AKINA
    if(type==60){signPlace(type,x,base,height,flip);return;}
    if(height>64 && type!=3 && groundSign(type)){
#else
    if(height>64 && (type==5 || type==6 || type==26 || (unsigned)(type-29)<8)){
#endif
#else
    if(!frontView && height>64 && (type==5 || type==6 || type==26 || (unsigned)(type-29)<8)){
#endif
        standingSign(type,x,base,height,flip);return;
    }
#endif
#ifdef DUSK_AKINA
    if(type==3 && height>=10){signPlace(type,x,base,height,flip);return;}
#elif defined(DUSK_GROVE)
    if(type==3 && height>=10){signPlace(x,base,height,flip);return;}
#else
    if(type==3 && !frontView && height>=10){signPlace(x,base,height,flip);return;}
#endif
#endif
    shape(type,x,base,height,flip);
#else
    if(x<-36 || x>275)return;
    int scale=(pixels*(frontView?256:228)+128)>>8;
    int root11=((horizon+1)<<8)+r-((tree && rise>=0)?0:((rise*scale)>>6));
    int foot=(root11+128)>>8;
    int height=(tall*scale*205+262144)>>19;
    if(foot<=0 || foot>=160+32 || height<4)return;
    // BG2 occludes the portion below the visible shoulder. Do not
    // displace the whole tree to put its foot at the horizon.
    if(tree){
        // Keep a distant tree in the last valid projection row. Start
        // small. Bumper reveals over 67..35 m; chase keeps 67..51 m.
        int dist=67*4096-gap;
        int grow=dist>>(frontView?9:8);
        if(grow<256)height=4+(((height-4)*grow+128)>>8);
        // A standing tree keeps its palette. The camera moves the
        // colours in that palette, never the tree's bank selector.
        unsigned zone=((unsigned)(meter+18)*58255u)>>21;
        int ink=tone9[zone];
        // Never raise a below-grade plant above the road. Let BG2 cover
        // the part below it instead of snapping the root to a passing wall.
        if(rise<0 && foot-(height<112?height:112)>=horizon+4)return;
        shoulderT1(type,x,r,height,flip,record,(side>0),rise<0?root11:0,ink);
        return;
    }
    foot-=hillShift(r);
    // OBJ palette 14 is reserved for R70 parked vehicle cards.
    if(!seed && !tree && mag(x-120)>48 && height>8){
        const Shape *s=signShapes[type];
        if((s->attr>>12)==14 && s->w==2*s->h && s->h<=16 && height>s->h){
            parked71(type,x,foot,height,flip,tall,record);
            return;
        }
    }
    if(!seed)shape(type,x,foot,height,flip);
#endif
}
#endif
#include "rail.h"
#include "../rival/battle.h"
#include "../program29/game.h"
#include "../program29/stream.h"
#include "../precision28/gate28.h"
#include "../ghost31/transfer.h"
#include "../ghost31/record.h"
#include "../ghost31/render.h"
#include "flock.h"
#include "snow.h"
#include "rain.h"
#include "../wall60/draw.h"
#include "../hill1/feel.h"
#include "../hill1/steep.h"
static FAST void scenery(void){
#ifdef DUSK_PASS
#ifdef DUSK_SIGN
    signBegin();
#endif
    passCamera();
#endif
    // Near-to-far order also defines the hardware's per-scanline priorities.
#ifdef DUSK_SCENE
    if(!night)sceneDusk();
#ifdef DUSK_RIDGE
    int bucket=car.s>>14;
#ifdef DUSK_WORLD
    ridgeArrowX=512;
    worldDraw(worldDetailIds,worldDetailStart,bucket);
#ifdef DUSK_CREST
    // At every Akina cross section with both a board and a wall the
    // panel is on the road side of the wall. Equal priority uses OAM
    // order, so admit these after traffic signs but before the stone.
#ifdef DUSK_ANCHOR
    sectionCount=sectionSpare=sectionCar=sectionLoan=0;
    if(car.s<88*4096 || car.s>(ROAD_END-165)*4096)
        worldDraw(worldSponsorIds,worldSponsorStart,bucket);
    anchorDraw(bucket);
#else
    worldDraw(worldSponsorIds,worldSponsorStart,bucket);
#endif
#endif
    int foreground=items;
    ridgeBanks();
#if defined(DUSK_NATIVE) && !defined(DUSK_CREST)
    // The start and finish have dense rows of roadside advertising. Spend
    // spare scanline cycles on the nearest boards after terrain, before
    // foliage. Only trees have a treeKey and participate in tree hysteresis.
    worldDraw(worldSponsorIds,worldSponsorStart,bucket);
#endif
    firstTree=items;
#ifdef DUSK_CREST
    crestDraw(bucket);
#else
    worldDraw(worldFoliageIds,worldFoliageStart,bucket);
#endif
// The forest strips in the course mesh already contribute to BG1.
    // Only individually projected roadside trees need OAM here.
#if defined(DUSK_LAYOUT) && !defined(DUSK_FOREST)
    worldDraw(worldForestIds,worldForestStart,bucket);
#endif
    afterTree=items;
#ifdef DUSK_ANCHOR
    anchorHouses(bucket);
#endif
#if defined(DUSK_LAYOUT) && !defined(DUSK_CROWN)
    layoutDistant();
#endif
#else
    int limit=sceneIndex[bucket+22];
    const Scenery *foliage[80];
    int count=0;
    ridgeArrowX=512;
    // Draw road instructions, spectators and structures before vegetation.
    for(int i=sceneIndex[bucket];i<limit;i++){
        const Scenery *s=sceneRoute+i;
#ifdef DUSK_AKINA
        canopyId=i;
#endif
#ifdef DUSK_AKINA
        if(s->kind<=2 || s->kind==24 || (unsigned)(s->kind-45)<5)
#else
        if(s->kind<=2 || s->kind==24 || s->kind>=45)
#endif
            foliage[count++]=s;
        else place(s->kind,s->m,s->side,s->tall,s->flip);
    }
    int foreground=items;
    ridgeBanks();
#ifdef DUSK_GROVE
    firstTree=items;
#endif
    for(int i=0;i<count;i++){
        const Scenery *s=foliage[i];
#ifdef DUSK_STEADY
#ifdef DUSK_AKINA
        canopyId=(unsigned)(s-sceneRoute);
#else
        canopyId=(unsigned)((unsigned long)s>>1);
#endif
#endif
        place(s->kind,s->m,s->side,s->tall,s->flip);
    }
#ifdef DUSK_GROVE
    afterTree=items;
#endif
#endif
#else
    sceneWalls();
    int bucket=car.s>>14;
    int limit=sceneIndex[bucket+22];
    for(int i=sceneIndex[bucket];i<limit;i++){
        const Scenery *s=sceneRoute+i;
        place(s->kind,s->m,s->side,s->tall,s->flip);
    }
#endif
#else
    int m=car.s>>12;
    steepDraw1();

    const World *scene=worlds+courseId;
    int start=m<4?0:(m-4)>>3;
    int end=scene->first[(m+87)>>3];
    for(int j=scene->first[start];j<end;j++){
        const Landmark *p=scene->list+j;
        int type=p->kind,tall=p->tall;
        if(!tall)continue;
        if((unsigned)(type-WEATHER_FIRST70)<WEATHER_STEP70 && (night||rainMode))
            type+=WEATHER_STEP70;
        place(type,p->at,p->side,tall&127,tall>>7,p->riseQ6,j);
    }
    if((courseId>>1)==6)drawPosts60();
#endif
    if(!ROAD_WET && !frontView && car.loose>40 && mag(car.slip)>6*256){
        int d=angle-192;
        int rearX=carX-((sines[d&255]*41)>>8);
        int rearY=carY+((sines[(d+64)&255]*25)>>8);
        for(int i=0;i<7;i++){
            int age=(car.frames+i*3)%21;
            int dir=(i&1)?1:-1;
            int x=rearX+dir*25-((sines[d&255]*age)>>8);
            shape(9,x,rearY+age+3,7+(age>>1),i&1);
        }
    }
#ifdef DUSK_RIDGE
#ifdef DUSK_SIGN
    signFinish();
#endif
    ridgeBudget(foreground);
#endif
}
#define WHITE 0xe000
#define AMBER 0xf000
static void label(int x,int y,const char *p,int style){
    int c=style&0xf000;
    int base=(style&1)?FREE:PLATE;
    for(;*p;p++,x++)map[32*y+x]=(base+*p-32)|c;
}
static void digit(int x,int y,int v,int color){
    map[32*y+x]=(v+'0'-32+PLATE)|color;
}
static void number(int x,int y,int v,int len,int color){
    while(len){
        int z=v%10;v/=10;
        digit(x+--len,y,z,color);
    }
}
static void clockText(int x,int y,unsigned frames,int color){
    if(!frames){label(x,y,"-:--.--",color);return;}
    unsigned cs=((unsigned long long)frames*438900u+131072u)>>18;
    if(cs>=60000){
        number(x,y,clamp(cs/6000,0,99),2,color);
        label(x+2,y,":",color);number(x+3,y,cs/100%60,2,color);
        label(x+5,y,"  ",color);return;
    }
    digit(x,y,cs/6000,color);label(x+1,y,":",color);
    number(x+2,y,cs/100%60,2,color);label(x+4,y,".",color);
    number(x+5,y,cs%100,2,color);
}
static void stamp(int x,int y,int w,int id,int color){
    for(int i=0;i<w;i++)for(int j=0;j<w;j++)
        map[(y+i)*32+x+j]=(id+i*w+j)|color;
}
static void panel(int x,int y,int w,int h){
    for(int k=y;k<y+h;k++)for(int j=x;j<x+w;j++)map[k*32+j]=PLATE|WHITE;
}
static void big(int x,int y,int digitValue,int color){
    stamp(x,y,2,NUMS+4*digitValue,color);
}
#ifdef DUSK_TA
#include "../title_v3/signals.h"
#endif
#include "menu.h"
#include "../program29/run.h"
static int splitPlayer46(void){return state!=MENU && BATTLE;}
#include "../common51/pose.h"
#include "../qa68/matrices.h"
#include "../qa70/commit.h"
// The bumper decoder borrows this work buffer only in front view.
// Cache the uncommitted decoration commands, never the affine matrix words.
typedef struct{
    unsigned n,start,queued,stretch,busy,fallback;
    int tick,uses,pan;
    int origin,delta,station,sky,fall;
    signed char wide[12];
    Obj records[128];
} Sides18;
_Static_assert(sizeof(Sides18)<=sizeof(canvasBack9),"view workspace");
static __attribute__((noinline)) void roadside18(void){
    static int valid18;
    Sides18 *v=(Sides18*)canvasBack9;
    int begin=items,at=LINE;
    if(!frontView)v->pan=at;
    int safe=vs29.active && !frontView && state==RUN && car.frames>1;
    int col=visualX[horizon+7-VERGE_TOP];
    if(safe && valid18 && car.frames==v->tick+1 && at>=119 && at<160 &&
       begin+v->n<115 && v->uses<7){
        int diff=begin-v->start;
        int dx=clamp((col-v->origin+128)>>8,-44,44);
        int step=dx-v->delta;
        int drift=clamp((car.s-v->station+32)>>6,-256,256);
        int sky=horizon-v->sky;
        int down=sky-v->fall;
        v->fall=sky;
        v->delta=dx;
        queued68=v->queued;
        stretchCount70=v->stretch;
        for(int i=0;i<queued68;i++){
            TreeRequest68 *q=requests68+i;
            q->slot+=diff;
            int offset=((int)((q->b+64-v->delta-v->wide[i]+128)&511)-128)-(v->origin>>8);
            int wide=clamp((offset*drift+448)>>9,-42,42);
            q->a=(q->a&~255)|((q->a+down)&255);
            q->b=(q->b&~511)|((q->b+step+wide-v->wide[i])&511);
            v->wide[i]=wide;
            q->stamp+=65536u;
        }
        for(int i=0;i<stretchCount70;i++)stretch70[i].slot+=diff;
        forest9.busy=v->busy;
        forest9.fallback=v->fallback;
        for(int i=0;i<(int)v->n;i++){
            Obj *c=&v->records[i],*o=&obj[begin+i];
            int offset=((int)((c->b+16+128)&511)-128)-(v->origin>>8);
            int expand=(offset*drift+512)>>10;
            o->a=(c->a&~255)|((c->a+sky)&255);
            o->b=(c->b&~511)|((c->b+dx+expand)&511);
            o->c=c->c;
        }
        items+=v->n;
        v->uses++;v->start=begin;v->tick=car.frames;
        return;
    }
    scenery();
    valid18=safe;
    if(!safe)return;
    v->origin=col;v->delta=0;
    v->station=car.s;v->sky=horizon;v->fall=0;
    for(int i=0;i<queued68;i++)v->wide[i]=0;
    v->tick=car.frames;
    v->uses=0;v->start=begin;v->n=items-begin;
    v->queued=queued68;v->stretch=stretchCount70;
    v->busy=forest9.busy;v->fallback=forest9.fallback;
    for(int i=0;i<(int)v->n;i++){
        Obj *c=&v->records[i],*o=&obj[begin+i];
        *(u32*)c=*(u32*)o;
        c->c=o->c;
    }
}

static void render(void){
#if !defined(DUSK_SIGN) && !defined(SUMMIT_TILES)
    for(int i=0;i<128;i++)obj[i].a=512;
#endif
    if(state==MENU){
        angle=104;wheel=-4;carX=120;carY=110;
    }else{
        project();
        angle=166+playerPose51(swing);
        wheel=car.lock;
        // Only the steering inset may borrow one refresh on an identical
        // view. Always commit this tick's yaw, spin and brake lights.
        int lightT2=2*night+(state==RUN && (autoBrake || (key&B)));
        int lockT2=wheel+32*lightT2;
        int offsetT2=(signed char)(oldLock-lockT2);
        // Keep the original load predictor as a wheel-only guard.
        static int previousW5;
        int recenterW5=!(key&(LEFT|RIGHT));
        int deferW5=vs29.active ? (mag(angle-oldAngle)<=1 && (angle!=oldAngle || offsetT2) &&
            (// Two successive large uploads leave less time for the RFU.
             // Reuse one adjacent body for at most one refresh when both
             // steering and lights are unchanged. Wheel spin stays live.
             // Commit an endpoint immediately. The next refresh can
             // then reuse it while the opponent crosses the screen.
             (!offsetT2 && angle>166 && angle<218 &&
              (copyCycles>=650 || (rainMode && night && copyCycles>=445))) ||
             (rainMode && night && copyCycles>=480 && angle==oldAngle && recenterW5) ||
             // Rain and spray share the last lines with the catch-up
             // decode. Lend one adjacent player pose one tick sooner.
             (held46>=(rainMode?4:6) && angle!=oldAngle && copyCycles>=250) ||
             (rival.pose<0 && held46>=3 && copyCycles>=360) ||
             (oldAngle==previousW5 && angle!=oldAngle &&
              ((copyCycles>=410 && (held46>=4 || (car.rack && recenterW5))) ||
               (copyCycles>=400 && rival.pose<0 && recenterW5))) ||
             (angle==oldAngle && held46>=3 && recenterW5 && copyCycles>=430 && car.rack))) : held46>=2;
        previousW5=oldAngle;
        if(BATTLE && !frontView && state==RUN && (deferW5 || (vs29.active && night && mag(offsetT2)>=2)) && angle==oldAngle &&
           !yieldedT2 && oldAngle>=166 && oldAngle<=218 && mag(angle-oldAngle)<=2 &&
           mag(offsetT2)<=2 && shown==oldAngle*32+wheel+offsetT2+16384){
            wheel+=offsetT2;yieldedT2=1;
        }else yieldedT2=0;
    }
#ifdef ORIGINAL_CAMERA39
    follow42(frontView);
#endif
    // While the title is static, assemble the initial chase car in the
    // off-screen buffer. This avoids a second blank frame on scene changes.
    if(state==MENU && oldAngle>=0 && activeArt && tick>=2){
        if(tick==2){angle=192;wheel=0;prepareCar();angle=104;wheel=-4;}
        dirty=0;
    }else if(frontView && state!=MENU)dirty=0;
    else{
        prepareCar();
        if(shown!=angle*32+wheel+16384*splitPlayer46())dirty=1;
    }
    carSprites();
    if(state!=MENU){
#ifdef DUSK_RIDGE
        rail();scenery();
#else
        int missing17=rival.pose<0;
        if(vs29.active)twinDraw29();else if(BATTLE)rivalDraw();
        // Finish the foreground metal before the tree pass. On crowded
        // lines the rasterizer may exhaust its OBJ budget before the
        // final indices even if a later object has higher BG priority.
        // A chase battle may need two fresh vehicle poses on the same
        // tick. Share the bounded panorama scheduler with link races.
        finishMap(vs29.active ? (rainMode && night ? 2 : 1) :
                  (BATTLE && !frontView ? 3 : 0),vs29.active && !vs29.init,
                  vs29.active && frontView && missing17 && rival.pose>=0);
        rail();
#ifdef FAST_RAIL33
        if(!railCount)railEnd64();
#endif
        // Give rain lower OAM indices than the trees behind BG2. A
        // foreground drop submitted after a tree can expose its pixels
        // through the asphalt where their OBJ rectangles overlap.
        if(rainMode)rainDraw();
        forest9.busy=0; forest9.active=0; forest9.fallback=0;
        roadside18();
        if(ghost31Available())drawGhost31();
        if(sparkTicks1 || car.wall || (night && (key&B)) || autoBrake)feelDraw1();
        if(!ROAD_WET && !BATTLE && !vs29.active)leafDraw1();
        if(!rainMode && courseId<2 && !night)flockDraw();
        if(courseId>=16)snowDraw();
#endif
    }
#if defined(DUSK_SIGN) || defined(SUMMIT_TILES)
    // All submitted entries overwrite a/b/c. Retire only the old tail,
    // preserving affine parameters in every fourth halfword.
    static int previousCount=128;
    for(int i=items;i<previousCount;i++)obj[i].a=512;
    previousCount=items;
#endif
    hud();
    if(queued68)commitTrees68();
    if(stretchCount70)commit70();
}
static void loadArt(int menu){
    // Blank all layers to the black backdrop rather than using a white
    // forced blank while streaming the other background into VRAM.
    DISPLAY=0;
    REG(0x50)=0xff;REG(0x54)=16;
    stopRaster();
    {
        dma(night?moonColors:gameColors,(void*)0x05000000,1024);
#if defined(DUSK_RIDGE)
        dma(trees+(night?RIDGE_BANK:0),VR(0x12800),RIDGE_FIXED);
        ridgeLive=0;
#ifdef DUSK_WORLD
        worldEpoch+=1024;
        worldLastLoan=0;
#endif
#elif defined(DUSK_VISTA)
        // Mode 3 also uses the first 1024 bytes of the expanded scenery
        // area. Refresh only after leaving the front end with layers off.
        dma(trees+(night?VISTA_BYTES:0),VR(0x12800),VISTA_BYTES);
#endif
        dma(roadImage,VR(0),32768);
        cacheW5=0;packetsW5=0;
        _Static_assert(4096+256*SFXNW5<=sizeof(roadImage),"link scratch");
        dma(tourColors+((courseId&~1u)+night)*192,(void*)0x05000000,192);
#ifdef DUSK_CROWN
        crownPage=-1;
#endif
        loadWorld();
        if(courseId>=16)dma(snowTiles,VR(0x12800),64*32);
        if(rainMode)rainLoad();
        else if(courseId<2 && !night){
            if(BATTLE||ghost31Available())dma(tinyFlock,VR(0x12800),sizeof(tinyFlock));
            else dma(flockTiles,VR(0x12800),180*32);
        }
        forestLoad8();
        if(ghost31Available())ghostUpload31();
        steepLoad1();feelUpload1();
        shownBeam=-1;
        REG(22)=0;
        landscape(-1);navId=-1;
        REG(10)=SKY_BG1;
        REG(12)=0xc000|(8<<8)|2;
    }
    activeArt=menu;
#ifdef DUSK_TA
    shownSignal=-1;
    dma(taArt,(void*)0x050001e8,24);
#endif
}
// HBlank repeat reloads the destination, not the source. The CPU may
// already be writing the other bank when it misses a display deadline.
static unsigned postedBank81;

static inline void raster53(void){
        postedBank81=bank;
        // Line zero is the transparent sample for the panorama. The HBlank
        // before each subsequent scanline reloads PA,PB,PC,PD,X and Y.
        volatile u32 *bg=(volatile u32*)0x04000020;
        bg[0]=bg[1]=bg[2]=bg[3]=0;
        volatile u32 *d=(volatile u32*)0x040000b0;
        d[0]=(u32)&scan[bank][1];d[1]=0x04000020;d[2]=0xa6600004;
        if(night)lampsOn();
        else {
            if(ghost31Available()&&!ghostHidden31){
                REG(0x50)=0x2700;REG(0x52)=((16-ghostAlpha32)<<8)|ghostAlpha32;
            }
            *(volatile u32*)0x04000014=lighting[bank][0];
            volatile u32 *raster=(volatile u32*)0x040000bc;
            raster[0]=(u32)&lighting[bank][1];raster[1]=0x04000014;raster[2]=0xa6400001;
        }
#ifdef DUSK_SCENE
        else sceneDuskOn();
#endif
}
static __attribute__((noinline)) void uploadPlayer46(void){
    if(splitPlayer46())compactUpload46();else uploadCar();
    shown=angle*32+wheel+16384*splitPlayer46();
}
#ifdef DUSK_SECTION
// Move the short register/DMA setup out of IWRAM to fit the wall sampler.
static __attribute__((noinline)) void upload(void){
#else
static __attribute__((noinline)) void upload(void){
#endif
    REG(0x50)=0;
#ifdef DUSK_TA
#ifdef DUSK_HUD
    v3Upload();
    if(nextSignal!=26)
#endif
    uploadSignal();
#endif
    // Shared red lamp indices. Keep indicators and reverse lights separate.
    if(state!=MENU){
        volatile u16 *lights=(volatile u16*)0x05000200;
        int braking=state==RUN && (autoBrake || (key&B));
        lights[29]=braking?0x35bf:(night?0x109f:0x2139);
        lights[30]=braking?0x109f:(night?0x0875:0x1051);
        lights[39]=braking?0x73ff:(night?0x29ff:0x1d3e);
    }
    if(dirty)uploadPlayer46();
#ifdef DUSK_RIDGE
    if(state!=MENU)ridgeUpload();
#ifdef DUSK_SECTION
    if(sectionCar)shown=-1;
#endif
#endif
    if(state!=MENU && railCount)dma(railImage,VR(0x10000+RAIL_TILE*32),128*railCount);
    if(state!=MENU && rainMode)rainUpload40();
    if(vs29.active)twinUpload29();else if(BATTLE)rivalUpload();
    else if(ghost31Available()&&!ghostHidden31)ghostShape32();
    if(state!=MENU)postForest9();
    dma(obj,(void*)0x07000000,1024);
    if(stretchCount70)restore70();
    if(queued68)restoreTrees68();
    if(mapDirty)dma(map,VR(0xf800),1280);
    if(state!=MENU){
#ifndef DUSK_HUD
        int index=car.s>>15;
        if(index!=navId){
            dma(nav+index*512,VR(0xd000+(NAV-128)*32),512);
            navId=index;
        }
#endif
        landscape(car.s>>12);
        REG(20)=pan&511;
        raster53();
        DISPLAY=night?NIGHT_DISPLAY:0x1741;
    }else DISPLAY=0x1340;
}
static void data(void){
    report[0]=frame;report[1]=state;report[2]=tick;report[3]=key;
    report[4]=car.s;report[5]=car.v;report[6]=car.x;report[7]=car.path;
    report[8]=car.slip;report[9]=car.rack;report[10]=car.lock;report[11]=angle;
    report[12]=curveAt();report[13]=car.hits;report[14]=car.frames;report[15]=best;
    report[16]=updateCycles;report[17]=copyCycles;report[18]=period;report[19]=miss;
    report[20]=endLine;report[21]=items;report[22]=car.gate[0];report[23]=car.gate[1];
    report[24]=car.gate[2];report[25]=car.peak;report[26]=car.slideFrames;report[27]=debug+2*frontView;
    report[28]=newBest;report[29]=(car.gear+1)|(manual<<3)|(stage<<4)|(car.rpm<<8);report[30]=event;report[31]=car.loose;
    report[32]=night;report[33]=horizon;report[34]=carX;report[35]=carY;
#ifdef DUSK_AUDIO
    if(state==COUNT||state==RESULT)report[31]=music.underruns;
#endif
    report[36]=swing;report[37]=lookYaw;

    report[38]=car.push;
    report[39]=car.impacts;
    report[40]=car.grounded;report[41]=car.hold;
    report[42]=car.dx;report[43]=car.dz;
    for(int i=0;i<4;i++){
        report[44+i]=car.force[i];report[48+i]=car.surface[i];
        report[52+i]=car.wheelX[i];
    }
    // 59 and 60 identify the route. Only the first three Z values fit.
    for(int i=0;i<3;i++)report[56+i]=car.wheelZ[i];
    report[61]=car.roll;report[62]=(car.recovered<<16)|(car.assists&65535);report[63]=car.plus;report[59]=courseId;report[60]=ROAD_END;
    if(BATTLE){
        report[48]=rival.s;report[49]=rival.x;report[50]=rival.v;
        report[51]=rival.win;report[52]=rival.passes;report[53]=rival.contact;
        report[54]=level18;report[55]=music.underruns;
        if(vs29.active){
            report[36]=vs29.sig;report[37]=vs29.local;report[38]=vs29.serial;
            report[39]=vs29.outcome;report[40]=vs29.clocks[0].remaining;
            report[41]=vs29.clocks[1].remaining;report[42]=vs29.mode;
            report[43]=vs29.wait;report[46]=vs29.pairs;report[44]=vs29.seats[0].model;report[45]=vs29.seats[1].model;
        }
    }
}
#ifdef DUSK_PROFILES
#include "../title_v3/frontend.h"
#endif
// Read Timer 2 at a consistent point on VBlank. A ROM polling loop can
// straddle a timer edge when the new body decoder changes the arrival time.
// A late render must not let the three scanline streams read a second
// set of 160 rows beyond the presented buffers. Only rewind DMA while
// blanked. Do not upload unfinished OBJ/road data or touch audio DMA2.
// The already armed night VCOUNT handler will switch BG1 back to the
// beam at the same row as the original frame.
static __attribute__((noinline)) void repeatRaster81(void){
    if(!(REG(0xba)&0x8000) || LINE>=227)return;
    unsigned shownBank=postedBank81;
    volatile u32 *road=(volatile u32*)0x040000b0;
    volatile u32 *bg=(volatile u32*)0x04000020;
    REG(0xba)=0;
    REG(0xc6)=0;
    if(lampIRQ.active){
        REG(0xde)=0;
        REG(10)=SKY_BG1;
        REG(0x40)=beamWindow[shownBank][0];
        volatile u32 *window=(volatile u32*)0x040000d4;
        window[0]=(u32)&beamWindow[shownBank][1];
        window[2]=0xa2400001;
    }
    bg[0]=bg[1]=bg[2]=bg[3]=0;
    *(volatile u32*)0x04000014=lighting[shownBank][0];
    road[0]=(u32)&scan[shownBank][1];
    road[2]=0xa6600004;
    volatile u32 *offsets=(volatile u32*)0x040000bc;
    offsets[0]=(u32)&lighting[shownBank][1];
    offsets[2]=0xa6400001;
#ifdef DUSK_AUDIO
    // RFU data is due only once per simulation slot. When a long draw
    // has missed VBlank, use the repeat interval for the current audio
    // block. This avoids a double mix in the following upload slot.
    if(vs29.active && wireless83)audioPump(0);
#endif
}
// A link frame arriving in the first few lines of VBlank can still
// commit to this same blank. Leave at least 59 lines for the upload.
// Later arrivals rewind all three raster streams as before. The actual
// VBlank timestamp and deadline counters below are never adjusted.
static FAST u16 wait46(unsigned firstLateLine){
    if(LINE>=firstLateLine){
        repeatRaster81();
        while(LINE>=160){}
    }
    while(LINE<160){}
    stopRaster();
    return TICK;
}
void game(void){
    REG(0x208)=0;REG(0x10a)=0x81;REG(0x204)=0x4317;
#ifdef TOUR_RED72
    sync72(1);
    // A new card first gets the default in RAM. Persist it with the first
    // actual save. Never overwrite a mounted or unrecognized card.
    if(!offline72 && bank72==-1 && status72==1 && !dirty72){
        putPref34(GLOBAL_HILLS34,HILLS_SPEED1);
        dirty72=0;
    }
#endif
#ifndef DUSK_PROFILES
    load();
#endif
    soundInit();
    dma(letters,VR(0xd000),HSIZE);
#ifndef DUSK_VISTA
    dma(trees,VR(0x14000),OBJBYTES);
#endif
    REG(8)=(31<<8)|(3<<2);
    REG(16)=REG(18)=REG(22)=0;
    for(int i=1;i<=15;i++){
        int z=8192/(32-i);
        matrix(i,z);matrix(i+15,z);obj[(i+15)*4].d=-z;
    }
    oldAngle=-1;activeArt=-1;
    u16 last=0;
    for(;;){
#ifdef DUSK_TA
        if(state==RESULT && resultsReady26(tick)){
            showTaResults();
            state=MENU;
        }
#endif
#ifdef DUSK_PROFILES
        if(state==MENU){
            openDriverMenu();
            // Mode 3 has reused the HUD region and the start of OBJ VRAM.
            dma(letters,VR(0xd000),HSIZE);
            oldAngle=shown=activeArt=-1;
            navId=-1;
        }
#endif
        u16 begin=TICK;
        key=(~REG(0x130))&1023;
#ifdef DUSK_PROFILES
        int prior=state;
        if(state==MENU){
            prev=key;
            reset(0);
            if(vs29.active)startLinkRace29();
        }else if(vs29.active){
            key=vs29.pending;
            if(vs29.ok)linkDrive29();
            else event=0;
        }else step();
        if(vs29.active){
            if(vs29.outcome!=VS_WAIT29){closeMatch29();continue;}
        }else profileAfterStep(prior);
        if(state==MENU)continue;
#else
        step();
#endif
        int art=(state==MENU)?1+night:0;
        int reload=activeArt!=art;
        if(reload)loadArt(art);
#ifdef DUSK_PROFILES
        if(reload)applyPaint();
#endif
        render();
        if(!vs29.active || state==MENU){cacheW5=0;packetsW5=0;}
        else if(state==COUNT && !reload && LINE<127 && packetsW5<SFXNW5)
            unpackW5((pcm8*)roadImage+4096);
        updateCycles=(u16)(TICK-begin);
        if(vs29.active && !vs29.init){
            if(!beginStream30()){closeMatch29();continue;}
            if(ready)capWall17();
        }
        u16 now=wait46(vs29.active && !reload ? (copyCycles>=690 ? 169 : 165) : 160);
#ifdef TOUR_RED72
        if(!vs29.active && dirty72 && prior==PAUSE && state==COUNT){
            sync72(0);now=TICK;last=now;
        }
#endif
        period=(u16)(now-last);
        if(!reload && period>4500)miss++;
        last=now;
        if(vs29.active)armDrive29();
        soundFrame(car.v>>8,(!autoBrake && (key&A)),mag(car.slip)>5*256,state,tick,event,0);
        upload();
#if defined(DUSK_TA) && TOUR26_ARCADE_FINISH
        if(state==RESULT&&finish26.blank){
            stopLightIRQ();
            DISPLAY=0x1741;REG(0x50)=0xff;REG(0x54)=16;
        }
#endif
        copyCycles=(u16)(TICK-now);
        endLine=LINE;
        if(vs29.active)vs29.ok=collectDrive29();
#ifdef DUSK_AUDIO
        audioPump(0);
#endif
        frame++;data();
        if(vs29.active)report[47]=LINE;
        else if((allow53||probe53)&&listen53())last=TICK;

    }
}
