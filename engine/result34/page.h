#ifndef TOUR_PAGE34_H
#define TOUR_PAGE34_H
#ifdef DUSK_HUD
#include "record.h"
#include "timer.h"
#include "art.h"
// The world upload completed at race entry. This menu reuses objectImage,
// never the ghost, road, sound or look buffers. preloadRoad reloads it.
enum { SYMBOL_BYTES34=12*14*9*8, CLOCK_WORDS34=14*16*14, GLOW_WORDS34=176*8 };
_Static_assert(SYMBOL_BYTES34<=sizeof(objectImage),"record symbols");
_Static_assert((CLOCK_WORDS34+2*GLOW_WORDS34)*2<=sizeof(objectImage),"record clock");
static int prepareRecord34(u8 code[14]){
    return record34(code,courseId,rainMode,night,currentGate28(3),draft.model,car.manual,
                    drivers[driverIndex].name);
}
static void unpack34(unsigned chunk,void *dst){
    decodeChunk(art34,chunk,dst);
#ifdef DUSK_AUDIO
    audioPump(1);
#endif
}
static void clock34(int seconds){
    const u16 *digits=(const u16 *)objectImage;
    const u16 *tens=digits+(seconds/10)*224,*ones=digits+(4+seconds%10)*224;
    for(int y=6;y<20;y++){
        u16 *dst=screen+y*240+187;
        for(int x=0;x<16;x++){dst[x]=*tens++;dst[x+16]=*ones++;}
    }
}
static void glow34(int level){
    const u16 *base=(const u16 *)objectImage+CLOCK_WORDS34;
    u16 *delta=(u16 *)objectImage+CLOCK_WORDS34+GLOW_WORDS34;
    decodeChunk(art34,13+level,delta);
    for(int y=43;y<51;y++){
        u16 *dst=screen+y*240+32;
        for(int x=0;x<176;x++)dst[x]=(*base++)+(*delta++);
    }
}
static __attribute__((noinline)) void drawRecord34(const u8 code[14]){
    for(int i=0;i<7;i++)unpack34(i,screen+8*i*240);
    // Mirror the spotlight behind the existing painted preview.
    // The offline plaque deliberately has no URL or registration prompt.
    for(int y=56;y<114;y++){
        int source=y<78?55-(y-56)/2:y<92?44+(y-78)/2:51-(y-92)/2;
        const u32 *src=(const u32 *)(screen+source*240);
        u32 *row=(u32 *)(screen+y*240);
        if(y&1){
            const u32 *next=src+(y>=78&&y<92?120:-120);
            for(int i=0;i<120;i++)row[i]=((src[i]&0x7bde7bde)+(next[i]&0x7bde7bde))>>1;
        }else dma(src,row,480);
    }
    fillBox(0,114,240,46,0);
    unpack34(7,screen+124*240);
    unpack34(8,screen+135*240);
    drawCar20(draft.model,draft.paint,120,83,108);
    centerText(120,115,"OFFLINE RECORD",HEAVY,GOLD);
    char time[12];taMillis28(time,currentGate28(3)/6);
    textRun(41,131,drivers[driverIndex].name,HEAVY,TEXT);
    centerText(105,131,carsInfo20[draft.model].code,NORMAL,ICE);
    rightText(199,131,time,HEAVY,TEXT);
    keyPrompt(14,149,"B","BACK",EDGE);
    keyPrompt(174,149,"A","NEXT",RED);
    unpack34(9,objectImage);
    unpack34(10,objectImage+SYMBOL_BYTES34/2);
    for(unsigned i=0;i<14;i++){
        const u8 *src=objectImage+code[i]*9*8*14+i;
        for(int y=33;y<42;y++){
            u16 *dst=screen+y*240+slot34[i];
            for(int x=0;x<8;x++){dst[x]=palette34[*src];src+=14;}
        }
    }
    // Antialiased edges of the hash symbol extend one column into two gaps.
    if(code[4]==11||code[5]==11){screen[36*240+100]=0;screen[38*240+100]=1057;}
    if(code[8]==11||code[9]==11)screen[38*240+140]=2113;
    unpack34(11,objectImage);
    unpack34(12,objectImage+2*CLOCK_WORDS34);
    clock34(CARD_TIME34/80);glow34(5);
}
static __attribute__((noinline)) int waitRecord34(void){
    Visit34 v={0,0};
    const u8 *pulse=pulse34;
    int left=*pulse>>4;
    for(;;){
        // Advance the visual preparation before blank(). Transfer only the
        // two changed bands so the widget matches the owner on this tick.
        int clock=v.age<CARD_TIME34&&(CARD_TIME34-v.age)%80==0;
        int glow=left>0&&--left==0;
        if(clock)clock34(seconds34(&v)-1);
        if(glow){
            glow34(*pulse&15);
            left=*++pulse>>4;
        }
        blank();
        if(clock)dma(screen+6*240,VR(6*480),14*480);
        if(glow)dma(screen+43*240,VR(43*480),8*480);
        int hit=taButtons();
        int edge=step34(&v,hit,prev);
        REG(0x54)=dim34(&v);
        if(edge)return edge;
    }
}
#else
// The independent no-HUD build has no precision gate time.
static int prepareRecord34(u8 *code){(void)code;return 0;}
static void drawRecord34(const u8 *code){(void)code;}
static int waitRecord34(void){return A;}
#endif
#endif
