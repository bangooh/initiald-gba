#ifndef TOUR_ROLL25_H
#define TOUR_ROLL25_H
#include "timeline25.h"
#include "../visit43/film.h"
// 8bpp text BGs. Tile 0 is clear. BG0 owns 1..704 and BG1 owns
// 705..928. Screen blocks 30/31 start at tile 960. No extra image buffer.
static void startLayers25(void){
    REG(0x50)=0xff;REG(0x54)=16;
    REG(0x08)=0x1e81;REG(0x0a)=0x1f80;
    REG(0x10)=REG(0x12)=REG(0x14)=REG(0x16)=0;
    dma(rollPalette25,(volatile void*)0x05000000,512);
    dma(rollTiles25[0],VR(0),64);
    volatile u32 *maps=(volatile u32*)VR(0xf000);
    for(int i=0;i<1024;i++)maps[i]=0;
    DISPLAY=0x0300;
    report[1]=state;report[2]=199;
}
// At most one new 8-line row per layer. A 32-row ring leaves the
// incoming row outside all rows still on screen, even after a wrap.
static void incoming25(int pos,int photos){
    int n=(pos-1)>>3;
    int row=(photos?31-n:20+n)&31;
    int first=photos?21:4,width=photos?7:22;
    int tile=(photos?705:1)+row*width;
    volatile u16 *map=(volatile u16*)VR(photos?0xf800:0xf000);
    const u16 *src=photos?(n<96?photoMap25+(95-n)*7:0):(n<195?staffMap25+n*22:0);
    for(int i=0;i<width;i++){
        unsigned id=src?src[i]:0;
        if(id&0x8000){
            volatile u32 *dst=(volatile u32 *)VR((tile+i)*64);
            const u8 *s=roll2bits7[id&0x7fff];
            for(int k=0;k<16;k++)dst[k]=rollExpand7[s[k]];
        }else if(id)dma(rollTiles25[id],VR((tile+i)*64),64);
        map[row*32+first+i]=id?tile+i:0;
    }
}
static __attribute__((noinline)) void ending23(void){
    Credits25 t=start25();
    prepareCard23();
#ifdef DUSK_AUDIO
    endingMusic25(0);
#endif
    blank();
    startLayers25();
    int drive=film43->length && film43->length<=5000 && film43->frames>=film43->length;
    if(drive){start43();blank();}
    for(;;){
        taButtons();
        int staff=t.staff,photos=t.photos;
#ifdef DUSK_AUDIO
        endingMusicTick25();
#endif
        int flags=step25(&t,prev&START);
#ifdef DUSK_AUDIO
        if(flags&PLAY25)endingMusic25(1);
        if(flags&FADE25)endingMusic25(2);
        if(flags&STOP25)endingMusic25(3);
#endif
        REG(0x54)=(t.alpha8+64)>>7;
        if(flags&STOP25)break;
        if(flags&SHOW25){
            // The original scene changes while completely dark. Reuse
            // the existing R23 final card already decoded on the canvas.
            if(t.cursor==CARD25+1){
                dma(screen,VR(0),sizeof(screen));
                DISPLAY=0x0403;
                report[2]=198;
            }
        }else{
            if(staff!=t.staff&&(t.staff&7)==1)incoming25(t.staff,0);
            if(photos!=t.photos&&(t.photos&7)==1)incoming25(t.photos,1);
            REG(0x12)=t.staff&255;
            REG(0x16)=(-t.photos)&255;
        }
        if(drive&&!(flags&SHOW25))filmTick43(t.elapsed-1);
        blank();
        if(drive&&!(flags&SHOW25))show43();
    }
    REG(0x12)=REG(0x16)=0;
    // The title immediately follows and setBitmap resets the black fade.
}
#endif
