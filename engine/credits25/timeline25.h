#ifndef TOUR_TIMELINE25_H
#define TOUR_TIMELINE25_H
#include "data25.h"
typedef struct {
    unsigned cursor,elapsed;
    unsigned short staff,photos,alpha8;
    unsigned char armed,fast;
} Credits25;
enum { CARD25=4859, PLAY25=1, FADE25=2, STOP25=4, SHOW25=8 };
static inline Credits25 start25(void){
    Credits25 t={0,0,0,0,255*8,0,0};
    return t;
}
// 0EB2C0 samples the two scroll positions against totalFrame. Only the
// phase clock jumps on a skip. A held dialog Start must be released first.
static inline int step25(Credits25 *t,int held){
    int skip=held&&t->armed;
    t->armed=!held;
    unsigned frame=t->cursor,age=t->elapsed++;
    int flags=frame==1?PLAY25:0;
    if(frame<CARD25){
        if(age<4738){
            unsigned op=moves25[age>>2]>>(2*(age&3));
            t->staff+=op&1;
            t->photos+=(op>>1)&1;
        }
        if(skip){
            flags|=FADE25;
            frame=4737;
            t->fast=1;
        }
        if(t->fast||frame>=4739){
            unsigned a=t->alpha8+17;
            t->alpha8=a<2040?a:2040;
        }else t->alpha8=frame<182?startAlpha25[frame]:0;
    }else{
        flags|=SHOW25;
        if(skip||frame==5459){flags|=STOP25;t->alpha8=2040;}
        else if(frame<4979)t->alpha8=(4978-frame)*17;
        else t->alpha8=frame<5339?0:endAlpha25[frame-5339];
    }
    t->cursor=frame+1;
    return flags;
}
#endif
