#ifndef TOUR_VS_RULES29_H
#define TOUR_VS_RULES29_H

// Two human cars, canonical order (slot 0, slot 1). These helpers own no
// transport, sprites, storage, AI or globals. Times below use 1/6000 s.
enum { VS_WAIT29=-3, VS_TIMEUP29=-1, VS_SLOT029=0, VS_SLOT129=1, VS_DRAW29=2 };
#define VS_NO_FINISH29 (~0u)

// Native::validateMultiplayerConfig, restricted to the 18 stock directions.
// The Akina Snow physics flag must be 1 even if the GBA rain layer is off.
static inline int vsValid29(unsigned condition,unsigned wet,unsigned night,
                            unsigned car0,unsigned car1){
    return condition<18&&wet<2&&night<2&&car0<35&&car1<35&&(condition<16||wet==1);
}

// Numeric TA mode 2, difficulty 2 (online_race_simulation.cpp). The same
// weather-dependent start budget and independent extensions for each car.
static inline unsigned vsSeconds29(unsigned condition,int wet){
    if(condition>=18)return 0;
    unsigned dry=condition<2?90:condition<4?80:condition<16?70:73;
    return dry+(wet?7:0);
}
static inline unsigned vsBonus29(unsigned condition,unsigned index){
    static const unsigned char seconds[9][3]={
#include "seconds.h"
    };
    return condition<18&&index<3?seconds[condition>>1][index]:0;
}

// resolveOnlineRaceWinner, called AFTER advancing both car clocks at the
// same logical tick. A timed-out car cannot win while the other is running.
// recordOriginalFinishTime clears bits 0..1 before a photo-finish comparison.
static inline int vsWinner29(unsigned finish0,unsigned finish1,unsigned timeoutMask){
    if(finish0==VS_NO_FINISH29){
        if(finish1!=VS_NO_FINISH29)return 1;
        return (timeoutMask&3u)==3u?VS_TIMEUP29:VS_WAIT29;
    }
    if(finish1==VS_NO_FINISH29)return 0;
    finish0&=~3u;finish1&=~3u;
    return finish0==finish1?VS_DRAW29:finish0<finish1?0:1;
}

// A clock is optional when adapting existing GateClock. Clock input comes
// from the local gate conversion (for example lag28/precise28), never a
// remote display timer. Pass VS_NO_FINISH29 on every non-crossing update.
typedef struct {
    int remaining;
    unsigned elapsed,finish;
    unsigned char extensions,brake,expired;
} VsClock29;
static inline void vsResetClock29(VsClock29 *v,unsigned condition,int wet){
    v->remaining=(int)(vsSeconds29(condition,wet)*6000u);
    v->elapsed=0;v->finish=VS_NO_FINISH29;
    v->extensions=v->brake=v->expired=0;
}
static inline unsigned vsTickClock29(VsClock29 *v,unsigned condition,
                                    int nextGate,unsigned crossing,int stopped){
    if(v->expired||v->finish!=VS_NO_FINISH29)return 0;
    unsigned extra=nextGate?vsBonus29(condition,v->extensions):0;
    if(extra){v->remaining+=(int)(extra*6000u);++v->extensions;}
    if(crossing!=VS_NO_FINISH29)v->finish=crossing&~3u;
    // OriginalRaceRules::tickFrame, without the optional operator controls.
    // If a positive tick reaches 0, the following update requests the brake.
    v->brake=v->remaining<=0;
    if(v->brake){
        if((stopped||v->remaining<=-30000)&&crossing==VS_NO_FINISH29)v->expired=1;
    }else v->remaining-=100;
    v->elapsed+=100;
    return extra;
}
static inline int vsOutcome29(const VsClock29 *a,const VsClock29 *b,int previous){
    return previous==VS_WAIT29?
        vsWinner29(a->finish,b->finish,a->expired|(b->expired<<1)):previous;
}

// prepareOriginalFrame, SH-4 CEC0..CF84. Signed, synchronized centreline
// gap = this driver's metres minus the other driver's, in Q12. Result is a
// Q20 coefficient increment, NOT an instantaneous change in car velocity.
static inline int vsBoost29(int enabled,int gapQ12){
    if(!enabled||gapQ12>=0)return 0;
    if(gapQ12<=-409600)return 30<<20;
    return ((-gapQ12)*384+2)/5;
}

// OriginalRaceStart::step. Count only accepted scene updates. The first
// countdown update is 1, the first racing update is 180. Warm-up and
// external showcase, if present, precede this counter.
enum { VS_BEEP29=1,VS_GO29=2,VS_DRIVE29=4,VS_SERVICE29=8 };
static inline unsigned vsStart29(unsigned tick){
    unsigned result=tick>=180?VS_DRIVE29:0;
    if(tick==1||tick==61||tick==121||tick==181)result|=VS_BEEP29;
    if(tick==180)result|=VS_GO29;
    if(tick==170)result|=VS_SERVICE29;
    return result;
}
#endif
