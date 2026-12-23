// All rates are per GBA video tick (262144/4389 Hz).
// + = right. s and x are Q12 metres along and across the road, v is Q8 km/h.
// path is velocity relative to the road tangent, slip is body minus velocity.
// Both of those angles and rack (central front wheel) are Q8 degrees.
#ifndef ROAD_WET
#define ROAD_WET 0
#endif
#ifndef FORCED_STOP
#define FORCED_STOP 0
#endif
#include "tuning.h"
#ifndef TOUR21
#include "ae86.h"
#endif
typedef struct {int s,x,path,v,slip,deltaQ,yaw,spin,rate,memory,load,error,old,norm,push,forward,frac,rem;} Kinematic;
typedef struct {
    int s,x,v,path,slip,rack,lock,stick,loose,contact,hits,peak,entry,apex,exit;
    int split1,split2,frames,slideFrames,slowest,lastError,wall;
    int memory,loadQ,body,spin,kick,trackRate,noseRate;
    int gear,rpm,manual,previous,shift,gate[3],velocityYaw,drag;
    unsigned pedals[4],mask,seed;
    int sum,oldError,error,oldV,contactAngle,deltaQ,velFrac;
    int plus,hold,rem,dx,dz,grounded,pitch,roll;
    int patch[4],push,penalty,impacts;
    int wheelX[4],wheelZ[4],spring[4],load[4],force[4],surface[4];
    int tickAdvance;
    int peerX,peerZ,peerTouch;
    int forward,saved,recovered,rubbing,assists; Kinematic safe;
} Car;
static Car car;
static int follow(int x,int target,int rate){
    int d=target-x;
    return mag(d)<=rate?target:x+(d>0?rate:-rate);
}
// Road projection increments use 1/4096 degree, clockwise positive.
// Position is Frenet, so only subtract tangent rotation after both integrations.
static inline int rnd(long long x,int n){
    long long h=1LL<<(n-1);
    return (int)((x+h-(x<0))>>n);
}
static inline int mul(int a,int b,int n){return rnd((long long)a*b,n);}
static inline int q8round(int x){return rnd(x,8);}
#ifdef TOUR21
#include "../power21/power.h"
#ifdef TOUR22
#include "../tune22/power.h"
#endif
#include "../grip21/grip.h"
static inline int autoGear(int kmh){return power21Gear(kmh*256);}
#else
static const unsigned char revPerKmh[5]={182,91,61,45,36};
static const int shiftAt[4]={8990,17979,26969,35959};
static int autoGear(int v){
 int g=0;while(g<4 && v*256>=shiftAt[g])g++;return g;
}
#endif
static void resetCar(void){
 unsigned char *p=(unsigned char*)&car;
 for(unsigned i=0;i<sizeof(car);i++)p[i]=0;
 car.v=ROLLING_KMH*256;car.rpm=1100;car.slowest=200*256;car.x=-4096;car.seed=12345;
#ifdef TOUR21
 power21Select(drivingModel20,courseId,ROAD_WET);
#ifdef TOUR22
 tunePower22(&tuning22,drivingModel20,courseId);
#endif
 gripSelect21(drivingModel20,courseId);
 car.rpm=0;
#endif
}
// The motion code runs against one physics state at a time. For single
// player this stays on &car. Linked races bind a private seat pose while
// stepping it. Keep the binding local to this block of solver functions.
#ifdef TWIN_DIRECT30
static Car *motionCar30=&car;
#define car (*motionCar30)
#endif
static void steerRack(int pad){
 int rate=!pad?RETURN_STEP:pad*car.stick<0?REVERSE_STEP:STEER_STEP;
 car.stick=follow(car.stick,pad*256,rate);
 car.rack=mul(car.stick,10829,8);
 car.lock=rnd(car.stick,5);
 car.contactAngle=mul(car.stick*30,mag(car.stick),8);
}
#include "contact.h"
#ifdef TOUR21
#include "../power21/drive.h"
#include "../grip21/angular.h"
#else
#include "drive.h"
#include "angular.h"
#endif
static int updateCar(unsigned keys,int curve){
 int origin=car.x,start=car.s;
 int pad=!!(keys&RIGHT)-!!(keys&LEFT);
 int gas=!!(keys&A),brake=!!(keys&B),touch=0;
 ++car.frames;
 steerRack(pad);
#ifdef TOUR21
 int refU=power21Norm12(car.v);
 // OriginalVehicle sends the down edge to steering memory in both modes.
 dynamics(gas,brake,!!(keys&~car.previous&L));
#else
 int refU=akina_sample(car.v).u_q12;
 dynamics(gas,brake,(car.manual||car.plus) && (keys&~car.previous&L));
#endif
 int drive=engine(keys,refU);


    car.v=clamp(car.v+drive,0,LIMIT_KMH*256);
    int last=car.oldV;
    translate(curve);
    int prev=last*2/27;
    int yaw=rnd(car.trackRate,4);
    Axes25 turn=axes25(yaw),slip=axes25(car.slip);
    int lat=rotate25(prev,turn.sn),lon=(car.v*2+13)/27-rotate25(prev,turn.cs);
    // The body angle is unchanged between suspension and wall probes.
    Axes25 body=axes25(car.body);
    wheelAxes25(rotate25(lon,slip.cs)+rotate25(lat,slip.sn),
              rotate25(lat,slip.cs)-rotate25(lon,slip.sn),curve,body);
    car.oldV=car.v;
    touch=wallAxes25(origin,start,curve,body);
    recoverRoad();
    if(!car.gate[0] && car.s>=GATE1*4096)car.gate[0]=car.frames;
    if(!car.gate[1] && car.s>=GATE2*4096)car.gate[1]=car.frames;
    if(!car.gate[2] && car.s>=GATE3*4096)car.gate[2]=car.frames;
    if(!car.entry && car.s>=TURN_IN*4096){car.entry=car.v;car.split1=car.frames;}
    if(!car.apex && car.s>=CLIP_POINT*4096)car.apex=car.v;
    if(car.s>=TURN_IN*4096 && car.s<=TURN_OUT*4096 && car.v<car.slowest)car.slowest=car.v;
    if(!car.exit && car.s>=TURN_OUT*4096){car.exit=car.v;car.split2=car.frames;}
    if(mag(car.slip)>car.peak)car.peak=mag(car.slip);
    if(mag(car.slip)>5*256)car.slideFrames++;
    if(car.s>ROAD_END*4096)car.s=ROAD_END*4096;
    return touch;
}
#ifdef TWIN_DIRECT30
#undef car
#endif
