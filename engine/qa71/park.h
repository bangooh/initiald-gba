#include "limits.h"
// R71. Keep the R70 road sample for every parked vehicle. Extend the
// silhouette up and sideways, never offset the entire car vertically.
// 32..64 are the same Q5 scale keys used for the compact trees.
// Once the scanline budget has forced a car back to native size,
// keep it there through the rest of this pass. No blink out and back
// when adjoining frames have different numbers of foreground objects.
// limits.py verifies slot uniqueness in each camera's visible depth.
static u32 hold71[64];
static u8 pendingCar71[116];
static inline u32 stamp71(void){
    return ((u32)frame<<6) | (courseId<<1) | frontView;
}
static __attribute__((noinline)) void parked71(int type,int x,int foot,int height,int flip,int tall,int record){
    const Shape *s=signShapes[type];
    int w=s->w,h=s->h;
    if(items>=116 || x<=-w || x>=240+w)return;
    unsigned slot=record&63;
    if(hold71[slot]==stamp71() && frame){
        hold71[slot]+=64;
        shape(type,x,foot,height,flip);
        return;
    }
    int edge=mag(x-120)-48;
    // Limit by BOTH actual perspective and distance into the outer band.
    // Ease into the extension without a time history or a pop on view change.
    int extra=(height-h)<<(h==16?1:2);
    // Match scale steps to the movement of the contact row. A lateral
    // edge-only curve can jump two roof pixels while the tyre stays still.
    int delta=foot-1-horizon-limit71[frontView*2+(h==16)][tall&31];
    int growth=delta*(h==16?2:4)-1;
    if(growth<extra)extra=growth;
    int side=(edge+1)>>1;
    int rate=32+clamp(extra<side?extra:side,0,32);
    if(rate==32){shape(type,x,foot,height,flip);return;}
    // For inverse70[rate]=floor(8192/rate), the open lower bound
    // ceil(128*h / inverse70[rate]) is exact for each of the two shapes.
    int bottom=(rate>>(h==16?2:3))+(rate<64);
    int radius=(rate>>(h==16?1:2))+(rate<64);
    if(x<=-radius || x>=240+radius)return;
    // A sign may relocate the OAM slot before commit. The request index stays stable.
    pendingCar71[stretchCount70]=slot;
    Stretch70 *q=stretch70+stretchCount70++;
    q->slot=items;q->rate=rate+(flip<<7);
    Obj *o=obj+items++;
    o->a=((foot-h-bottom)&255)|0x4300;
    o->b=((x-w-flip)&511)|(h==16?0x8000:0);
    o->c=s->attr;
}
