#ifndef CLEAR_MIX_25
#define CLEAR_MIX_25
#include "music.h"
// The modal card disables regular effects. Its idle fxPos stores cue order.
static void startClearMusic25(unsigned first){
    music.effect=-1;music.fxPos=first?0:1;
    menuAudio(M_CLEAR25);
    music.looped=ENDING_ONCE25|127u;
}
// The menu mix uses 0..527 of the idle 10 KiB car canvas. Keep the
// extra cue scratch separate from both normal and race stack buffers.
#if defined(__arm__) && defined(TOUR22)
#define clearAux25 ((i16*)0x03000210u)
#else
static i16 clearAux25[AUDIO_N];
#endif
static __attribute__((noinline)) void clearSounds25(i16 *dst){
    unsigned age=music.packet/6u-1u;
    unsigned first=music.fxPos&1;
    for(int n=0;n<2;n++){
        const unsigned *clip=clearCues25[n^first];
        if(age<clip[1]){
            unpackScore(clearAux25,clearScore25+clip[0]+age*36,6);
#pragma clang loop unroll(disable)
            for(int i=0;i<AUDIO_N;i++)dst[i]+=clearAux25[i];
        }
        age-=30;
    }
}
#endif
