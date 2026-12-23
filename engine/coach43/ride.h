#ifndef TOUR_COACH43_RIDE_H
#define TOUR_COACH43_RIDE_H
#include "tables.h"
// Visual state only. The station, collision footprint, timing, AI, and
// save data keep their R42 behaviour. Distances Q12, deflections Q18,
// angle and angular velocity Q14 radians.
static struct {
    int lastX,lastZ,load[4],p,r,dp,dr,ip,ir;
    int peerP,peerR;
} lean43;
static inline int preset43(void){return mode19==QUICK?13:opponentPreset24();}
// A link opponent uses the other driver's selected vehicle, not an AI preset.
static inline unsigned rivalModel54(void){
    return mode19==LINK_VS29?otherCar29:model43[preset43()];
}
static struct {unsigned tick;int key,view;} last45;
static void resetLean43(void){
    last45.key=0;
    const GripShape21 *g=shapes21+rivalModel54();
    for(int i=0;i<4;i++)lean43.load[i]=0;
    lean43.lastX=lean43.lastZ=lean43.p=lean43.r=lean43.dp=lean43.dr=0;
    lean43.ip=((1<<24)+(g->front-g->rear)/2)/(g->front-g->rear);
    lean43.ir=((1<<24)+(g->halfTrack+g->rearTrack)/2)/(g->halfTrack+g->rearTrack);
}
static inline int angle43(int height,int reciprocal){
    int a=clamp((height*reciprocal+512)>>10,-3277,3277);
    return a+(int)((((long long)a*a*a)*10923)>>44);
}
static inline int yaw43(int s){
    int n=clamp(s>>12,0,ROAD_END);
    int a=route[n].angle;
    int d=n<ROAD_END?(((route[n+1].angle-a+4096)&8191)-4096):0;
    return a+((d*(s&4095)+2048)>>12);
}
// Native/src/original_rival_motion.cpp finishOriginalRivalRoadContact.
// Use the available GBA road cross sections at the four actual axles.
// Project the acceleration on the previous road tangent. Native has a
// separate world-space movement vector and collision-triangle queries.
static __attribute__((noinline)) void contact43(int step,int side){
    int next=clamp(rival.s+step,0,ROAD_END*4096);
    int turn=clamp(((yaw43(next)-yaw43(rival.s)+4096)&8191)-4096,-512,512);
    int ax=clamp(side-lean43.lastX+((step*turn*201+131072)>>18),-256,256);
    int az=clamp(step-lean43.lastZ,-256,256);
    lean43.lastX=side;lean43.lastZ=step;
    const GripShape21 *g=shapes21+rivalModel54();
    int h[4];
    for(int i=0;i<4;i++){
        int x=i<2?g->halfTrack:g->rearTrack;
        if(i&1)x=-x;
        int z=i<2?g->front:g->rear;
        int type,id;
        int road=floorAt(rival.x+x,next+z,&type,&id);
        // The source's local longitudinal axis is opposite travel.
        int goal=clamp(((ax*x-az*z)*30+32)>>6,i<2?-5243:-26214,26214);
        int value=lean43.load[i];
        value+=clamp((goal-value)/100,-2097,2097);
        lean43.load[i]=value;
        h[i]=road+((clamp(value,-18350,18350)+32)>>6);
    }
    int pitch=angle43((h[2]+h[3]-h[0]-h[1])/2,lean43.ip);
    int roll=angle43((h[0]+h[2]-h[1]-h[3])/2,lean43.ir);
    // E0 adds the pitch rate. E8 stores the roll rate itself. The
    // asymmetry is intentional. Both retained rates decay by 0.91.
    int p=lean43.dp+(pitch-lean43.p)/4;
    int r=lean43.dr+(roll-lean43.r)/4;
    lean43.p=clamp(lean43.p+p,-4096,4096);
    lean43.r=clamp(r,-2048,2048);
    lean43.dp=(p*14909+8192)>>14;
    lean43.dr=(lean43.r*14909+8192)>>14;
}
static inline int view43(int tangent,int front){
    const u16 *t=boundaries43[front];
    int m=mag(tangent),lo=0,hi=26;
    while(lo<hi){
        int mid=(lo+hi)/2;
        if(m>=t[mid])lo=mid+1;
        else hi=mid;
    }
    return tangent<0?26+lo:26-lo;
}
// Two affine halves may share a hinge. Matrix 0 belongs to the Akina
// overhead assembly for the entire interval in which it could be used.
static inline int mastWindow43(int course,int station){
    if((course&~1)!=6 && (course&~1)!=16)return 0;
    int gap=(course&1?2546:5004)*4096-station;
    return gap>=-4*4096 && gap<=81*4096;
}
#endif
