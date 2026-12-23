// Project the existing four-corner contact state into the chase sprite.
// No writes to the integrator, camera road transform, rivals or save data.
#ifndef TOUR_RIDE42_H
#define TOUR_RIDE42_H
#include "../build/plate_names.h"
extern const signed char surfaces42[256][3];
extern const u16 columns42[35][53];
extern const u8 strip42[];
typedef struct { u32 a,b; } Scan42;
#ifndef CANVAS42
#define CANVAS42 ((Scan42*)0x03000000)
#endif
static struct {
    int camP,camR,p,r,valid,frame,position;
    int ip,ir;
    unsigned active;
    Scan42 saved[16][2];
    signed char shift[16];
    u8 cut[16];
} ride42;
static inline int tilt42(int diff,int reciprocal,int min,int max){
    // asin(x) at the source's small allowed angles, in Q14 radians.
    int x=clamp((int)(((long long)diff*reciprocal+512)>>10),min,max);
    return clamp(x+(int)((((long long)x*x*x)*10923)>>44),min,max);
}
static __attribute__((noinline)) void follow42(int frontView){
    if(state!=RUN||car.frames<=0){
        if(state==COUNT || state==MENU)ride42.valid=0;
        ride42.p=ride42.r=0;
        return;
    }
    if(ride42.valid && ride42.frame==car.frames)return;
    int fresh=!ride42.valid || car.frames<ride42.frame;
    if(fresh){
        const GripShape21 *g=&shapes21[drivingModel20];
        int wheelbase=g->front-g->rear,track=g->halfTrack+g->rearTrack;
        ride42.ip=((1<<24)+wheelbase/2)/wheelbase;
        ride42.ir=((1<<24)+track/2)/track;
    }
    int p=tilt42(car.pitch,ride42.ip,-4640,4588);
    int r=tilt42(car.roll,ride42.ir,-1199,1147);
    // The camera follows the body anchor, so a common height cancels.
    // Native response=30: (2 * target + 29 * history) / 31.
    int snap=fresh || frontView || mag(car.s-ride42.position)>10*4096;
    if(snap){ride42.camP=p*256;ride42.camR=r*256;}
    else{
        ride42.camP+=((p*256-ride42.camP)*2)/31;
        ride42.camR+=((r*256-ride42.camR)*2)/31;
    }
    ride42.p=clamp(p-((ride42.camP+128)>>8),-650,650);
    ride42.r=clamp(r-((ride42.camR+128)>>8),-1100,1100);
    ride42.valid=1;ride42.position=car.s;ride42.frame=car.frames;
}
// Rows 0..63 are four 64x32 sprites, arranged 2 by 2.
// In each 8-pixel column the upper body moves and the foot stays fixed.
// Save any lost lower rows before compression. Undo exactly on a cache hit.
static inline Scan42 *row42(unsigned col,unsigned y){
    return CANVAS42+(((y>>5)*512)+((col>>3)*256)+((col&7)*8)+(((y>>3)&3)*64)+(y&7));
}
// Move complete tiles in fixed-size groups. The saved carry crosses the
// noncontiguous 8x8 tiles, including the boundary between the two OBJ rows.

