#ifndef POWER_TUNE_22
#define POWER_TUNE_22
#include "../power21/power.h"
#include "tune.h"
#include "power_data.h"
// One pre-scaled curve in working RAM. Compute at car reset, never per tick.
static PowerCurve21 powerLive22;
static inline int tuneMul22(int a,int b){
    return (int)(((long long)a*b+(1LL<<29))>>30);
}
static inline void tunePower22(const Tune22 *t,int model,int routeIndex){
    // Call after power21Select. A zero level retains the exact stock pointer.
    if(!t||!t->level||t->level>=76)return;
    const PowerCurve21 *base=tuneOverride22(t,model)?tuneAe22+routeIndex:
                                      powerCurves21+powerIndex21[routeIndex][model];
    const int one=1<<30;
    int extra=(int)(((long long)tuneGain22[t->level]*base->inverse+(1LL<<19))>>20);
    int speed=one+extra;
    // |extra| < .025. Newton reciprocal, two refinements from 1-x.
    int inv=one-extra;
    for(int i=0;i<2;i++)inv=tuneMul22(inv,one+(one-tuneMul22(speed,inv)));
    PowerCurve21 *out=&powerLive22;
    out->base=base->base;out->count=base->count;
    out->inverse=tuneMul22(base->inverse,inv);
    for(int i=0;i<base->count;i++){
        const PowerGear21 *g=base->gears+i;
        PowerGear21 *dst=out->gears+i;
        dst->up=tuneMul22(g->up,speed);
        dst->down=tuneMul22(g->down,speed);
        dst->idle=tuneMul22(g->idle,speed);
        dst->full=tuneMul22(g->full,speed);
        dst->low=tuneMul22(g->low,speed);
        dst->boostFrom=tuneMul22(g->boostFrom,speed);
        dst->boostTo=tuneMul22(g->boostTo,speed);
        dst->rpmPerKmh=tuneMul22(g->rpmPerKmh,inv);
        dst->rise=g->rise;dst->fall=g->fall;
    }
    powerCurve21=out;
}
#endif
