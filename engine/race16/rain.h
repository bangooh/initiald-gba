// 17F7E0. The local road basis replaces inverse camera matrices.
// Spawn in metres Q8, keep forward progress and lateral offset at birth.
// Only the first ten ages can intersect the visible frustum (5 - .8t).
extern const u16 rainPal[16][416];
extern const u8 rainTiles[];
typedef struct {int s,x; i16 u[4],z[4];} WetSample;
static WetSample wetTrail[12];
static unsigned rainTick,rainRand;
// R40: OBJ 320..335 splash/spray, 336..383 one 8x32 streak per
// wetTrail ring position. OBJ 384..511 stay free for the second car.
// Cache the current atlas key of each wetTrail position.
static u8 rainSlot40[12];
// Each age is visited at most once in a refresh. Carry only the
// changed entries into VBlank instead of testing all twelve slots.
static u8 wetIds10[12],wetCount10;
static __attribute__((noinline)) void rainUpload40(void){
    for(unsigned j=0;j<wetCount10;j++){
        unsigned i=wetIds10[j];
        dma(rainTiles+rainSlot40[i]*128,VR(0x12a00+i*128),128);
    }
    wetCount10=0;
}
// snowpack.py ends its reciprocal table at 16 m, while a newly born
// streak can be as far as 17 m. Extend round(2^20 / i) through i=544.
static const u16 rainFar40[32]={
    2044,2040,2036,2032,2028,2024,2020,2016,2013,2009,2005,2001,1997,1993,1990,1986,
    1982,1978,1975,1971,1967,1964,1960,1956,1953,1949,1945,1942,1938,1935,1931,1928
};
#include "wet_verge.h"
static void rainLoad(void){
    const u16 *p=rainPal[(courseId&~1u)+night];
    dma(p,(void*)0x05000000,192);
    dma(p+96,(void*)0x050000c0,224);
    dma(p+208,(void*)0x05000260,416);
    dma(rainTiles+112*32,VR(0x12800),16*32);
    wetVerge6(p);
    wetCount10=0;
    for(int i=0;i<12;++i)rainSlot40[i]=127;
}
static void rainStep(void){
    WetSample *p=wetTrail+rainTick%12;
    p->s=car.s;p->x=car.x;
    for(int j=0;j<4;j++){
        rainRand=rainRand*1664525u+1013904223u;
        p->u[j]=((rainRand>>16)*10>>8)-1280;
        rainRand=rainRand*1664525u+1013904223u;
        p->z[j]=((rainRand>>16)*15>>8)+(j?-512:512);
    }
    ++rainTick;
}
// The existing heavy-frame budget is one sample. Evaluate its
// coordinates and tile directly without entering the spray loop.
static __attribute__((noinline)) void rainOne10(void){
    if(!rainTick||items>=128||(rainTick-1)%26==25)return;
    unsigned slot=(rainTick+11)%12;
    WetSample *p=wetTrail+slot;
    int z=p->z[0]-((car.s-p->s)>>4);
    if(z<=192)return;
    unsigned inv=(z+4)>>3;
    int sc=inv<=512?snowInv[inv]:rainFar40[inv<545?inv-513:31];
    int x=120+(((p->u[0]-((car.x-p->x)>>4))*sc)>>16);
    int y=horizon-((1075*sc)>>16);
    if((unsigned)(x+3)>=246 || (unsigned)(y+16)>=192)return;
    int len=clamp((sc*7+12288)>>14,0,3);
    int tilt=clamp(((x-120)*(car.v>>8))>>12,-3,3);
    Obj *o=obj+items++;
    o->a=0x8000|((y-16)&255);o->b=0x4000|((x-4)&511);
    int key=len*7+tilt+3;
    if(rainSlot40[slot]!=key){rainSlot40[slot]=key;wetIds10[wetCount10++]=slot;}
    o->c=0xd400|(336+4*slot);
}
static __attribute__((noinline)) void rainDraw(void){
    // Wet two-player nights share the remaining line budget with both cars.
    // Keep the simulation and newest rain records even on a long render.
    int line=LINE;
    int tight=vs29.active && line>=(night?87:105);
    if(tight && line>=122){rainOne10();return;}
    int ages=tight?(line>=112 ? 2 : 4):11;
    int h=horizon,eye=frontView?312:664,back=frontView?0:1200;
    int last=(rainTick+11)%12;
    int allow=1;
    if(!tight)for(int i=0;i<4;i++){
        int s=car.surface[i]&15;
        if(s==6||s==7)allow=0;
    }
    for(int age=0;age<ages && (unsigned)age<rainTick && items<128;age++){
        int slot=last;
        WetSample *p=wetTrail+slot;
        last=last?last-1:11;
        int dz=(car.s-p->s)>>4,dx=(car.x-p->x)>>4;
        unsigned born=rainTick-1-age;
        // 25 records of lifetime 25. On the 26th tick all slots are busy.
        int z=p->z[0]-dz;
        if(born%26!=25 && z>192){
            unsigned inv=(z+4)>>3;
            int sc=inv<=512?snowInv[inv]:rainFar40[inv<545?inv-513:31];
            int x=120+(((p->u[0]-dx)*sc)>>16);
            int y=h-(((1075-age*205)*sc)>>16);
            if((unsigned)(x+3)<246 && (unsigned)(y+16)<192){
                int len=clamp((sc*7+12288)>>14,0,3);
                int tilt=clamp(((x-120)*(car.v>>8))>>12,-3,3);
                Obj *o=obj+items++;
                o->a=0x8000|((y-16)&255);o->b=0x4000|((x-4)&511);
                int key=len*7+tilt+3;
                if(rainSlot40[slot]!=key){rainSlot40[slot]=key;wetIds10[wetCount10++]=slot;}
                o->c=0xd400|(336+4*slot);
            }
        }
        if(tight||!allow||age>=4||(born&3)==3)continue;
        for(int j=1;j<=3 && items<128;j++){
            z=p->z[j]-dz+back;
            if(z<=192 || z>4092)continue;
            int sc=snowInv[(z+4)>>3];
            int x=120-mapCam+(((p->u[j]-dx)*sc)>>16),y=h+(((eye-26)*sc)>>16);
            if((unsigned)x<240 && (unsigned)y<160)snowDot(x,y,clamp((sc>>10)-age,0,7));
        }
    }
    // A pair of representative rear-wheel emitters, gated by actual motion.
    if(!tight && !frontView && allow && rainTick>1 && state==RUN){
        WetSample *p=wetTrail+(rainTick+10)%12;
        int m=(car.s-p->s)>>4,l=(car.x-p->x)>>4;
        if(m*m+l*l>419){
            int d=(angle-192)&255;
            int x=carX-((sines[d]*41)>>8),y=carY+((sines[(d+64)&255]*25)>>8);
            for(int k=0;k<6 && items<127;k++){
                int v=y+((m*k)>>4);
                if(v>163)break;
                for(int side=-1;side<=1;side+=2){
                    int u=x+(23+k*2)*side-((l*k)>>4);
                    if((unsigned)u<240)snowDot(u,v,15-k);
                }
            }
        }
    }
}
