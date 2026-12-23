#ifndef BOOST_AUDIO23
#define BOOST_AUDIO23
#include "data.h"
// Dry PACK10 voice. R22 advances car.seed once in steering before soundFrame.
// Read that first draw, never change steering or save RNG from the mixer.
static struct {
    unsigned pos;
    u16 step;
    u8 level,gear,cache,gain;
} boost23;
static inline void boostTick23(unsigned mode,int gear,int rpm,int throttle,unsigned draw){
    if(!mode){
        boost23.level=boost23.gear=boost23.cache=boost23.gain=0;
        boost23.pos=boost23.step=0;
        return;
    }
    int n=boost23.level;
    if(throttle && n<100)++n;
    else{
        // The source also consumes an idle-pitch draw before channel 3.
        if(rpm<(int)(mode>>2))draw=draw*1103515245u+12345u;
        unsigned r=(draw>>16)&32767;
        n-=1+(int)(r-3*((r*43691u)>>17)); // r % 3, no ARM7 division
        if(n<0)n=0;
    }
    if(gear>boost23.gear && gear!=1)n>>=1;
    boost23.gear=(u8)gear;
    boost23.level=(u8)n;
    // 4AE0 compares the next *note* against the cached *volume*.
    // E.g. 61 -> 62 retains the previous note. Gain is unaltered there.
    if(boost23.cache==boostData23[n].note)return;
    boost23.cache=boostData23[n].cache;
    boost23.step=boostData23[n].step;
    boost23.gain=boostData23[n].gain[mode&3];
    if(!boost23.step)boost23.pos=0;
}
#endif
