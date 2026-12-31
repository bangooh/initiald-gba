#ifndef TOUR_VIEW51
#define TOUR_VIEW51
#include "mean51.h"
#include "zoom.h"
// Screen right is positive, z points away from the chase camera.
// Use the same road stations and lens offsets as camera39.
static inline int bearingAngle51(int x,int z){
    int a=mag(x);
    int v=a<=z?bearing51[ratioW5(a*512+z/2,z)]:23040-bearing51[ratioW5(z*512+a/2,a)];
    return x<0?-v:v;
}
static int bearing7;
static __attribute__((noinline)) int chooseView51(int k,int heading,int ray,int front,int id,int *depth){
    (void)k;int distance=*depth;
    int cam=front?car.path:lookYaw;
    int turn=((yaw43(rival.s)-yaw43(car.s)+4096)&8191)-4096;
    int roadYaw=clamp(rnd(turn*45,2),-23040,23040);
    int yaw=heading-cam+roadYaw;
    int dx=rival.x-car.x;
    int fade=clamp((distance-7*4096)>>7,0,256);
    int lateral=0;
    if(!front && fade<256){
        // Centre-to-centre displacement in the local tangent frame. Rotate
        // the short road chord at its midpoint before projection.
        int s=sine12(roadYaw/2-cam),c=sine12(23040-roadYaw/2+cam);
        int x=rnd((long long)dx*sine12(23040-cam)+(long long)distance*s,15);
        int z=rnd((long long)dx*sine12(cam)+(long long)distance*c,15);
        *depth=z+rnd((distance-z)*fade,8);
        lateral=bearingAngle51(x,clamp(18842+z,4096,96*4096));
    }
    // D*tan(theta) represents the longitudinal ray. The road's chase
    // lens scales transversal offsets by 9/8; undo that on the ray.
    // Let the camera contribute to angle selection, never to a shear.
    // R80: project the car's *heading* into the available yaw range
    // first, then subtract the bearing of its centre in the same 3D
    // camera. A saturated chord alone can show the wrong flank for
    // the entire duration of a pass across the screen.
    if(front)lateral=bearingAngle51(cameraSample44[3]-120*256,34539);
    int relative=front?cameraSample44[5]-lateral:
                       clamp(yaw,-26*360,26*360)-lateral;
    if(fade&&!front){
        int far=bearingAngle51(ray,front?2159:1806);
        relative+=rnd((far-relative)*fade,8);
    }
    bearing7=lateral;
    int view=playerPose51(relative);
    int key=id+1+front*128;
    unsigned now=(unsigned)car.frames;
    if(last45.key==key && now-last45.tick<=1 &&
       mag(relative-(last45.view-26)*360)<228)view=last45.view;
    last45.tick=now;last45.key=key;last45.view=view;
    return view;
}
// Reuse the driver's suspension sensitivities. Apply their mean once at
// the body anchor so every sprite uses an unchanged player tile.
static inline int motion51(int model,int pose,int z,int front){
    if(state!=RUN)return 0;
    int p=clamp(lean43.p-(front?0:(ride42.camP+128)>>8),-650,650);
    int r=clamp(lean43.r-(front?0:(ride42.camR+128)>>8),-1100,1100);
    const signed char *s=motionSlope51[model][pose];
    return clamp(rnd((p*s[0]+r*s[1])*z,14),-256,256);
}
#endif
