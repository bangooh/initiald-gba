#ifndef CUP34_H
#define CUP34_H
#include "art.h"

// OriginalWaterCup's only splash states are the six pages following 0..59.
// A signed -1 and a byte-valued 255 both mean no splash.
static inline unsigned cupPage34(int water,int rightSplash,int leftSplash){
    if((unsigned)rightSplash<3u)return 60u+(unsigned)rightSplash;
    if((unsigned)leftSplash<3u)return 63u+(unsigned)leftSplash;
    return (unsigned)water<60u?(unsigned)water:29u;
}

// 25 tile IDs, 200 aligned words ROM -> VRAM. Reuses V3_MAP and WHITE.
// Caller caches the page and forces a full upload after the pause HUD.
static inline void uploadCup34(volatile unsigned *dst,unsigned page){
    const unsigned char *ids=cupPages34[page];
    for(unsigned cell=0;cell<25;cell++,dst+=8){
        const unsigned *t=cupTiles34[ids[cell]];
        dst[0]=t[0];dst[1]=t[1];dst[2]=t[2];dst[3]=t[3];
        dst[4]=t[4];dst[5]=t[5];dst[6]=t[6];dst[7]=t[7];
    }
}
#endif
