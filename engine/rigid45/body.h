#ifndef TOUR_BODY45
#define TOUR_BODY45
#include "shape.h"
#include "recip.h"
// The numerators fit below 2^20, 32 <= d <= 2048. The reciprocal
// underestimates the quotient by at most one, corrected on the last line.
static inline unsigned div45(unsigned n,unsigned d){
    unsigned q=(unsigned)(((unsigned long long)n*inv45[d])>>21);
    return q+(n-q*d>=d);
}
// Numerators here are <=8192. Round the denominator upwards first.
// Reducing a large PA or PD to a table index cannot overshoot.
static inline int radius45(unsigned n,unsigned d){
    unsigned q=d<=2048?(n*inv45[d]>>21):(n*inv45[(d+15)>>4]>>25);
    return (int)(q+(n-q*d>=d));
}
static inline int factor45(unsigned pixels,unsigned extent,int scaled){
    unsigned n=scaled?((pixels<<12)*20u+(21*extent>>1))/21u:
                      (pixels<<12)+(extent>>1);
    return div45(n,extent);
}
// The near/far sides are slices of one body. Restore the pre-normalisation
// aspect for each discrete render, then use only ONE perspective magnification.
// Height is in 1/16 px before the optional 21/20 enlargement.
typedef struct { int w,h,pa,pd,foot; } Body45;
static inline Body45 rigid45(int aspect,int extent,int height,int scaled,int tw,int th){
    // Q12 width/height, common near clipping in both axes.
    int H=clamp(height,32,960);
    // Fit a single zoom to the two projected extents (arithmetic mean
    // of the candidate scales). Stay within 1/16 of the depth estimate.
    int fromWidth=(clamp(extent,0,2000)*4096+(aspect>>1))/aspect;
    int gain=clamp((fromWidth-H)/2,-(H>>4),H>>4);
    H=clamp(H+gain,32,960);
    int W=clamp((aspect*H+2048)>>12,32,4095);
    int max=tw==120?2000:1984;
    if(W>max){
        H=(max*4096+(aspect>>1))/aspect;
        W=max;
    }
    int pa=factor45(tw,W,scaled);
    int pd=factor45(th,H,scaled);
    int foot=1+radius45((th<<7)-1,pd);
    return (Body45){(W+8)>>4,(H+8)>>4,pa,pd,foot};
}
static inline int angleIndex45(int pose){
    static const u8 level[17]={8,7,6,8,7,6,5,5,0,4,3,2,1,1,2,3,4};
    return level[pose];
}
static inline int view45(int view){
    // The 53 ray samples now choose 17 real views only. Neither hinge nor
    // suspension may change the wheelbase within one of those views.
    int n=(mag(view-26)+1)/3;
    n=clamp(n,0,8);
    return view<26?26-3*n:26+3*n;
}
#ifndef SHARED46
static __attribute__((noinline)) void drawBody45(int cx,int base,Body45 body,int view){
    if(items>126)return;
    int pose=master43[view];
    int pa=body.pa,pd=body.pd;
    int a=radius45(8192,pa),b=a+(a*pa!=8192);
    int pitch=clamp(lean43.p,-1280,1280);
    int tilt=clamp(lean43.r,-1024,1024);
    int slant=tilt-(((view-26)*pitch)>>5);
    int span=b+a;
    int dy=body.h<12?0:clamp(rnd(slant*span,14),-3,3);
    int pc=dy?(-dy*pd+(dy>0?-(span>>1):span>>1))/span:0;
    // One rigid translation for pitch, and one continuous roll slope.
    int rise=clamp(rnd(pitch*body.h,16),-1,1);
    int top=base-body.foot-rise-(dy>>1);
    int large=pa<256||pd<256,radius=large?64:32;
    matrix(31,pa);
    obj[126].d=pc;
    obj[127].d=pd;
    for(int half=0;half<2;++half){
        int mid=cx+(half?a:-b);
        if(mid+b<=0||mid-a>=240)continue;
        Obj *o=obj+items++;
        o->a=0x0100|(large?512:0)|((top+(half?dy:0)-radius)&255);
        o->b=0xc000|(31<<9)|((mid-radius)&511);
        o->c=(bank40()<<12)|0x400|(384+64*half);
    }
    motion41.key=key41(pose,body.w,body.h);
    rival.pose=pose;
    prepareRival30();
}
#endif

#endif
