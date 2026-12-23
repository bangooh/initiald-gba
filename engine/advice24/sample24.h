#ifndef TOUR_SAMPLE24_H
#define TOUR_SAMPLE24_H
#include "model24.h"
#include "../gutter35/side.h"

// The collector reads GBA inputs/impulses only. No writes to vehicle state.
typedef struct {
    unsigned samples,gas,brake,walls,filtered,ditches,topGear;
    int peak,stick,delta,inside,pending;
} Sample24;
static Sample24 sample24;
static void beginSample24(void){
    unsigned char *p=(unsigned char*)&sample24;
    for(unsigned i=0;i<sizeof(sample24);i++)p[i]=0;
}
// Source conversion m > 0.01f and (m-0.01f)*0.2f/0.05f+0.5f <= 2.f.
// Here m is the length of the first normal displacement in Q12 metres.
static int converted24(unsigned squared){
    return squared>=1678u&&squared<=2486802u;
}
// As in prepareOriginalDriveState, read the last completed wheel positions
// and yaw before the current frame integrates the car. Contact already
// sampled the original probes. A reset clears both materials and yaw.
static void beforeDitch24(void){
    Sample24 *s=&sample24;
    if(s->pending&4)s->ditches++;
    s->pending&=3;
    int i=inside35(car.velocityYaw);
    int in=inGutter35(car.surface[i],car.surface[i+2]);
    if(in&&!s->inside)s->pending|=4;
    s->inside=in;
}
static __attribute__((noinline)) void sampleRun24(unsigned keys){
    Sample24 *s=&sample24;
    if(car.v>s->peak)s->peak=car.v;
    if(car.gear+1==power21MaxGear())s->topGear=1;
    // 15ECE0 averages after 360 elapsed frames and before forced braking.
    if(car.frames>361&&!autoBrake){
        int step=mag(car.stick-s->stick);
        if(step>s->delta)s->delta=step;
        s->gas+=!!(keys&A);s->brake+=!!(keys&B);s->samples++;
    }
    s->stick=car.stick;
    // 15ECE0 publishes before 157A80 appends impacts. Hold the current
    // sample until the next drive tick, including at the finish line.
    if(s->pending&1){
        s->walls++;
        if(s->walls<=99&&(s->pending&2))s->filtered++;
    }
    s->pending=(s->pending&4)|(impact24?(1+2*converted24(impact24)):0);
}
#endif
