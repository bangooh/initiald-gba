#ifndef STRAIGHT56_H
#define STRAIGHT56_H
#include "../plane47/levels.h"
// Q8 strength. The actor, both camera views and the tick already have
// a shared continuity key. Never advance on a repeated link tick.
static volatile int weight56;
static __attribute__((noinline)) int straight56(int heading,unsigned dt,int gap){
    static int target,calm;
    if(!dt&&!gap)return weight56;
    int i=clamp(car.s>>12,0,ROAD_END),j=clamp(rival.s>>12,0,ROAD_END);
    int next=clamp(i+12,0,ROAD_END);
    int bend=mag(route[i].curve);
    int other=mag(route[j].curve),ahead=mag(route[next].curve);
    if(other>bend)bend=other;
    if(ahead>bend)bend=ahead;
    // The player's steering can swing the camera on a straight road.
    // Only the bend and the rival's heading should tilt the rival sprite.
    int quiet=bend<=10 && mag(heading)<=5*256;
    if(gap){
        calm=0;
        target=quiet?256:0;
        return weight56=target;
    }
    if(bend>=18 || mag(heading)>9*256){
        target=0;calm=0;
    }else if(!quiet)calm=0;
    else if(!target && ++calm>=6)target=256;
    int old=weight56;
    return weight56=old+clamp(target-old,-16,16);
}
// Level the glass and the trailing edge. X, scale and source
// pixels never depend on the weight. Fade out for sub-10px heights.
static inline int slope56(int model,int q,int height,int w){
    if(!w || !q || height<=5)return 0;
    int slope=level47[model][mag(q)];
    if(q<0)slope=-slope;
    if(height<10)w=rnd(w*(height-5)*51,8);
    return rnd(slope*w,8);
}
#endif
