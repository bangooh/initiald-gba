#ifndef TOUR_PANEL31_H
#define TOUR_PANEL31_H
extern const u16 uiArt[],modeArt19[];
extern const u16 panelWords31[] __attribute__((aligned(4)));
extern const u16 makerArt20[7][189],wordArt20[7][284],thumb20[35][144];

// Four strips per iteration. All callers pass multiples of four. This
// ROM-only loop writes directly to the existing aligned menu canvas.
static __attribute__((noinline)) void panelRows31(u16 *dst,const u16 *keys,unsigned n){
#if defined(__arm__) && !defined(__thumb__)
    __asm__ volatile(
        "1:\n\t.rept 4\n\t"
        "ldrh r12,[%0],#2\n\tadd r12,%3,r12,lsl #2\n\t"
        "ldmia r12,{r4-r7}\n\tstmia %1!,{r4-r7}\n\t"
        ".endr\n\tsubs %2,%2,#4\n\tbne 1b"
        : "+&r"(keys),"+&r"(dst),"+&r"(n)
        : "r"(panelWords31) : "r4","r5","r6","r7","r12","cc","memory");
#else
    while(n--){
        const u16 *src=panelWords31+2*(*keys++);
        for(int j=0;j<8;j++)*dst++=src[j];
    }
#endif
}
static inline void panelBack31(u16 *dst,int headerOnly){
    // The top 24 rows have always been replaced by the second source image.
    // Garage and rival pages cover rows 24..159. Other pages call uiFooter,
    // which replaces 141..159. Leave row 141 to keep four strips per burst.
    panelRows31(dst,uiArt,720);
    if(!headerOnly)panelRows31(dst+24*240,uiArt+720,3540);
}
static inline const u16 *panelWeather31(int originalOffset){
    return uiArt+4260+(originalOffset-53296);
}
static inline const u16 *panelDigit31(int digit){
    return modeArt19+6480+225*digit;
}
static inline void panelMode31(u16 *dst,unsigned sourceY){
    panelRows31(dst,modeArt19+30*sourceY,240);
}
// Only actual scaled pixels are read. The badges in select28 use their
// original raw menuIcon20 path, never the compressed icon source.
static __attribute__((noinline)) void panelIcon31(u16 *canvas,const u16 *art,int w,int h,
                                                  int cx,int cy,int width,int height){
    int dx=(w<<16)/width,dy=(h<<16)/height;
    for(int j=0,v=dy/2;j<height;j++,v+=dy){
        unsigned base=(v>>16)*w;
        u16 *dst=canvas+(cy-height/2+j)*240+cx-width/2;
        for(int i=0,u=dx/2;i<width;i++,u+=dx){
            unsigned pixel=base+(u>>16);
            u16 color=panelWords31[2*art[pixel>>3]+(pixel&7)];
            if(color<32768)dst[i]=color;
        }
    }
}
#endif
