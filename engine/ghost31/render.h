#ifndef TOUR_GHOST31_RENDER_H
#define TOUR_GHOST31_RENDER_H
// The ghost shares VRAM with the opponent car, never the running car.
// Day alpha is set in upload(), not here: the world is still scanning.
static const u8 ghostTiles31[8][2048] __attribute__((aligned(4)))={
#include "footprint.inc"
};
static unsigned char ghostHidden31,ghostSlope32,ghostShown32,ghostAlpha32;
static void ghostShape32(void){
    if(ghostSlope32!=ghostShown32){
        dma(ghostTiles31[ghostSlope32],VR(0x13800),2048);
        ghostShown32=ghostSlope32;
    }
}
static void ghostSetup31(int seconds);
static void ghostUpload31(void){
    static const u16 inks[2][11]={
        {0x4140,0x59a0,0x69e0,0x7ea0,0x7ee0,0x7f20,0x7f60,0x7fa0,0x7fc0,0x7fe0,0x7fef},
        {0x30c0,0x4120,0x5160,0x5de0,0x6620,0x6a60,0x6ea0,0x72e0,0x7720,0x7b60,0x7fcc}
    };
    ghostShown32=255;ghostSlope32=0;ghostAlpha32=10;ghostShape32();
    for(int i=0;i<11;i++)PEER_PAL29[48+i*16]=inks[!!night][i];
}
typedef struct { int x,y,sc; } GroundPoint31;
// A contact on the same affine road as the tyres. Horizontal projection
// interpolates between adjacent road scan lines, even while cornering.
static GroundPoint31 groundPoint31(int gap,int lateral){
    int view=frontView?2:0;
    gap=clamp(gap,-3*4096,79*4096);
    int idx=(gap>>10)+12,a=depth[idx][view],b=depth[idx+1][view];
    // Keep the stock flat ghost in OFF. For terrain, match section44
    // before converting the contact to the zero-based hill lookup below.
    int y=(horizon+(hillMode1(hills34)==HILLS_OFF1))*256+a+(((b-a)*(gap&1023))>>10);
    int row=clamp(y>>8,horizon+4,158),f=clamp(y-row*256,0,256);
    row-=VERGE_TOP;
    int u=visualX[row]+(((visualX[row+1]-visualX[row])*f)>>8);
    int sc=visualScale[row]+(((visualScale[row+1]-visualScale[row])*f)>>8);
    return (GroundPoint31){u+((lateral*sc)>>12),y-hillCar(y-(horizon+1)*256),sc};
}
static __attribute__((noinline)) void drawGhost31(void){
    if(ghostHidden31||items>=128||!car.frames||(state!=RUN&&state!=PAUSE))return;
    GhostPose31 p;
    if(!ghost31At(car.frames*256u,&p))return;
    int gap=p.s-car.s;
    if(gap<(frontView?256:-1*4096)||gap>42*4096)return;
    ghostAlpha32=frontView?clamp((gap+512)>>10,1,10):10;
    if(night&&frontView&&gap<4096)return;
    // Rear and nose sample their own local road positions. This supplies
    // the shear for the road heading and the current camera yaw. Only
    // body yaw relative to the road tangent remains to apply afterwards.
    GroundPoint31 near=groundPoint31(gap-9953,p.x),far=groundPoint31(gap+9953,p.x);
    if(far.y>=160*256||far.sc<=0||near.sc<=0)return;
    int span=near.y-far.y;
    // Crop to where the projected band can actually be visible. In the
    // bumper view the rear can be far below row 159 at very short gaps.
    if(near.y>160*256 && span>60*256)near.y=far.y+60*256;
    span=clamp(near.y-far.y,384,60*256);
    int sc=clamp(near.sc,96,54*256);
    // Eight offline silhouettes approximate the change of depth across
    // the wheelbase. Upload 2 KiB only on a change of projected shape.
    int ratio=(far.sc*10+sc/2)/sc;
    ghostSlope32=clamp(10-ratio,0,7);
    // Keep the apparent mean width continuous across bucket edges.
    sc=clamp(((sc+far.sc)*10+(20-ghostSlope32)/2)/(20-ghostSlope32),96,54*256);
    int cx=(near.x+far.x+256)>>9;
    int cy=(far.y+(span>>1)+128-((sc*7)>>7))>>8;
    if(cx<-64||cx>=304||cy>191||cy<0||sc<96)return;
    int r=(p.body+(p.body<0?-180:180))/360;
    int sn=sines[r&255],cs=sines[(r+64)&255];
    // Inverse map from pixels to the source's longitudinal (64) and
    // lateral (32) axes. Scale factors are pixels/m in Q8. All products
    // fit signed 32 bits, including the 1.5px minimum along the road.
    int longX=(3371*256+sc/2)/sc,latX=(3657*256+sc/2)/sc;
    int longY=((64<<16)+span/2)/span,latY=(longY*277+128)>>8;
    int shear=clamp(((near.x-far.x)*256)/span,-6144,6144);
    int pa=-(sn*longX>>8),pc=cs*latX>>8;
    int pb=(cs*longY-pa*shear)>>8,pd=(sn*latY-pc*shear)>>8;
    obj[124].d=pa;obj[125].d=clamp(pb,-32767,32767);
    obj[126].d=pc;obj[127].d=clamp(pd,-32767,32767);
    int big=span>=30*256||sc>13*256||mag(near.x-far.x)>24*256;
    Obj *o=obj+items++;
    o->a=0x6100|(big?512:0)|(night?0:0x400)|((cy-(big?32:16))&255);
    o->b=0xc000|(31<<9)|((cx-(big?64:32))&511);
    o->c=448|0x400;
}
#endif
