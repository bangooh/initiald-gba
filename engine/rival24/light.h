#ifndef TOUR_RIVAL24_LIGHT_H
#define TOUR_RIVAL24_LIGHT_H
#include "data.h"

// OriginalBattleProfile::selectOriginalBuntaCourse. Profile 31 always
// drives Bunta; the body/plate/lamps come from a separate appearance ID.
static inline int preset24(int challenge,int enemy,int level){
    return challenge?(level<=5?13:level<=10?29:30):enemy;
}

// GBA road metres Q12 and change in km/h Q16, sampled before auto brake.
// Native 0638C0 requests lights off only for Legend profile 29.
// Its signed advantage is player minus rival, sampled before integration.
static inline int rivalLamp24(int profile,int nightOn,int correctionQ16,
                              int advantage,int station,unsigned *age){
    if(profile==29){
        if(advantage>=-19660&&advantage<81920)++*age;
        else *age=0;
        nightOn=!((int)*age>240&&station>=LIGHT_BEGIN24&&station<LIGHT_END24);
    }
    return 2*nightOn+(correctionQ16<-(int)brakeCut24[profile]);
}

// Start with the immutable state_0 pose in OBJ VRAM. All writes are
// halfwords. This includes both dark and lit parts and preserves the
// player's independent palette animation. Each pose keeps its own alpha.
static inline void applyRivalLamp24(volatile unsigned short *dst,
                                    int enemy,int pose,int state){
    if(!state)return;
    const unsigned *p=lightWords24+lightIndex24[(enemy*3+state-1)*9+pose];
    for(unsigned op=*p++;op;op=*p++)dst[op>>16]=(unsigned short)op;
}
#endif
