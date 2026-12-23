#ifndef TOUR_ZOOM51
#define TOUR_ZOOM51
#include "gain.h"
static inline int zoom51(int depth,int id,int model){
    int d=clamp(depth,-6*4096,82*4096);
    int station=d<8*4096?(d+6*4096)*2:d<16*4096?d+20*4096:36*4096+((d-16*4096)>>2);
    const u16 *p=depth51[id]+(station>>12);
    return clamp(p[0]+rnd((p[1]-p[0])*(station&4095),12),minPd51[model],30000);
}
#endif
