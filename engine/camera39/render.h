#ifndef TOUR_CAMERA39_H
#define TOUR_CAMERA39_H
#include "measures.h"
// X extrema at 0,1.2,...,7.2 m left of the camera, then Y extrema.
// Q4 pixels relative to the optical centre. Origin distance is Q12 road m.
extern const u16 geometry39[];
// The key is either an exact row or 16 signed offsets from a shared row.
// All Q4 entries, including the near-plane sentinel, round-trip exactly.
typedef struct { unsigned row, first, second; } Pair41;
static inline int point41(unsigned row,unsigned key,unsigned j){
    const i16 *pool=(const i16*)(geometry39+66*108);
    const i16 *ptr=pool+((key&32767)*8);
    if(key&32768)return pool[row*16+j]+((const signed char*)ptr)[j];
    return ptr[j];
}
static inline int sample39(Pair41 p,int j,int f){
    int a=point41(p.row,p.first,j),b=point41(p.row+1,p.second,j);
    return a+(((b-a)*f+2048)>>12);
}
static inline int edge39(Pair41 p,int at,int f,int lane){
    int x=sample39(p,at,f);
    return x+(((sample39(p,at+2,f)-x)*lane+2048)>>12);
}
#include "../sight44/road.h"

static __attribute__((noinline)) void rivalDraw39(int id,int heading){
    int d=rival.s-car.s,front=!!frontView;
    if(d< -6*4096||d>=(front?83:82)*4096||items>=128)return;
    if((unsigned)id>=66)return;
    // Half-metre samples near the grid, then 1 m and 4 m.
    // The GBA bumper road starts at the eye. Native's mesh table
    // starts 1 m behind that eye, so adjust its lookup station once.
    int gd=d+front*4096;
    int q=gd<8*4096?(gd+6*4096)*2:gd<16*4096?gd+20*4096:36*4096+((gd-16*4096)>>2);
    unsigned row=54*front+(q>>12),n=108*id+row;
    Pair41 p={row,geometry39[n],geometry39[n+1]};
    // The near plane may exclude this entire actor. Never interpolate
    // the invisible sentinel with the first piece of visible geometry.
    if(point41(row,p.first,0)==-8000 && point41(row,p.first,1)==-7840)return;
    int f=q&4095;
    Ground44 center=section44(d,rival.x,front*2);
    if(front){
        // No obsolete R69 extent calculation. Keep the same visibility sentinel.
        cameraSample44[0]=car.frames;cameraSample44[1]=d;
        cameraSample44[2]=heading;cameraSample44[3]=center.x;
        // Project a 2.75 m chord along the actual body onto the same road.
        // Recover its yaw from two camera-space points, independent of pan.
        int angle=clamp(heading,-55*256,55*256);
        int dz=rnd(5632*sine12(23040-angle),15),dx=rnd(5632*sine12(angle),15);
        Ground44 near8=section44(d-dz,rival.x-dx,2);
        Ground44 far8=section44(d+dz,rival.x+dx,2);
        int vx=clamp(far8.x-near8.x,-200000,200000);
        int axis=((far8.x+near8.x)>>1)-120*256+ratioW5(vx*(clamp(d,0,21*4096)>>4),dz>>3);
        int aim=bearingAngle51(clamp(axis,-131000,131000),34539);
        int fallback=clamp(heading-car.path+(((yaw43(rival.s)-yaw43(car.s)+4096)&8191)-4096)*45/4,-23040,23040);
        int mix=clamp((d-6144)>>4,0,256)*clamp((21*4096-d)>>7,0,256);
        cameraSample44[4]=0;cameraSample44[5]=fallback+rnd((aim-fallback)*mix,16);
        cameraSample44[7]=0;
        cameraSample44[6]=center.s;cameraSample44[8]=-999;cameraSample44[12]=center.y;
        drawShared46(0,heading,0,0,0,1,id,0);
        return;
    }
    int k=clamp(lateral44(center,d,heading,front),-65536,65536);
    int dx=clamp(k,-29491,29491); // 7 columns, 1.2 m spacing
    // The road widens laterally by 9/8 in chase. Keep the original
    // vehicle width while anchoring it to the real lane.
    int scale=front?center.s:(center.s*8+4)/9;
    int tangent=-((k*scale+32768)>>16);
    int bias=front?0:clamp((scale*73+32768)>>16,0,7); // player pivot, depth attenuated
    cameraSample44[0]=car.frames;cameraSample44[1]=d;
    cameraSample44[2]=heading;cameraSample44[3]=center.x;
    cameraSample44[4]=tangent;cameraSample44[5]=k;
    cameraSample44[6]=center.s;cameraSample44[7]=bias;
    cameraSample44[8]=-999;cameraSample44[12]=center.y;
    int lateral=(mag(dx)*3413+2048)>>12;
    int cell=clamp(lateral>>12,0,5);
    int t=lateral-cell*4096;
    int x0=edge39(p,2*cell,f,t),x1=edge39(p,2*cell+1,f,t);
    if(dx>0){int tmp=x0;x0=-x1;x1=-tmp;}
    int axis=((center.x+8)>>4)-((dx*scale+32768)>>16);
    int left=x0+axis,right=x1+axis;
    // Both local AI and link cars use the native 1:1 perspective scale.
    int top=sample39(p,14,f),bottom=sample39(p,15,f);
    if(((top+16*(horizon+bias))>=164*16)||bottom+16*(horizon+bias)<=0)return;
    int extent=bottom-top;
    // Station indices 0..30 belong to the story drivers, 31..65 to
    // the 35 garage models. Quick and link AE86 both use station bank 31.
    int pivot=front?0:clamp((scale*73+128)>>8,0,7*256);
    drawShared46(k,heading,right-left,extent,tangent,front,id,pivot);
}
#endif
