#ifndef TOUR_SIGHT44_H
#define TOUR_SIGHT44_H
#include "fit.h"
// All road rows are filled before rivalDraw39. Q8 pixels and pixels per metre.
// road lens[r] is the (r+1)-th visible row below the horizon. An actor
// radius, rear bumper displacement or an additional scanline here biases yaw.
typedef struct { int x,s,y; } Ground44;
static volatile int cameraSample44[13];
static __attribute__((noinline)) Ground44 section44(int d,int x,int v){
    int z=clamp(d,-12288,79*4096);
    int k=(z>>10)+12;
    int a=depth[k][v],b=depth[k+1][v];
    int y=horizon*256+a+(((b-a)*(z&1023))>>10);
    int row=clamp(y>>8,horizon+4,158);
    int f=clamp(y-256*row,0,256);
    row-=VERGE_TOP;
    int s=visualScale[row]+(((visualScale[row+1]-visualScale[row])*f)>>8);
    int u=visualX[row]+(((visualX[row+1]-visualX[row])*f)>>8);
    return (Ground44){u+((x*s)>>12),s,y};
}
// In one local straight segment the image satisfies x = vanishingX + K*scale.
// Fit K from a chord through the axle centres. This removes the camera pan
// once, including the near taper. Extrapolate only the direction off-screen.
static __attribute__((noinline)) int lateral44(Ground44 center,int d,int heading,int front){
    int delta=clamp(heading,-9472,9472);
    int h=(delta*393+512)>>10;  // 1.375m * heading in radians, Q12
    Ground44 n=section44(d-5632,rival.x-h,2*front);
    Ground44 f=section44(d+5632,rival.x+h,2*front);
    int drop=n.s-f.s;
    if(drop>=18 && n.y<=159*256 && f.y>=(horizon+4)*256){
        return (n.x-f.x)*4096/drop;
    }
    // Close overtake or distant bend. The clipped road cannot recover both
    // end points, so use the wrapped local road heading and centre ray.
    int turn=((yaw43(rival.s)-yaw43(car.s)+4096)&8191)-4096;
    int a=turn*45+4*(delta-(front?car.path:lookYaw));
    int offset=((center.x-120*256+8)>>4)-((a*(front?603:567))>>14);
    int k=clamp(offset,-16000,16000)*65536/clamp(center.s,1,32767);
    if(drop>=18 && f.y>=(horizon+4)*256 && n.y<=159*256+1024){
        int w=n.y-159*256;
        int q=(n.x-f.x)*4096/drop;
        return q+(((clamp(k-q,-65535,65535))*w)>>10);
    }
    return k;
}
#endif
