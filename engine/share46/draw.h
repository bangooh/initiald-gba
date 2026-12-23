#ifndef SHARED46
#define SHARED46
#include "../rigid45/body.h"
#include "../sight44/road.h"
#include "../color46/body46.h"
#include "../color46/spin46.h"
#include "layout46.h"
#include "upload46.h"
#include "angle.h"
#include "../common51/pose.h"
#include "clear46.h"
#include "tire46.h"
#include "../color46/plate/plate46.h"
static inline void peerPaint29(volatile u16*,unsigned,unsigned,unsigned);
static unsigned peerColor54;
// The course tile staging area is free after loadArt, except for gauge data.
// Leave both the player's 10 KiB canvas and the road/credits scratch intact.
#define canvas46 (objectImage+3072)
_Static_assert(sizeof(objectImage)>=3072+10240,"rival canvas");
static FAST void clear46(const u16 *list,u8 *dst){
    __asm__ volatile(
        "mov r0,#0\n\tmov r1,#0\n\tmov r2,#0\n\tmov r3,#0\n\t"
        "1: ldrh r4,[%0],#2\n\t"
        "movs r5,r4,lsr #10\n\tbeq 3f\n\t"
        "mov r4,r4,lsl #22\n\tadd r4,%1,r4,lsr #18\n\t"
        "2: stmia r4!,{r0-r3}\n\tsubs r5,r5,#1\n\tbne 2b\n\tb 1b\n\t3:"
        : "+&r"(list) : "r"(dst) : "r0","r1","r2","r3","r4","r5","cc","memory");
}
extern const u32 lightRuns48[];
// Each nonzero byte names a frequent (pixel delta, old palette index).
// 255 carries the literal pair. Restore the exact previous lamp pixels.
static FAST __attribute__((naked)) void repair48(u8 *dst,const u8 *p,const u16 *lut){
    __asm__ volatile(
        "sub r0,r0,#1\n"
        "1: ldrb r3,[r1],#1\n"
        "cmp r3,#0\n"
        "bxeq lr\n"
        "cmp r3,#255\n"
        "movne r3,r3,lsl #1\n"
        "ldrhne r3,[r2,r3]\n"
        "ldrbeq r3,[r1],#1\n"
        "ldrbeq r12,[r1],#1\n"
        "orreq r3,r3,r12,lsl #8\n"
        "and r12,r3,#255\n"
        "add r0,r0,r12\n"
        "mov r3,r3,lsr #8\n"
        "cmp r3,#255\n"
        "strbne r3,[r0]\n"
        "b 1b\n"
    );
}
static inline void restore46(int model,int pose){
    const u16 *lut=(const u16*)(lightRuns48+1855);
    const u8 *p=(const u8*)(lut+255)+lightRuns48[model*53+pose];
    repair48(canvas46,p,lut);
}
static __attribute__((noinline)) void decode46(int model,int pose,int lock,int lights){
    clear46(clearRuns46+clearOffset46[model*53+pose],canvas46);
    bodyShared46(playerArt20+playerPose20[model][pose],rivalWords46,rivalQuad46,canvas46);
    applyBody46(model,pose,lock,lights,canvas46);
    if(mode19!=QUICK && mode19!=LINK_VS29)plate46(preset43(),pose,canvas46);
}
static inline void paint46(volatile u16 *pal,int preset,unsigned lights){
    peerPaint29(pal,model43[preset],(preset==24||preset==28)?3:0,lights);
    if(mode19==QUICK){
        static const u8 gold[]={25,25,26,27,28,38,5,4};
        for(int i=0;i<8;i++)pal[48+16*i]=pal[gold[i]];
    }
}
static __attribute__((noinline)) void copyRival30(void){
    int model=rivalModel54();
    if(!((rival.shown^tag41())&~(1023<<8))){
        const u32 *ops=tire46+tireOffset46[model][rival.pose];
        for(;;){
            unsigned cmd=*ops++;
            if(!cmd)break;
            dma(canvas46+64*(cmd&255),VR(0x10000+64*((cmd>>8)&255)),(cmd>>16)*64);
        }
        return;
    }
    const u16 *p=upload46+offset46[layout46[model][rival.pose].key];
    unsigned dest=0x13000;
    for(;;){
        unsigned v=*p++;
        if(!v)break;
        unsigned len=(v>>8)<<6;
        dma(canvas46+((v&255)<<6),VR(dest),len);
        dest+=len;
        if(dest==0x14000)dest=0x11e00;
    }
    volatile u16 *pal=(volatile u16*)0x05000200;
    if(mode19==LINK_VS29)peerPaint29(pal,model,peerColor54,rival.lamps);
    else paint46(pal,preset43(),rival.lamps|(!!night<<1));
}
static __attribute__((noinline)) void prepare46(int model,int pose,int hold){
    int lock=steer51();
    SpinPair25 spin={0};
    if(hold)lock=((rival.shown>>18)&31)-8;
    unsigned phase=chooseSpin46(model,pose,lock,motion41.front,&spin)&31;
    if(spin.rear)phase|=spinPhase25(motion41.rear,SPIN_REAR25)<<5;
    motion41.key=(int)phase+((lock+8)<<10);
    rival.pose=pose;
    int next=tag41();
    if(rival.shown==next)return;
    int fresh=(rival.shown^next)&~(1023<<8);
    unsigned prior=fresh?0:((unsigned)rival.shown>>8)&1023;
    if(fresh){
        if(fresh&~192)decode46(model,pose,lock,(next>>6)&3);
        else{
            unsigned old=((unsigned)rival.shown>>8)&1023;
            if(old)applySpin46(model,canvas46,spin,0,old);
            restore46(model,pose);
            applyBody46(model,pose,lock,(next>>6)&3,canvas46);
            if(mode19!=QUICK && mode19!=LINK_VS29)plate46(preset43(),pose,canvas46);
        }
    }
    if(phase!=prior)applySpin46(model,canvas46,spin,phase,prior);
}
// R51 projection for every road segment. Both modes keep the R54 vehicle state.
#include "../plane47/anchor.h"
#include "../common51/view.h"
#include "../level56/straight.h"
#include "../width57/rear.h"
static __attribute__((noinline)) void drawShared46(int k,int heading,int width,int height,
                                                     int ray,int front,int id,int pivot){
    int distance=rival.s-car.s;
    int depth=distance;
    unsigned dt=(unsigned)car.frames-last45.tick;
    int gap=last45.key!=id+1+front*128 || dt>1;
    int pose=chooseView51(k,heading,ray,front,id,&depth);
    // On busy frames hold a nearby image. Only the source pose and
    // steering pixels may wait. Wheel phases and placement stay live.
    static int held46;
    int prev=rival.shown&63;
    int line=LINE;
    int step=steer51();
    // Decode on the next lower-load frame while the player also turns.
    int changed=pose!=prev || ((rival.shown>>18)&31)!=step+8;
    int late=LINE;
    int tight=line>=58 || (dirty && line>=48 && copyCycles>=365) ||
              (late>=60 && late<160);
    // At link speed a second physics solver and the serial transaction
    // share this frame. Take a nearby cached view a little earlier.
    int link=mode19==LINK_VS29;
    // At GO the counter and both cars may all change on the same tick.
    // Keep the cached steering inset for this refresh if the body hasn't
    // moved. Axle phases, location and brake lights still update now.
    // Weather, headlights and scenery still need to be drawn after both
    // cars. The IWRAM snow pass has a different budget. The counters
    // below affect only the displayed yaw and steering inset.
    int threshold=courseId>=16?59:56;
    if(link)tight=(late>=(held46>=2?threshold:44) && late<160) ||
                (car.frames==1 && pose==prev);
    int hold=(!front||link) && changed && rival.shown>=0 && mag(pose-prev)<=((link && courseId<16)?6:4) &&
             line<160 && (tight || (line>=54 && held46<3) ||
             (dirty && line>=42 && copyCycles>=460 && !held46));
    held46=hold?held46+1:0;
    if(hold)pose=prev;
    int model=rivalModel54();
    const Layout46 *image=&layout46[model][pose];
    const Parts46 *p=&parts46[image->key];
    if(items+p->count>128)return;
    int w=image->x1-image->x0+1,h=image->y1-image->y0+1;
    int q=pose-26;
    int pd;
    if(!front)pd=zoom51(depth,id,model);
    else{
        int H=clamp(height,32,960);
        int fromWidth=(clamp(width,0,2000)*h+(w>>1))/w;
        H=clamp(H+clamp((fromWidth-H)/2,-(H>>4),H>>4),32,960);
        // R69 readability adjustment, after the original projected extent.
        // No change through 5 m. Ease up to 15% at 9 m and 20% at 17 m.
        // One uniform scale before the width cap and tyre anchor.
        int mid69=clamp(distance-5*4096,0,4*4096);
        int far69=clamp(distance-9*4096,0,8*4096);
        int gain69=(mid69*1228+far69*205+16384)>>15; // Q12
        H=clamp(H+((H*gain69+2048)>>12),32,960);
        if(w*H>1984*h)H=1984*h/w;
        pd=clamp(factor45(h,H,0),128,30000);
    }
    // R71. Fade in on the outer road, before the body reaches the
    // edge. Use the centre of the 3D car, never the clipped OBJ bounds.
    int flank=clamp((mag(cameraSample44[3]-120*256)-40*256)>>5,0,256);
    if(flank){
        if(front){
            flank=(flank*clamp((9*4096+1024-distance)>>5,0,256)+128)>>8;
            // Continue the zoom as the near axle plane recedes below
            // the screen. Leave headroom in every affine double-size box.
            int close=clamp((4*4096-distance)>>4,0,256);
            pd-=rnd(clamp(pd-148,0,88)*close*flank,16);
        }else if(pd==minPd51[model]){
            // R51 uses 28 inverse-scale units per half metre, ~74 Q12 units each.
            int close=clamp(((pd-256)*74-depth)>>4,0,256);
            pd-=rnd(24*close*flank,16);
        }
    }
    int z=pd<=2048?(int)div45(65536,pd):65536/pd;
    int W=(w*z+128)>>8,Y=(h*z+128)>>8;

    int a=radius45(4096,pd),b=1+radius45(4095,pd);
    int span=a+b;
    int center=p->rect[0].x*8+48,level=p->rect[0].y*8+32;
    int amount=straight56(heading,dt,gap);
    int slope=slope56(model,q,Y,amount);
    int pc=rnd(rnd(8*slope,5)*pd,14);
    int slant=-rnd(pc*z,2);
    int edge=q<0?b:-a,tail=slant;
    if(slope && mag(q)>10 && !mastWindow43(courseId,car.s)){
        int gain=8+clamp(mag(q)-10,0,13);
        int outPC=rnd(rnd(gain*slope,5)*pd,14);
        matrix(0,pd);
        obj[2].d=outPC;
        tail=-rnd(outPC*z,2);
    }
    int large=pd<256||((pc||tail)&&pd<384);
    // Identical inverse magnification for the whole uploaded player pose.
    matrix(31,pd);
    obj[126].d=pc;
    Pos47 on=anchor47(model,q,k,heading,front,z,0,0,0,center,level);
    int yPos=on.y+pivot;
    if(!front && depth> -4096 && depth<15*4096){
        int d=depth+4096;
        const u16 *r=floor51[model]+(d>>11);
        int foot=r[0]+rnd((r[1]-r[0])*(d&2047),11);
        int target=horizon*256+foot-rnd(rear51[model][pose]*z,8);
        int weight=depth<0?d>>4:clamp((15*4096-depth)>>7,0,256);
        yPos+=rnd((target-yPos)*weight,8);
    }
    int motion71=motion51(model,pose,z,front);
    if(front && flank){
        // Match the visible front tyre to its own road row. A mean of
        // both axles is unstable once the rear leaves the ground plane.
        const GripShape21 *g=shapes21+model;
        const Patch47 *pt=pivot47[model][mag(q)];
        int hand=q<0?-1:1;
        int across=hand*g->halfTrack;
        int d=distance+g->front-rnd(across*heading*9,17);
        Ground44 tyre=section44(d,0,2);
        int u=1024+hand*(pt->u+pt->du);
        int v=pt->v+pt->dv;
        int ax=rnd((u-center*16)*z,4);
        int ay=rnd((v-level*16)*z,4);
        int target=tyre.y-ay-rnd(incline47(ax,slant,tail,edge*256,-hand),14);
        target-=rnd(motion71,1);
        yPos+=rnd((target-yPos)*flank,8);
    }
    yPos+=motion71;
    int mx=(on.x+128)>>8,my=(yPos+128)>>8;
    int cx=mx+rnd((image->x0+image->x1+1-center*2)*z,9);
    int cy=my+rnd((image->y0+image->y1+1-level*2)*z,9);
    if(cx+((W+3)>>1)<=0||cx-((W+2)>>1)>=240||cy< -48||cy>=211)return;
    unsigned tile=384;
    int start=items;
    for(int i=0;i<p->count;i++){
        Rect46 r=p->rect[i];
        int rw=r.w*8,rh=r.h*8;
        int dx=i<3?(i-1)*span:rnd((r.x*8+rw/2-center)*z,8);
        int dy=i<3?0:rnd((r.y*8+rh/2-level)*z,8);
        if(i>=3){
            if(r.x*8==center+48)dx=span+b+radius45(rw*128,pd);
            if(r.x*8+rw==center-48)dx=-span-a-1-radius45(rw*128-1,pd);
            if(r.y*8==level+32)dy=1+radius45(8191,pd)+radius45(rh*128,pd);
            if(r.y*8+rh==level-32)dy=-radius45(8192,pd)-1-radius45(rh*128-1,pd);
        }
        // The two vertical displacements meet on the same source column.
        int rear=tail!=slant && (q<0?dx>=edge:dx<edge);
        int shift=slant*dx+(rear?(tail-slant)*(dx-edge):0);
        int x=mx+dx,y=my+dy+rnd(shift,14);
        int rx=large?rw:rw/2,ry=large?rh:rh/2;
        if(x+rx>0&&x-rx<240&&y+ry>0&&y-ry<160){
            unsigned shape=rw==rh?0:rw>rh?0x4000:0x8000;
            unsigned size=i<3?3:rw*rh>=256;
            Obj *o=obj+items++;
            o->a=shape|0x2100|(large?512:0)|((y-ry)&255);
            o->b=(size<<14)|(rear?0:31<<9)|((x-rx)&511);
            o->c=0x400|tile;
        }
        tile+=r.w*r.h*2;
        if(tile==512)tile=240;
    }
    if(items==start)return;
    if(amount && mag(q)>9 && Y>9)queueWidth57(start,items,model,pose,mx,amount);
    cameraSample44[8]=cx;cameraSample44[9]=cy;
    cameraSample44[10]=W;cameraSample44[11]=Y;
    prepare46(model,pose,hold);
}
#endif
