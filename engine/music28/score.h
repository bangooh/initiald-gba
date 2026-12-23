#ifndef DIALOG_SCORES_28
#define DIALOG_SCORES_28
#include "config.h"
#ifdef X31_AUDIO
#include "../build/x31/banks.h"
#else
#include "banks.h"
#endif
// Enabled menu streams are contiguous, with one range check per block.
static inline int afterPlaying28(void){
    return (unsigned)music.score-M_AFTER34<AFTER_COUNT31;
}
static inline int afterCue28(int opponent,int bunta,int status){
    if(bunta)return status?35:34;
    if((unsigned)opponent>=31)return -1;
    if(status)return lossCues28[opponent];
    return opponent==11||opponent==17||opponent==26?37:34;
}
// The ordinary loop counter only needs its low 16 bits here.
// Bits 16..20 carry the closing block, 22..26 the previous ID+1,
// 29 marks the close. Leave the staff-roll flags in 30 and 31 alone.
#define AFTER_CLOSING_28 (1u<<29)
static inline int resumeScore28(void){
    return afterPlaying28()?(int)((music.looped>>22)&31)-1:music.score;
}
static void afterStart28(int opponent,int bunta,int status,int held){
    // A held START bypasses a whole R22 page. A loss still owns its
    // continue and rematch questions, including during this bypass.
    if(held&&(!status||bunta||opponent==30))return;
    int cue=afterCue28(opponent,bunta,status);
    int id=cue==34?M_AFTER34:cue==35?M_AFTER35:cue==36?M_AFTER36:
           cue==37?M_AFTER37:cue==38?M_AFTER38:-1;
    if(id<0)return;
    if(music.score==id)return;
    unsigned previous=(unsigned)(resumeScore28()+1);
    menuAudio(id);
    music.looped=previous<<22;
}
static inline void afterClose28(void){
    if(afterPlaying28())music.looped|=AFTER_CLOSING_28;
}
static __attribute__((noinline)) void afterFade28(i16 *mix){
    unsigned tick=(music.looped>>16)&31u;
    const u16 *row=afterGain28[music.score-M_AFTER34];
    int start=row[tick],end=tick==20?0:row[tick+1];
    int gain=start*256,step=(end-start)*256/AUDIO_N;
    // Native closes its dialog after 21 updates. Fade in the audio pump
    // without blocking menu input and soften the final bank cut to zero.
#pragma clang loop unroll(disable)
    for(int i=0;i<AUDIO_N;i++){
        mix[i]=(i16)((mix[i]*gain+(1<<22))>>23);gain+=step;
    }
    if(tick==20)playScore(resumeScore28());
    else music.looped+=1u<<16;
}
#endif
