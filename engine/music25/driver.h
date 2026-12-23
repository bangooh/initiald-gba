#ifndef ENDING_AUDIO25
#define ENDING_AUDIO25
#include "gain.h"
// Original stream 12 is already the GBA M_TRACK13. While playing it once,
// reuse its otherwise idle loop counter as the ending marker and fade state.
// Bits 0..6 current volume, 8..14 next, 16..19 wait, 30 fade, 31 one-shot.
#define ENDING_ONCE25 0x80000000u
#define ENDING_FADE25 0x40000000u
static inline void endingMusic25(int op){
    if(op==2){
        if(music.looped&ENDING_ONCE25){
            unsigned current=music.looped&127u;
            music.looped=ENDING_ONCE25|ENDING_FADE25|(current<<8)|current;
        }
        return;
    }
    music.effect=-1;
    if(op==1){
        menuAudio(M_TRACK13);
        music.looped=ENDING_ONCE25|127u;
    }else menuAudio(-1);
}
static inline void endingMusicTick25(void){
    unsigned a=music.looped;
    if(!(a&ENDING_FADE25))return;
    unsigned wait=(a>>16)&15u,next=(a>>8)&127u,v=next;
    if(wait)--wait;
    else if(next<=1)next=v=0;
    else{--next;wait=8;}
    music.looped=ENDING_ONCE25|ENDING_FADE25|(wait<<16)|(next<<8)|v;
}
static inline void endingGain25(i16 *mix){
    if(!(music.looped&ENDING_FADE25))return;
    int gain=endingGains25[music.looped&127u];
    if(gain>=32768)return;
#pragma clang loop unroll(disable)
    for(int i=0;i<AUDIO_N;i++)mix[i]=(i16)((mix[i]*gain+16384)>>15);
}
#endif
