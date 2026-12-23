#ifndef POWER21_H
#define POWER21_H
// Fixed-point translation of original_data, original_vehicle and original_transmission.
// Public gear indices are zero based. +238 is stored in km/h Q20 and +248 in Q20.
// No runtime division by a vehicle coefficient or fractional convergence rate.
typedef struct {
    int up, down, idle, full, low, boostFrom, boostTo; // Q20 km/h
    int rpmPerKmh; // Q18
    int rise, fall; // Q28, includes the 1/2 speed-feedback gain
} PowerGear21;
typedef struct {
    int base, count, inverse; // symmetric conversion to normalized road speed, Q30
    PowerGear21 gears[6];
} PowerCurve21;
#include "gear_data.h"
static const PowerCurve21 *powerCurve21;
static int powerCap21, powerGrowth21, powerTach21;
static unsigned powerPhase21;
static inline void power21Select(int model,int routeIndex,int wet){
    // Stock coefficients are shared by dry and wet. Snow has its own routes.
    (void)wet;
    powerCurve21=powerCurves21+powerIndex21[routeIndex][model];
    powerCap21=routeIndex<2?4915:powerWall21[model][0];
    powerGrowth21=powerWall21[model][1];
    powerTach21=0;powerPhase21=0;
}
static inline int power21Base(void){return powerCurve21->base;}
static inline int power21MaxGear(void){return powerCurve21->count;}
static inline int power21PenaltyCap(void){return powerCap21;}
static inline int power21PenaltyGrowth(void){return powerGrowth21;}
static inline int power21Norm(int speedQ20){
    return (int)(((long long)speedQ20*powerCurve21->inverse+(1LL<<29))>>30);
}
static inline int power21Norm12(int speedQ8){
    return (int)(((long long)speedQ8*powerCurve21->inverse+(1LL<<25))>>26);
}
static inline int power21Auto(int speedQ20){
    int gear=0;
    while(gear+1<power21MaxGear() && speedQ20>=powerCurve21->gears[gear].up)gear++;
    return gear;
}
static inline int power21Gear(int speedQ8){return power21Auto(speedQ8*4096);}
static inline int power21Rpm(int gear,int speedQ8){
    return (int)(((long long)speedQ8*powerCurve21->gears[gear].rpmPerKmh+(1LL<<25))>>26);
}
#endif
