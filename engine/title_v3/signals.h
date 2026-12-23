// During a race, R16 uses the PLATE font. Its unused 64 transparent
// character slots can hold the start and finish signals, one at a time.
#include "../announce26/record26.h"
#if TOUR26_ARCADE_FINISH
#include "../announce26/art26.h"
#endif
#ifdef SUMMIT_TILES
extern const u16 taArt[45900-88*88];
#else
extern const u16 taArt[45900];
#endif
extern const u16 timeUpArt[];
static int nextSignal,shownSignal;
static void prepareSignal(void){
    int w=10,h=6;
#if TOUR26_ARCADE_FINISH
    if(state==RESULT&&finish26.phase){
        // RESULT retires the 64 dial tiles, so the two phrases fit without
        // shrinking the long car-model sentence into a single tile row.
        if(!finish26.visible){nextSignal=-1;return;}
        if(finish26.visible>=7){
            nextSignal=28+(finish26.visible-7);
            for(int j=0;j<2;j++){
                for(int i=0;i<22;i++)map[(9+j)*32+4+i]=AMBER|(PLATE+22*j+i);
                for(int i=0;i<28;i++)map[(11+j)*32+1+i]=AMBER|(PLATE+44+28*j+i);
            }
            return;
        }
    }
#endif
    if(state==COUNT){
        int i=tick/60;
        nextSignal=i*8+((tick-60*i)>>3);
    }else if(state==RUN && tick<60){nextSignal=24;w=12;h=4;}
    else if(state==RESULT){nextSignal=timeUp?27:25;w=timeUp?16:14;h=4;}
    else{nextSignal=-1;return;}
    // Leave the timing panel and steering indicator unobstructed.
    int top=10-h/2,left=15-w/2;
    for(int row=0;row<h;row++)for(int col=0;col<w;col++)
        map[(top+row)*32+left+col]=AMBER|(FREE+row*w+col);
}
#if TOUR26_ARCADE_FINISH
__attribute__((noinline))
#endif
static void uploadSignal(void){
    if(nextSignal<0||shownSignal==nextSignal)return;
#if TOUR26_ARCADE_FINISH
    if(nextSignal>=28){
        static const unsigned *const subtitle[]={banner26_1,banner26_2,banner26_3};
        if(shownSignal<28)dma(banner26_0,VR(0xd020),44*32);
        dma(subtitle[nextSignal-28],VR(0xd020+44*32),56*32);
        shownSignal=nextSignal;return;
    }
#endif
    dma(nextSignal==27?timeUpArt:taArt+12+1024*nextSignal,VR(0xd000+(FREE-128)*32),2048);
    shownSignal=nextSignal;
}
