#ifndef TOUR_VS_BOOST29_H
#define TOUR_VS_BOOST29_H
#include "rules29.h"
#ifndef POWER21_H
#include "power21/power.h"
#endif

// Temporary curve in caller-owned RAM. Capture 'base' once AFTER the
// driver's ordinary power21Select and tunePower22. Never pass the result
// of this function as next tick's base: a lead change must remove the bonus.
static inline int vsMul29(int a,int b){
    return (int)(((long long)a*b+(1LL<<29))>>30);
}
static inline const PowerCurve21 *vsPower29(const PowerCurve21 *base,
                                          PowerCurve21 *out,int enabled,int gapQ12){
    int gain=vsBoost29(enabled,gapQ12);
    if(!gain)return base;
    // +250 is a coefficient. The speed denominator in the transmission is
    // .278f * 3.6 * coefficient. Q20 gain -> Q20 equivalent denominator delta.
    int delta=(int)(((long long)gain*1049415+(1<<19))>>20);
    const int one=1<<30;
    int extra=(int)(((long long)delta*base->inverse+(1<<19))>>20);
    int speed=one+extra,inv=one-extra;
    // All 630 stock combinations have extra <.25. Three Newton refinements
    // are sufficient to keep a Q30 reciprocal, even at the 100 m ceiling.
    for(int i=0;i<3;i++)inv=vsMul29(inv,one+(one-vsMul29(speed,inv)));
    out->base=base->base;out->count=base->count;
    out->inverse=vsMul29(base->inverse,inv);
    for(int i=0;i<base->count;i++){
        const PowerGear21 *src=base->gears+i;
        PowerGear21 *dst=out->gears+i;
        dst->up=vsMul29(src->up,speed);
        dst->down=vsMul29(src->down,speed);
        dst->idle=vsMul29(src->idle,speed);
        dst->full=vsMul29(src->full,speed);
        dst->low=vsMul29(src->low,speed);
        dst->boostFrom=vsMul29(src->boostFrom,speed);
        dst->boostTo=vsMul29(src->boostTo,speed);
        dst->rpmPerKmh=vsMul29(src->rpmPerKmh,inv);
        dst->rise=src->rise;dst->fall=src->fall;
    }
    return out;
}

// Late E452..E4E6. Apply inside wallLoss AFTER adding new wall contact to
// the persistent penalty, BEFORE both /700 reads. The instantaneous wall
// impulse survives. This must never be used to cancel an existing car hit.
static inline int vsPenalty29(int penalty,int enabled,int gapQ12){
    return enabled&&gapQ12<0?0:penalty;
}
#endif
