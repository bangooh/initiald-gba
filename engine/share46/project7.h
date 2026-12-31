#ifndef RIVAL_PROJECTION7_H
#define RIVAL_PROJECTION7_H
#include "wheel7.h"
#ifndef INDEX7
#define INDEX7(i) (i)
#endif
// Relative to the shared W5 optical canvas. 1.75, 4.4, 9.4 m ahead,
// plus +/-26.565 degree lateral samples at 4.4 m. The signs are for
// a car pointing left on the screen. Mirror PC only after blending.
typedef struct { int pa,pd,body,end; } Plane7;
static __attribute__((noinline)) Plane7 project7(int q,int model,int pd,int depth,int pc,int oldEnd){
    const signed char (*v)[4]=wheel7[INDEX7(model*27+mag(q))];
    int sign=q>0?-1:1;
    int beta=sign*bearing7;
    int side=clamp((mag(beta)*77+1024)>>11,0,256);
    int t,fade=256;
    const signed char *a,*b,*lateral=v[beta>=0?3:4];
    if(depth<18022){
        a=v[0];b=v[1];
        t=clamp(((depth-7168)*1546+32768)>>16,0,256);
        fade=clamp((depth*2341+32768)>>16,0,256);
        side=(side*(128+(t>>1))+128)>>8;
    }else{
        a=v[1];b=v[2];
        t=clamp(((depth-18022)*819+32768)>>16,0,256);
        if(depth>38502){
            fade=clamp((71270-depth+64)>>7,0,256);
            // chooseView51 disables bearing at 15 m. Match the W5 blend.
            side=(side*clamp(((61440-depth)*731+32768)>>16,0,256)+128)>>8;
        }
    }
    // Q8 deltas, all variables fit signed 32 bits even on a distant car.
    // The magnification offsets are Q7, the two vertical shears Q8.
    int c[4];
    for(int j=0;j<4;j++){
        int w=a[j]*256+(b[j]-a[j])*t+(lateral[j]-v[1][j])*side;
        c[j]=(w*pd+32768)>>16;
    }
    Plane7 out={
        pd+((c[0]*fade+64)>>7),pd+((c[1]*fade+64)>>7),
        pc+(((sign*c[2]-pc)*fade+128)>>8),
        oldEnd+(((sign*c[3]-oldEnd)*fade+128)>>8)};
    // This correction never promotes a distant sprite through 1:1.
    if(out.pa<256)out.pa=256;
    if(out.pd<256)out.pd=256;
    return out;
}
// Keep the same lookup bounds as div45, also for the smallest far sprites.
static inline int inverse7(int d){
    return d<=2048?(int)div45(65536,d):
           d<=4096?(int)div45(32768,(d+1)>>1):(int)div45(16384,(d+3)>>2);
}
#endif

