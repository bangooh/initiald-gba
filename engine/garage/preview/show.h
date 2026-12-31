#ifndef GARAGE_PREVIEW20_H
#define GARAGE_PREVIEW20_H
// Include after screen and audioPump. preview20 points to the trimmed row table and source palettes.
// The 36 byte prefix indexes 181 paint palettes in original car/paint order.
extern const u8 preview20[] __attribute__((aligned(4)));

#include "../../look24/look.h"
static void drawLook24(int model,int colour,int cx,int cy,int width,const Tune22 *installed){
    enum { PW=144, PH=80, COUNT=35, START20=36 };
    if((unsigned)model>=COUNT || width<1 || width>240)return;
    int palette=preview20[model];
    if((unsigned)colour<(unsigned)(preview20[model+1]-palette))palette+=colour;
#ifdef P23_PREVIEW
    typedef struct { u16 offset; u8 lo,hi; } Row23;
    const u16 *colors=(const u16*)(preview20+START20+512*palette);
    const Row23 *rows=(const Row23*)(preview20+START20+181*512);
    // Mode 3 only. The first 528 bytes are in use by audioPump.
    _Static_assert(2*AUDIO_N<=2048,"audio overlaps menu decode");
    u8 *pixels=(u8*)0x03000800u;
    decodeChunk((const u8*)(rows+COUNT*PH),model,pixels);
#else
    const u16 *colors=(const u16*)(preview20+START20+COUNT*PW*PH+512*palette);
    const u8 *pixels=preview20+START20+model*PW*PH;
#endif
    int height=(width*PH+PW/2)/PW;
    int left=cx-width/2,top=cy-height/2;
    int x0=left<0?-left:0,x1=left+width>240?240-left:width;
    int y0=top<0?-top:0,y1=top+height>160?160-top:height;
    if(x0>=x1||y0>=y1)return;
    unsigned dx=((PW<<16)+width/2)/width,dy=((PH<<16)+height/2)/height;
    // The unused 1 KiB tail of the menu canvas belongs to the route in race.
    Look24 *layers=&shared.look.layers;
    selectLook24(layers,model,installed);
    u8 *line=shared.look.line;
    unsigned prior=~0u;
    for(int y=y0;y<y1;y++){
        unsigned sy=(dy*y+dy/2)>>16;
#ifdef P23_PREVIEW
        const Row23 *row=rows+model*PH+sy;
        const u8 *src=pixels+row->offset;
        unsigned lo=row->lo,count=row->hi-lo;
#else
        const u8 *src=pixels+sy*PW;
        unsigned lo=0,count=PW;
#endif
        if(layers->n){
            if(prior!=sy)rowLook24(layers,line,sy,src,lo,count);
            prior=sy;src=line;lo=0;count=PW;
        }
        u16 *dst=screen+240*(top+y)+left+x0;
        unsigned u=dx*x0+dx/2;
        for(int x=x0;x<x1;x++){
            unsigned index=(u>>16)-lo;
            int idx=index<count?src[index]:0;
            if(idx)*dst=colors[idx];
            ++dst;u+=dx;
        }
#ifdef DUSK_AUDIO
        if((y&7)==7)audioPump(1);
#endif
    }
}
static __attribute__((noinline)) Tune22 currentLook24(int model);
static void drawCar20(int model,int colour,int cx,int cy,int width){
    Tune22 installed=currentLook24(model);
    drawLook24(model,colour,cx,cy,width,&installed);
}
#endif
