#ifndef GUTTER35_ROAD_H
#define GUTTER35_ROAD_H
#include "side.h"
#include "strip35.h"
#include "../fixed24/gutter24.h"
// A wheel probe carries an actor-local Z. Native forward motion is -Z
// (original_dynamics.cpp EB64), so reverse that dimension here only.
// Use the same Frenet correction as wheelAxes25. Keep the GBA suspension,
// recovery flags and the four diagnostic wheel positions unchanged.
static __attribute__((noinline)) void material35(int curve,Axes25 axis){
    // The only 0x18 strip is on Tsuchisaka. Its sole steering input
    // is the selected front slot. Skip the rest of the course outright.
    if(!akinaSurface21){
        const Strip35 *p=strip35+(courseId&1);
        if(car.s<p->begin-3*4096||car.s>p->end+3*4096)return;
    }
    // +0x08C/+0x090 read just these two probes next tick. The velocity
    // yaw has already been integrated and will not change until then.
    const int side=inside35(car.velocityYaw);
    for(int i=side;i<4;i+=2){
        if(!(car.surface[i]&240))continue;
        int f=i<2?grip21->front:grip21->rear;
        int r=i<2?grip21->halfTrack:grip21->rearTrack;
        if(side)r=-r;
        int x=rotate25(r,axis.cs)-rotate25(f,axis.sn);
        int z=-rotate25(f,axis.cs)-rotate25(r,axis.sn);
        int across=car.x+x-((mul(z,z,12))*curve)/12288;
        if(akinaSurface21){
            if(gutter24(courseId,across,car.s+z))car.surface[i]=32;
        }else if(stripHit35(courseId,across,car.s+z))car.surface[i]=24;
    }
}
#endif
