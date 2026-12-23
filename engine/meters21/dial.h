#include "scale.h"

// Each of four source faces has 129 samples including both end stops.
// Q24 rounding is exact for integer RPM throughout the indicated range.
static inline int dialIndex21(int model,int rpm){
    unsigned index=((unsigned)clamp(rpm,0,12000)*dialScale21[model].factor+(1u<<23))>>24;
    return (int)dialScale21[model].base+(index>128?128:(int)index);
}
static inline int gearIndex21(int mt,int plus,int gear){
    return (mt?6:plus?12:0)+clamp(gear,0,5);
}
