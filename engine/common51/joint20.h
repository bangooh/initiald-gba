#ifndef P20_JOINT
#define P20_JOINT
#include "table20.h"
// All input angles are Q8 degrees. A full turn folds onto the
// mirrored support domain [0,180]. No rounding to the 53 art poses.
static inline int wrap20(int angle){
    int a=mag(angle)%92160;
    if(a>46080)a-=92160;
    return angle<0?-a:a;
}
// Five inverse range knots: infinity, 12, 6, 4.8, 4 metres.
// One bilinear read. Return Q9 from either Q6 horizontal or Q7 vertical.
static inline int interp20(const u8 *base,int stride,int angle,int t,int high){
    int at=t>512?2*t-512:t;
    int j=at>=1024?3:at>>8;
    int f=at-(j<<8),g=angle&255;
    const u8 *p=base+stride*((angle>>8)*5+j);
    int a=(p[0]<<8)+(p[stride]-p[0])*f;
    int b=(p[5*stride]<<8)+(p[6*stride]-p[5*stride])*f;
    int v=(a<<8)+(b-a)*g;
    return high?(v+8192)>>14:(v+4096)>>13;
}
// Lens f=112.85421. Q9 metres -> Q4 pixels with a Q12 denominator.
// Scale both operands to keep the reciprocal index bounded.
static inline int pixels20(int q,int denom){
    int d=clamp(denom,4096,96*4096);
    int shift=d<65536?5:d<131072?6:8;
    unsigned k=(d+(1<<(shift-1)))>>shift;
    return div45(((q*14445)>>shift)+(k>>1),k);
}
static __attribute__((noinline)) int joint20(int model,int yaw,int beta,int Z){
    int alpha=wrap20(yaw-beta);
    int w=clamp((mag(alpha)*4+7)/15,0,48*256-1);
    int h=clamp((mag(wrap20(yaw))*8+22)/45,0,32*256-1);
    int sb=sine12(beta),cb=sine12(23040-beta);
    int tz=Z<131072?div45(196608,(Z+32)>>6):div45(49152,(Z+128)>>8);
    int tr=(tz*cb+16384)>>15;
    const u8 *p=(const u8 *)&edge20[model];
    int l=interp20(p+(alpha<0),2,w,tr,0);
    int r=interp20(p+(alpha>=0),2,w,tr,0);
    int high=interp20((const u8 *)&high20[model],1,h,tz,1);
    // Transform radial supports back into the camera plane. A left
    // and a right edge do not share a perspective denominator.
    int zs=((Z>>3)*cb+2048)>>12;
    int sc=(sb*cb+16384)>>15;
    int width=pixels20(l,zs+((l*sc+2048)>>12))+pixels20(r,zs-((r*sc+2048)>>12));
    int height=pixels20(high,Z-8192);
    return width|(height<<16);
}
#endif
