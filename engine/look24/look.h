// Palette indices and offsets are relative to each original, unscaled 144x80
// preview. Only the currently sampled row is needed. No global RAM allocation.
#ifndef LOOK24_H
#define LOOK24_H
extern const u32 lookArt24[];
#include "work.h"

static void selectLook24(Look24 *layers,int model,const Tune22 *t) {
    const u32 *table=lookArt24+model*71;
    unsigned key=0;
    layers->n=0;
    for(unsigned i=0;i<10;i++){
        unsigned v=i<8?t->parts[i]:i==8?t->mask:t->special;
        if(!v||v>7)continue;
        key|=v<<(i*3);
        unsigned off=table[i*7+v-1];
        if(off)layers->p[layers->n++]=(const u8 *)lookArt24+off;
    }
    // Native complete and in-progress body kits can move the wheel mounting
    // position or hide other parts. Corrections apply to the exact fit only.
    if(key&&table[70]){
        const u32 *fits=lookArt24+table[70];
        for(;fits[0];fits+=2)if(fits[0]==key){
            layers->p[layers->n++]=(const u8 *)lookArt24+fits[1];
            break;
        }
    }
}
static void rowLook24(Look24 *layers,u8 *line,unsigned y,
                      const u8 *pixels,unsigned lo,unsigned n) {
    for(unsigned x=0;x<144;x++)line[x]=(x-lo<n)?pixels[x-lo]:0;
    for(unsigned k=0;k<layers->n;k++){
        const u8 *p=layers->p[k];
        while(p[0]<y)p+=3+p[2];
        while(p[0]==y){
            u8 *dst=line+p[1];unsigned count=p[2];p+=3;
            while(count--)*dst++=*p++;
        }
        layers->p[k]=p;
    }
}
#endif
