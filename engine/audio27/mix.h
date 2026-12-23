#ifndef RESULT_MIX_27
#define RESULT_MIX_27
#include "data.h"
// Menu-only. Retain overlapping tails of different instruments. Like
// Native's repeated 11 and 12, retrigger the same voice on the next use.
static struct { u16 position[6],active,reduction; } panelFx27;
static void stopPanel27(void){
    panelFx27.active=panelFx27.reduction=0;
}
static void panelCue27(int cue,int spend){
    unsigned slot=cue==5?(spend?4:5):cue==6?0:(unsigned)(cue-10);
    panelFx27.position[slot]=0;
    panelFx27.active|=1u<<slot;
}
static __attribute__((noinline)) void mixPanel27(i16 *mix){
    unsigned bits=panelFx27.active;
    for(unsigned i=0;bits;i++,bits>>=1){
        if(!(bits&1u))continue;
        unsigned pos=panelFx27.position[i],n=resultFx27[i].length-pos;
        if(n>AUDIO_N)n=AUDIO_N;
        addEffect(mix,resultBank27+resultFx27[i].offset+pos,n);
        pos+=n;
        panelFx27.position[i]=(u16)pos;
        if(pos==resultFx27[i].length)panelFx27.active&=~(1u<<i);
    }
    // Native audio_peak_limiter.h. Q16 mono peak reduction with instant
    // attack and 50 ms release at Timer0's sample clock. No lookahead.
    unsigned loss=panelFx27.reduction;
#pragma clang loop unroll(disable)
    for(int i=0;i<AUDIO_N;i++){
        int x=mix[i];
        if(!loss&&(unsigned)(x+125)<=250)continue;
        loss=loss*65453u>>16;
        unsigned peak=(unsigned)mag(x);
        if(peak>125){
            unsigned need=65536u-(125u<<16)/peak;
            if(need>loss)loss=need;
        }
        mix[i]=(i16)((x*(65536-(int)loss)+32768)>>16);
    }
    panelFx27.reduction=(u16)loss;
}
#endif
