// One local opponent. Positions use the same Q12 road coordinates as Car.
// The source paths/pace are sampled offline, steering and passing are GBA rules.
#include "yaw32.h"
#include "line18.h"
#include "car18.h"
#include "badges.h"
#include "../arcade/game.h"
#include "../duel22/motion.h"
#include "../duel23/contact23.h"
enum { FREE_DRIVE, LIMIT_DRIVE, DUEL };
_Static_assert(DUEL==2,"map budget mode");
#define BATTLE (timedMode==DUEL)
static int level18=1;
static const char *const class18[]={"EASY","NORMAL","HARD"};
static struct {
    int s,x,v,side,pose,shown,win,passes,following,cool,contact;
    int gapShown,speedShown,preLead,clockShown,brakeAge;
    int speedRemainder,stationRemainder,goalGap;
    unsigned lightAge;
    int lamps;
} rival;
#ifdef ORIGINAL_CAMERA39
#include "../motion41/motion.h"
#include "../coach43/ride.h"
#endif
// The rival follows a speed table, so give it the same push from a slope as a
// separate offset in Q8 km/h. It decays about as the player's drag does.
static int hillRival1;
static int hillDrift1(void){
    if(!hillPull1 || rival.v<30*256 || autoBrake)return 0;
    int push=route[clamp(rival.s>>12,0,ROAD_END)].grade*20;
    hillRival1=clamp(hillRival1+push-hillRival1/256,-8*65536,8*65536); // Q16
    return hillRival1/256;
}
static void rivalStart(void){
#ifdef ORIGINAL_CAMERA39
    motion41.front=motion41.rear=0;
    motion41.key=motion41.steer=0;
    resetLean43();
#endif
    rival.s=0;rival.x=4915;rival.v=0;rival.side=1;
    if(mode19!=QUICK){rival.x=grid22[courseId*2+1];rival.side=-1;}
    rival.pose=rival.shown=rival.gapShown=rival.speedShown=-1;
    rival.win=rival.passes=rival.cool=rival.contact=0;
    rival.following=0;rival.preLead=0;rival.clockShown=-1;rival.brakeAge=0;
    rival.speedRemainder=rival.stationRemainder=rival.goalGap=0;
    rival.lightAge=(mode19==STREET&&enemy19==29);
    hillRival1=0;
    rival.lamps=mode19==QUICK?0:2*(mode19==CHALLENGE||legends[enemy19].night);
}
// 159920 checks the previous published poses before the player's step.
// Use the same road-plane reduction as the R22 footprint, then apply the
// source displacement to the player only. The AI does not inherit its speed.
static __attribute__((noinline)) void rivalBody23(void){
    // A finished rival must not block the player at the last road sample.
    if(rival.s>=ROAD_END*4096){
        car.peerTouch=car.peerX=car.peerZ=0;
        return;
    }
    int dx=rival.x-car.x,dz=rival.s-car.s;
    int hit=0,x=0,z=0;
    if(mag(dz)<6*4096 && mag(dx)<5*4096){
        int profile=mode19==CHALLENGE?31:legends[enemy19].profile;
        const GripShape21 *peer=shapes21+actor22[profile];
        hit=body23(dx,dz,sine12(car.body),sine12(23040-car.body),
                   grip21->noseHalf,grip21->nose,peer->noseHalf,peer->nose,&x,&z);
    }
    car.peerTouch=hit;
    car.peerX=response23(hit,x,car.peerX);
    car.peerZ=response23(hit,z,car.peerZ);
    if(rival.cool)rival.cool--;
    if(hit&&!rival.cool){rival.contact++;rival.cool=20;event=3;}
}
static __attribute__((noinline)) int rivalTick(int playerOld){
    // A prior crossing latches a loss. The player can still finish or
    // time out. Do not sample road/pace tables beyond the goal.
    if(rival.s>=ROAD_END*4096 && mode19!=QUICK){
        if(car.s<ROAD_END*4096)return 0;
        rival.win=-1;state=RESULT;tick=0;event=7;
        return 1;
    }
    int m=rival.s>>12,i=m>>2,f=rival.s&16383;
    int profile=mode19==CHALLENGE?31:mode19==STREET?legends[enemy19].profile:0;
    const short *line=(profile==26&&courseId==14?alternate22:rivalLines[courseId])+i;
    int gap=rival.s-playerOld;
    int aim=41*(line[0]+(((line[1]-line[0])*f)>>14));
    int next;
    if(mode19==QUICK){
        // Keep the independent R18 quick battle calibrated to its three levels.
        static const u16 factor[]={237,235,219,215,264,255,230,246,244,241,272,267,284,294,257,247,235,252};
        const u8 *speed=rivalSpeeds[courseId]+i;
        int pace=speed[0]*256+(((speed[1]-speed[0])*f)>>6);
        int scale=(factor[courseId]*20+10)/21;
        if(gap>=100*4096)scale=179;
        else if(gap<=-100*4096)scale=307;
        scale=(scale*(20+level18)+10)/20;
        if(ROAD_WET)scale-=courseId>=16?6:4;
        int target=(pace*scale)>>8;
        if(mag(gap)<100*4096)target-=clamp(gap>>5,-9*256,8*256);
        if(m<90 && level18 && target<116*256)target=116*256;
        target=clamp(target,32*256,191*256);
        int accel=clamp((target-rival.v)/3,-256,256);
        if(rival.v>140*256)accel=clamp(accel,-256,32);
        else if(rival.v>105*256)accel=clamp(accel,-256,73);
        else if(rival.v>70*256)accel=clamp(accel,-256,145);
        rival.v+=accel;
        next=rival.s+((rival.v+hillDrift1())*2+13)/27;
    }else{
        // OriginalDrivingSession::reset publishes profile 26's alternate
        // path to both vehicles. The player's nearest point precedes integration.
        int at=paceRivalMarker(profile,courseId,rival.s);
        int player=paceRivalMarker(profile,courseId,playerOld);
        int source=opponentPreset24();
        int v=duelPace22(profile,courseId,at,player,paceFrame31(car.frames),level19,
                         loss19(source),ROAD_WET,rival.v*256+rival.speedRemainder);
        rival.lamps=rivalLamp24(profile,mode19==CHALLENGE||legends[enemy19].night,
                               v-(rival.v*256+rival.speedRemainder),-gap,playerOld,&rival.lightAge);
        // Source auto brake takes drive+248 * drive+250, i.e. kph / 1.0008.
        if(autoBrake)v=mul(car.v,268220879,20);
        rival.v=(v+128)>>8;
        rival.speedRemainder=v-rival.v*256;
        // Advance 1/60 s. Keep the fraction in units of 1/(128*27) metre-Q12.
        int amount=v+hillDrift1()*256+rival.stationRemainder; // v is Q16 here
        int step=(amount+1728)/3456;
        rival.stationRemainder=amount-step*3456;
        next=rival.s+step;
    }
    const Edge *e=edges+clamp((next+2048)>>12,0,ROAD_END);
    int lo=3950-e->l,hi=e->r-3950;
    if(m<20)aim=mode19==QUICK?4915:grid22[courseId*2+1];
    int side=rival.x>=car.x?1:-1;
    int alongside=mag(gap)<6*4096;
    if(!alongside)rival.side=side;
    if(gap<0 && gap>-18*4096 && rival.v>car.v && !alongside){
        // Choose a free shoulder before drawing level.
        if(hi-car.x<9300)rival.side=-1;
        else if(car.x-lo<9300)rival.side=1;
        else if(!rival.following)rival.side=aim<car.x?-1:1;
        rival.following=1;
    }else if(gap>6*4096||gap<-20*4096)rival.following=0;
    if(alongside||rival.following||(gap>0&&gap<12*4096&&car.v>rival.v)){
        if(rival.side>0 && aim<car.x+9100)aim=car.x+9100;
        if(rival.side<0 && aim>car.x-9100)aim=car.x-9100;
    }
    int oldX=rival.x;
    rival.x=clamp(follow(oldX,aim,clamp(rival.v>>7,1,320)),lo,hi);
    if(mode19==QUICK){
        if(rival.cool)rival.cool--;
        int dx=rival.x-car.x,dz=next-car.s;
        int width=7050,length=16384;
        int touching=mag(dz)<length && mag(dx)<width;
        if(touching){
            int gate=length-884; // preserve the GBA approach-side tolerance
            if(gap>=gate && next>length){
                car.s=next-length;car.v=clamp(car.v,0,rival.v);
            }else if(gap<=-gate){
                next=clamp(car.s-length,rival.s,next);rival.v=clamp(rival.v,0,car.v);
                rival.speedRemainder=0;
            }else{
                int push=car.x+rival.side*width;
                rival.x=clamp(push,lo,hi);
                car.x+=clamp(rival.x-push,-220,220);
            }
            if(!rival.cool){rival.contact++;rival.cool=20;event=3;}
        }
    }
#ifdef ORIGINAL_CAMERA39
    advance41(rival.v*256+rival.speedRemainder,rival.x-oldX,next-rival.s);
    contact43(next-rival.s,rival.x-oldX);
#endif
    int end=ROAD_END*4096;
    int before=rival.s;
    rival.s=clamp(next,0,end);
    int lead=(rival.s>car.s);
    if(lead!=rival.preLead && car.frames>60)rival.passes++;
    rival.preLead=lead;
    if(car.s==end||rival.s==end){
        // Original 068A60 compares both progress samples strictly. The road
        // arrays stop at the goal, so recover the unclipped player station.
        int victory;
        if(mode19==QUICK){
            victory=car.s==end && (rival.s!=end ||
                (end-playerOld)*(next-before)<=(end-before)*clamp(car.tickAdvance,1,8192));
        }else{
            rival.goalGap=playerOld+car.tickAdvance-next;
            if(car.s<end)return 0;
            victory=rival.goalGap>0;
        }
        rival.win=victory?1:-1;
        state=RESULT;tick=0;event=victory?5:7;
        return 1;
    }
    return 0;
}
#ifdef S30_POSES
#include "../space30/pose.h"
#endif
#ifdef ORIGINAL_CAMERA39
#include "../camera39/render.h"
#endif
static __attribute__((noinline)) void rivalDraw(void){
    rival.pose=-1;
    if(rival.s>=ROAD_END*4096 && mode19!=QUICK)return;
#ifdef ORIGINAL_CAMERA39
    rivalDraw39(mode19==QUICK?31:opponentPreset24(),motion41.steer*6);
#else
    // The race clock tracks the axle midpoint. Sprite row 30 touches
    // the ground at the rear, 1.80 m nearer to the lens. In bumper view
    // project the nose-to-tail clearance rather than the car centres.
    int gap=rival.s-car.s-(frontView?12288:7373);
    if(gap<(frontView?3072:-3*4096)||gap>=80*4096)return;
    int idx=(gap>>10)+12,view=frontView?2:0;
    int a=depth[idx][view],b=depth[idx+1][view];
    int r=clamp(a+(((b-a)*(gap&1023))>>10),3*256,150*256);
    int base=(horizon+1)*256+r;
    int row=clamp(base>>8,horizon+4,158),frac=base-row*256;
    int u=visualX[row]+(((visualX[row+1]-visualX[row])*frac)>>8);
    int sc=visualScale[row]+(((visualScale[row+1]-visualScale[row])*frac)>>8);
    int cx=(u+((rival.x*sc)>>12)+128)>>8;
    int width=clamp((sc*175+12800)/25600,3,90);
    int cy=((base+128)>>8)-(14*width+23)/46;
    if(cx < -64 || cx>=304 || cy>=192 || cy<0)return;
    int m=car.s>>12,at=rival.s>>12;
    int delta=(i16)(route[at].angle-route[m].angle);
    int cameraQ8=frontView?car.path:lookYaw;
    if(mode19==QUICK){
        // Quick has a separate R18 bank and its own mapping.
        int heading=clamp(delta/32-cameraQ8/360,-12,12);
        rival.pose=4+(heading+(heading<0?-1:1))/3;
    }else rival.pose=storyPose32(delta,cameraQ8);
    matrix(31,(46*256+width/2)/width);
    int large=width>46;
    Obj *o=obj+items++;
    o->a=0x6100|(large?512:0)|((cy-(large?32:16))&255);
    o->b=0xc000|(31<<9)|((cx-(large?64:32))&511);
    o->c=448|0x400;
#ifdef S30_POSES
    prepareRival30();
#endif
#endif
}
static __attribute__((noinline)) void rivalUpload(void){
#ifdef ORIGINAL_CAMERA39
    int shown=tag41();
#else
    int shown=rival.pose+9*rival.lamps;
#endif
    if(rival.pose>=0 && (rival.shown!=shown || tail18)){
#ifdef S30_POSES
        copyRival30();
#else
        const void *src=mode19==QUICK?(const void *)rivalArt[rival.pose]:(const void *)cars19[carBank19()][rival.pose];
        dma(src,VR(0x13800),2048);
        if(rival.lamps)applyRivalLamp24((volatile u16*)VR(0x13800),
                                       opponentPreset24(),rival.pose,rival.lamps);
#endif
        rival.shown=shown;
    }
}
