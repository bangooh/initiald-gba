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
#include "asset9.h"
// The common W5 body is the predictor. A fresh chase-car pose restores
// the 9 m depth-corrected image BEFORE lamps, steering, and wheel phases.
static __attribute__((noinline)) void unproject9(unsigned index,u8 *dst){
    const unsigned short *op=patch9+pose9[index];
    unsigned p=0;
    for(;;){
        unsigned v=*op++;
        if(!v)return;
        p+=v>>6;
        unsigned k=v&63;
        if(k)dst[p-1]=dict9[k];
    }
}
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
static inline void restore46(int model,int pose){
    (void)model;(void)pose;undoPeer9(canvas46);
}
static __attribute__((noinline)) void decode46(int model,int pose,int lock,int lights){
    clear46(clearRuns46+clearOffset46[model*53+pose],canvas46);
    bodyShared46(playerArt20+playerPose20[model][pose],rivalWords46,rivalQuad46,canvas46);
    unproject9(model*53+pose,canvas46);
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
// A double-size column still samples only 32x64 texels. Clip DMA
// to complete 8-texel rows, using the actual inverse affine transform.
// OAM, body decode and all contact coordinates remain independent.
static int tail18;
static u8 rows18[3];
static __attribute__((noinline)) void copyRival30(void){
    int repair=tail18;
    tail18=0;
    int model=rivalModel54();
    if(frontView){
        dma(canvas46,VR(0x13000),4096);
        volatile u16 *pal=(volatile u16*)0x05000200;
        if(mode19==LINK_VS29)peerPaint29(pal,model,peerColor54,rival.lamps|(!!night<<1));
        else paint46(pal,preset43(),rival.lamps|(!!night<<1));
        return;
    }
    if(!repair && !((rival.shown^tag41())&~(1023<<8))){
        const u32 *ops=tire46+tireOffset46[model][rival.pose];
        for(;;){
            unsigned cmd=*ops++;
            if(!cmd)break;
            dma(canvas46+64*(cmd&255),VR(0x10000+64*((cmd>>8)&255)),(cmd>>16)*64);
        }
        return;
    }
    const u16 *p=upload46+offset46[layout46[model][rival.pose].key];
    // On a repeated body restore the full resident copy once, even if
    // the tire or light tag would normally skip the upload.
    int crop=mode19==LINK_VS29 && cameraSample44[9]>=144 &&
             ((rival.shown^tag41())&63);
    unsigned dest=0x13000;
    if(crop){
        // The immutable 102 upload layouts all end a run at tiles 32,
        // 64 and 96. No operation crosses a column or page boundary.
        for(int i=0;i<3;i++){
            unsigned used=0,limit=rows18[i];
            do{
                unsigned op=*p++;
                unsigned n=op>>8;
                if(used<limit)
                    dma(canvas46+((op&255)<<6),VR(dest+(used<<6)),n<<6);
                used+=n;
            }while(used<32);
            if(limit<32)tail18=1;
            dest=i==1?0x11e00:dest+2048;
        }
    }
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
    // Tag the camera so a stationary car cannot reuse the other lens.
    motion41.key=(int)phase+((lock+8)<<10)+(!frontView<<15);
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
#include "../common51/turn80.h"
#include "../level56/straight.h"
static inline int inverse7(int d){
    if(d>8192)return (int)div45(8192,(d+7)>>3);
    return d<=2048?(int)div45(65536,d):
           d<=4096?(int)div45(32768,(d+1)>>1):(int)div45(16384,(d+3)>>2);
}
#include "low9.h"
static int yieldedT2;
static __attribute__((noinline)) void drawShared46(int k,int heading,int width,int height,
                                                     int ray,int front,int id,int pivot){
    int distance=rival.s-car.s;
    int depth=distance;
    unsigned dt=(unsigned)car.frames-last45.tick;
    int gap=last45.key!=id+1+front*128 || dt>1;
    int pose=chooseView51(k,heading,ray,front,id,&depth);
    // On busy frames hold a nearby image. Only the source pose and
    // steering pixels may wait. Wheel phases and placement stay live.

    int prev=rival.shown&63;
    int line=LINE;
    int step=steer51();
    // Decode on the next lower-load frame while the player also turns.
    int changed=pose!=prev || ((rival.shown>>18)&31)!=step+8;
    int late=LINE;
    // Bending the road takes about six lines before this point.
    int bent=mode19!=LINK_VS29 && hillMode1(hills34)!=HILLS_OFF1;
    int tight=line>=(bent?52:58) || (dirty && line>=(bent?43:48) && copyCycles>=365) ||
              (late>=(bent?54:60) && late<160);
    // At link speed a second physics solver and the serial transaction
    // share this frame. Take a nearby cached view a little earlier.
    int link=mode19==LINK_VS29;
    // At GO the counter and both cars may all change on the same tick.
    // Keep the cached steering inset for this refresh if the body hasn't
    // moved. Axle phases, location and brake lights still update now.
    // Weather, headlights and scenery still need to be drawn after both
    // cars. The IWRAM snow pass has a different budget. The counters
    // below affect only the displayed yaw and steering inset.
    int threshold=courseId>=16?59:(!dirty && held46>=3 && copyCycles<260?58:56);
    if(link)tight=(late>=(held46>=2?threshold:44) && late<160) ||
                (car.frames==1 && pose==prev);
    int hold=(!front||link) && changed && rival.shown>=0 && mag(pose-prev)<=(link?6:4) &&
             line<160 && (tight || (line>=(bent?49:54) && held46<3) ||
             (dirty && line>=42 && copyCycles>=460 && !held46));
    // A continuous rear pass needs a bounded catch-up step. If a new
    // decode is unsafe, hold only a near neighbor, not a stale flank.
    if(!front && !link && !gap && rival.shown>=0 && prev<=52){
        if(!dt)pose=prev;
        else{
            int diff=mag(pose-prev);
            // Reuse a nearby pose for a short interval when both car decoders
            // would compete. Keep axle animation, aim, light state and depth live.
            int crowded=late>=72 && late<160;
            hold=hold && (diff==0 || (!yieldedT2 && ( (!held46 && diff==1 && late>=65) ||
                    (crowded && diff<=4 && held46<5))));
            pose=track80(prev,pose);
        }
    }
    // At close range a stale body pointing into the opposite lane is
    // costlier than waiting on small same-side steering changes.
    if(front && distance<5*4096 && (pose-26)*(prev-26)<=0 &&
       mag(pose-prev)>=3 && late<54)hold=0;
    // Shown packs a signed wheel offset in [-8,8] around 32*angle.
    // During a short wet or night pass, protect the tight lines when both
    // bodies have to change. Never defer an off-screen re-entry here.
    int dual11=((shown+16)>>5)!=512+angle;
    static int debt11;
    int lean11=link && !front && (night || (dual11 && rainMode)) && !hold && late>=(dual11?69:77) && late<160 &&
               changed && rival.shown>=0 && mag(pose-prev)<=14 && debt11<2;
    // During a close chase pass, if the preceding transfer spent more
    // than 550 ticks and both cars need new art, give the last valid
    // flank one additional tick. Never freeze position, scale or lamps.
    if(link && !front && dirty && dual11 && !hold && held46==1 &&
       copyCycles>=550 && late<160 && rival.shown>=0 && debt11==0 &&
       mag(pose-prev)<=9 && cameraSample44[12]>=128*256)
        lean11=1;
    debt11=lean11?debt11+1:0;
    hold|=lean11;
    // P13. As the bumper-view silhouette grazes either side of the
    // display, cull and draw the live projected angle. A cached angle
    // can have a different width, even at the same centre and depth.
    if(front && link && pose!=prev && (unsigned)cameraSample44[3]>=240u*256u)
        hold=0;
    held46=hold && (link || pose!=prev)?held46+1:0;
    if(hold)pose=prev;
    int model=rivalModel54();
    if(front){drawLow9(model,pose,heading,distance);return;}
    const Layout46 *image=&layout46[model][pose];
    const Parts46 *p=&parts46[image->key];
    if(items+p->count>128)return;
    int w=image->x1-image->x0+1,h=image->y1-image->y0+1;
    int q=pose-26;
    // P20. Fresh joint extents even if the art decoder holds a pose.
    width=depth&65535;
    height=(unsigned)depth>>16;
    depth=distance;
    int flank=clamp((mag(cameraSample44[3]-120*256)-40*256)>>5,0,256);
    int pa=factor45(w,clamp(width,32,2048),0);
    int pd=factor45(h,clamp(height,32,2048),0);
    pa=clamp(pa,192,16384);
    pd=clamp(pd,minPd51[model],16384);
    int zx=inverse7(pa),z=inverse7(pd);
    int W=(w*zx+128)>>8,Y=(h*z+128)>>8;
    // Round the combined displacement. Cover [-16,16) at every seam.
    static const u16 cap19[49]={16384,16384,4096,4095,2048,2047,1365,1365,1024,1023,819,819,682,682,585,585,512,511,455,455,409,409,372,372,341,341,315,315,292,292,273,273,256,255,240,240,227,227,215,215,204,204,195,195,186,186,178,178,170};
    int both=(zx+2)>>2,span=(both+1)>>1;
    if(pa>cap19[span])pa=cap19[span];
    int a=radius45(4096,pa),b=1+radius45(4095,pa);
    int right=both-span;
    int center=p->rect[0].x*8+48,level=p->rect[0].y*8+32;
    Pos47 on={0};
    int pc,tail,slant,edge;
    {
        int amount=straight56(heading,dt,gap);
        int slope=slope56(model,q,Y,amount);
        pc=rnd(rnd(8*slope,5)*pd,14);
        slant=-rnd(pc*z,2);
        edge=q<0?b:-a;tail=slant;
        if(slope && mag(q)>10 && !mastWindow43(courseId,car.s)){
            int gain=8+clamp(mag(q)-10,0,13);
            int outPC=rnd(rnd(gain*slope,5)*pd,14);
            matrix(0,pd);obj[0].d=pa;
            obj[2].d=outPC;
            tail=-rnd(outPC*z,2);
        }
        on=anchor47(model,q,k,heading,front,zx,z,slant,tail,edge,center,level);
    }
    int large=pa<256||pd<256||((pc||tail)&&pd<384);
    matrix(31,pd);
    obj[124].d=pa;obj[126].d=pc;
    int yPos=on.y+pivot;
    if(!front && depth> -4096 && depth<15*4096){
        int d=depth+4096;
        const u16 *r=floor51[model]+(d>>11);
        int foot=r[0]+rnd((r[1]-r[0])*(d&2047),11);
        int target=horizon*256+foot-rnd(rear51[model][pose]*z,8);
        int weight=depth<0?d>>4:clamp((15*4096-depth)>>7,0,256);
        yPos+=rnd((target-yPos)*weight,8);
    }
    // GROUND081: settle the chase rival before the stock suspension pass.
    if(!front && depth> -8192 && depth<8192)
        yPos=settle81(yPos,on.frontY+pivot,on.rearY+pivot,on.rearRow+pivot,depth);
    if(!front){
        yPos+=motion51(model,pose,z,front);
        // Two road contacts in Q8. A fixed sprite can translate but not
        // stretch its wheelbase. Minimise the shared vertical error and
        // fade out the rear tyre as it passes below the visible road.
        if(!flatW5){
            int zero=(horizon+1)*256;
            int nf=hillCar(on.frontRow-zero);
            int nr=hillCar(on.rearRow-zero);
            int weight=clamp((168*256-on.rearRow+nr)>>5,0,128);
            yPos-=nf+rnd((nr-nf)*weight,8);
        }
    }
    int mx=(on.x+128)>>8,my=(yPos+128)>>8;
    int cx=mx+rnd((image->x0+image->x1+1-center*2)*zx,9);
    int cy=my+rnd((image->y0+image->y1+1-level*2)*z,9);
    // During an overtake a new source pose can move the silhouette
    // across the screen edge before the projected vehicle has left.
    // Transfer its lateral origin to the live road centre sample.
    // No screen clamp: continue projecting even beyond the viewport.
    if(!front && !link && flank){
        int weight=rnd(flank*clamp((20*4096-distance)>>7,0,256),8);
        // The chase road stretches transverse distances by 9/8.
        // On a deep camera swing undo that stretch in the vehicle
        // projection, easing from 30 to 60 degrees of camera yaw.
        int mid=(cameraSample44[3]+128)>>8;
        int swing=clamp((mag(lookYaw)-30*256)/30,0,256);
        int shift=mid-cx-rnd((mid-120)*swing*57,17);
        int offset=rnd(shift*weight,8);
        mx+=offset;cx+=offset;
    }
    if(cx+((W+3)>>1)<=0||cx-((W+2)>>1)>=240||cy< -48||cy>=211)return;
    int crop18=link && cy>=144;
    if(crop18)rows18[0]=rows18[1]=rows18[2]=0;
    unsigned tile=384;
    int start=items;
    for(int i=0;i<p->count;i++){
        Rect46 r=p->rect[i];
        int rw=r.w*8,rh=r.h*8;
        int dx=i<3?(i==0?-span:i==1?0:right):rnd((r.x*8+rw/2-center)*zx,8);
        int dy=i<3?0:rnd((r.y*8+rh/2-level)*z,8);
        if(i>=3){
            if(r.x*8==center+48)dx=right+b+radius45(rw*128,pa);
            if(r.x*8+rw==center-48)dx=-span-a-1-radius45(rw*128-1,pa);
            // If a second outer 8px tile exists, walk outward from the
            // first tile's actual raster endpoint, not the image pivot.
            if(r.x*8==center+56 || r.x*8+rw==center-56){
                int l8=radius45(1024,pa),r8=1+radius45(1023,pa);
                dx=r.x*8>center ? right+b+2*l8+r8 : -span-a-2*r8-l8;
            }
            if(r.y*8==level+32)dy=1+radius45(8191,pd)+radius45(rh*128,pd);
            if(r.y*8+rh==level-32)dy=-radius45(8192,pd)-1-radius45(rh*128-1,pd);
        }
        // The two vertical displacements meet on the same source column.
        int rear=tail!=slant && (q<0?dx>=edge:dx<edge);
        int shift=slant*dx+(rear?(tail-slant)*(dx-edge):0);
        if(front)shift-=(slant-tail)*edge;
        int x=mx+dx,y=my+dy+rnd(shift,14);
        int rx=large?rw:rw/2,ry=large?rh:rh/2;
        if(x+rx>0&&x-rx<240&&y+ry>0&&y-ry<160){
            unsigned shape=rw==rh?0:rw>rh?0x4000:0x8000;
            unsigned size=i<3?3:rw*rh>=256;
            Obj *o=obj+items++;
            o->a=shape|0x2100|(large?512:0)|((y-ry)&255);
            o->b=(size<<14)|(rear?0:31<<9)|((x-rx)&511);
            o->c=0x400|tile;
            if(crop18 && i<3){
                int stepY=(i16)obj[rear?3:127].d;
                int shear=(i16)obj[rear?2:126].d;
                int high=32*256+(159-y)*stepY+mag(shear)*rx;
                // Cyclic Y, or an unexpected axis direction, requires
                // the original full column. Round outward, never inward.
                rows18[i]=(y+ry>256 || y-ry<0 || stepY<=0)?32:
                     clamp(1+(high>>11),0,8)*4;
            }
        }
        tile+=r.w*r.h*2;
        if(tile==512)tile=240;
    }
    if(items==start)return;
    cameraSample44[8]=cx;cameraSample44[9]=cy;
    cameraSample44[10]=W;cameraSample44[11]=Y;
    prepare46(model,pose,hold);
}
#endif
