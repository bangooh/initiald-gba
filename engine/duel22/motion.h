#ifndef DUEL22_MOTION_H
#define DUEL22_MOTION_H
#include "data.h"
// OriginalDrivingSession increments the rival frame even before the grid
// releases. Native offline runs 60 suppressed warmups, StandBy 0..240,
// then a creation Main and 179 countdown decrements before the GO solve.
// This is the rival's private elapsed counter, never the player's timer.
static inline int paceFrame31(int runningFrame){
    return runningFrame+60+241+180;
}
// V3 15B0A0: marker speeds in km/h. Target/velocity in Q16, factors in Q20.
// The shared path selects both markers. Only the actual peer gap controls
// catch-up. Bunta stars and loss adjustments never scale the two outer bands.
static inline int duelPace22(int profile,int road,int nearest,int player,int frame,
                              int level,int losses,int wet,int speed){
    const PaceProfile *p=paceProfiles+profile;
    int delta=nearest-player, scale;
    if(delta>=p->upper)scale=734003;                 // 0.7
    else if(delta<=p->lower)scale=1258291;           // 1.2
    else{
        if(road<=2 && level>5 && profile!=31)level=5;
        scale=profile==31?bunta22[road*16+(level&15)]:mul(base22[profile],level22[level&15],20);
        if(wet)scale=mul(scale,1017119,20);          // 0.97
        if(road>=16)scale=mul(scale,975176,20);      // 0.93
        if(frame<=779)scale=mul(scale,boost22[profile],20);
        for(int i=0;i<2;i++){
            const PaceRegion *r=p->region+i;
            if(nearest>r->begin&&nearest<r->end)scale=mul(scale,region22[2*profile+i],20);
        }
        scale=mul(scale,loss22[losses&15],20);
    }
    int target=(targets22[road*1000+nearest]*scale+8)>>4;
    return speed+clamp((target-speed)/3,-65536,65536);
}
// Original body half extents are the same car-record words as the front body
// corners in grip21. The public actor ID need not equal the skin or wheel ID.
// Test four horizontal separating axes. Vertical pose remains road-relative.
static inline int overlap22(int dx,int dz,int sn,int cs,int carWidth,int carLength,
                             int oppWidth,int oppLength,int *xLimit,int *zLimit){
    int s=mag(sn),c=mag(cs);
    int width=oppWidth+((carWidth*c+carLength*s+16384)>>15);
    int length=oppLength+((carLength*c+carWidth*s+16384)>>15);
    *xLimit=width;*zLimit=length;
    if(mag(dx)>=width||mag(dz)>=length)return 0;
    if(mag(dx*cs-dz*sn)>=(carWidth<<15)+oppWidth*c+oppLength*s)return 0;
    if(mag(dx*sn+dz*cs)>=(carLength<<15)+oppLength*c+oppWidth*s)return 0;
    return 1;
}
#endif