#ifdef __arm__
#include "step43.h"
#else
static __attribute__((noinline)) void shift42(int col,int cut,int amount,int restore){
    Scan42 *saved=ride42.saved[col];
    Scan42 zero={0,0};
    unsigned tiles=(unsigned)cut>>3,tail=cut&7;
    Scan42 *end=row42(col,cut-tail);
    int up=(amount<0)^restore;
    if(up){
        Scan42 a=restore?saved[0]:*row42(col,cut-1);
        if(mag(amount)==1){
            for(int j=(int)tail-1;j>=0;j--){Scan42 c=end[j];end[j]=a;a=c;}
            for(int t=(int)tiles-1;t>=0;t--){
                Scan42 *p=row42(col,t*8);
                Scan42 c=p[0];
                for(int j=0;j<7;j++)p[j]=p[j+1];
                p[7]=a;a=c;
            }
        }else{
            Scan42 b=restore?saved[1]:a;
            for(int j=(int)tail-1;j>=0;j--){Scan42 c=end[j];end[j]=b;b=a;a=c;}
            for(int t=(int)tiles-1;t>=0;t--){
                Scan42 *p=row42(col,t*8);
                Scan42 c=p[0],d=p[1];
                for(int j=0;j<6;j++)p[j]=p[j+2];
                p[6]=a;p[7]=b;a=c;b=d;
            }
        }
    }else{
        Scan42 a=zero,b=zero;
        if(mag(amount)==1){
            for(unsigned t=0;t<tiles;t++){
                Scan42 *p=row42(col,t*8);
                Scan42 c=p[7];
                for(int j=7;j>0;j--)p[j]=p[j-1];
                p[0]=a;a=c;
            }
            for(unsigned j=0;j<tail;j++){Scan42 c=end[j];end[j]=a;a=c;}
            if(!restore)saved[0]=a;
        }else{
            for(unsigned t=0;t<tiles;t++){
                Scan42 *p=row42(col,t*8);
                Scan42 c=p[6],d=p[7];
                for(int j=7;j>=2;j--)p[j]=p[j-2];
                p[0]=a;p[1]=b;a=c;b=d;
            }
            for(unsigned j=0;j<tail;j++){Scan42 c=end[j];end[j]=a;a=b;b=c;}
            if(!restore){saved[0]=a;saved[1]=b;}
        }
    }
}
#endif
// Return true whenever the display needs DMA even though the body artwork
// did not change. A fresh decode overwrites the whole cached canvas.
static __attribute__((noinline)) int plan42(int model,int pose,int same,int redraw){
    int changed=0;
    if(!ride42.active && (mag(ride42.p)*112+mag(ride42.r)*36)<8192)return 0;
    const u8 *map=strip42+columns42[model][pose];
    int begin=*map&15,end=begin+(*map>>4);
    ++map;
    // The plate spans two or three OBJ columns. Follow its centre as one
    // piece. If the body seam would cut it, leave the entire plate on the
    // lower side of the seam. Allow for tilt and two rows of travel.
    const u8 *plate=platePos[model][pose];
    int left=(plate[0]-8)>>3,right=(plate[0]+7)>>3;
    int top=plate[1]-7;
    const signed char *centre=surfaces42[map[(plate[0]>>3)-begin]];
    int travel=ride42.p*centre[1]+ride42.r*centre[2];
    int pin=0;
    for(int col=left;col<=right;col++)
        if(surfaces42[map[col-begin]][0]<top+16)pin=1;
    unsigned mask=same?ride42.active:0;
    for(int j=begin;j<=end;j++){
        int before=mask&(1u<<j)?ride42.shift[j]:0;
        const signed char *v=surfaces42[*map++];
        int inPlate=j>=left && j<=right;
        int d=inPlate ? travel : ride42.p*v[1]+ride42.r*v[2];
        int after=clamp((d+8192)>>14,-2,2);
        // Hysteresis of 1/8 px around each pixel boundary.
        if(same && mag(d-before*16384)<10240)after=before;
        if(same && before==after && !redraw)continue;
        if(before && same)shift42(j,ride42.cut[j],before,1);
        if(after)mask|=1u<<j;else mask&=~(1u<<j);
        ride42.shift[j]=after;
        int cut=v[0];
        if(inPlate && pin && cut>top)cut=top;
        ride42.cut[j]=(u8)cut;
        if(!redraw && after)shift42(j,cut,after,0);
        changed|=before!=after;
    }
    ride42.active=mask;
    return changed;
}
static __attribute__((noinline)) void finish42(void){
    if(!ride42.active)return;
    for(int i=0;i<16;i++)if(ride42.active&(1u<<i))shift42(i,ride42.cut[i],ride42.shift[i],0);
}
#endif
