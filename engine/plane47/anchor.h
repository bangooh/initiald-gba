#ifndef TOUR_ANCHOR47
#define TOUR_ANCHOR47
#include "pivots.h"
typedef struct {int x,y,frontY,rearY,rearRow,frontRow;} Pos47;
// GROUND081: common translation from the two projected contacts, Q8 px.
// No change to affine scale, camera pivot, fixed-point tilt or suspension.
static inline int settle81(int base,int f,int r,int rearRow,int depth){
    int df=f-base,dr=r-base;
    // Do not trade a smaller rear error for a larger front error or vice
    // versa. Only use the overlap of both residuals, capped at two rows.
    int aim=df>0?clamp(dr,0,df):clamp(dr,df,0);
    if(!aim)return base;
    // Deep passes can put the rear wheel well below the LCD. Suppress its
    // correction as it leaves, and fade both ends of the Q12 depth window.
    int visible=clamp((168*256-rearRow)>>4,0,256);
    int weight=depth< -4096?clamp((depth+8192)>>4,0,256):
                              clamp((8192-depth)>>5,0,256);
    // Around the inverse-scale floor, increase upward correction gradually
    // so the tail does not leap as the car draws ahead.
    if(aim<0){
        int rise=clamp((depth+2048)>>4,32,256);
        if(weight>rise)weight=rise;
    }
    return base+rnd(clamp(aim,-512,512)*rnd(weight*visible,8),8);
}

// Transform a tyre out of the player view and onto its own road row.
// The main and outer plane share horizontal and vertical magnification.
// Only the cross-slope differs and both pass through the same joining edge.
static inline int incline47(int x,int line,int nearSide,int hinge,int hand){
    int v=hand*(x-hinge);
    return line*x+(v>0?(nearSide-line)*(x-hinge):0);
}
static __attribute__((noinline)) Pos47 anchor47(int model,int q,int k,int yaw,
                int view,int zoomX,int zoom,int line,int side,int edge,int core,int level){
    int t=clamp(mag(k)>>4,0,256);
    int hand=q<0?-1:1;
    // Move the anchor smoothly through the midpoint for a head-on view.
    t=clamp(t,0,mag(q)*64);
    const Patch47 *p=pivot47[model][mag(q)];
    const GripShape21 *g=shapes21+model;
    int d=rival.s-car.s;
    Pos47 result={0};
    int firstFootY=0;
    for(int i=0;i<2;i++){
        int longitudinal=i?g->rear:g->front;
        int across=hand*((t*(i?g->rearTrack:g->halfTrack)+128)>>8);
        int shift=rnd(longitudinal*yaw*9,17);
        Ground44 foot=section44(d+longitudinal-rnd(across*yaw*9,17),
                                 rival.x+across+shift,2*view);
        int u=1024+hand*(p[i].u+((p[i].du*t+128)>>8));
        int v=p[i].v+((p[i].dv*t+128)>>8);
        int ax=((u-core*16)*zoomX+8)>>4;
        int ay=((v-level*16)*zoom+8)>>4;
        int x=foot.x-ax;
        int y=foot.y-ay;
        // GROUND081: use the same outboard half-plane as the OBJ split.
        if(!view){
            int contact=y-rnd(incline47(ax,line,side,edge*256,-hand),14);
            if(!i)result.frontY=contact;
            else{result.rearY=contact;result.rearRow=foot.y;}
        }
        if(!i){firstFootY=foot.y;result.x=x;result.y=y;}
        else{
            // Taper from the visible front contact when the rear runs off
            // the bottom of the screen. A fade tied to the rapidly receding
            // rear projection can make the body reverse during a close pass.
            int bound=clamp((horizon+(view?41:48))*256-firstFootY,0,12*256);
            result.x+=rnd(clamp(x-result.x,-bound,bound),1);
            result.y+=rnd(clamp(y-result.y,-bound,bound),1);
        }
    }
    result.frontRow=firstFootY;
    return result;
}
#endif
