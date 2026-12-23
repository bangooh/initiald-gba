// Derived from Native/src/original_dynamics.cpp. Angles are Q20 degrees,
// steering memory is Q20 in original units. ROAD_WET includes snow.
// Keep the accumulated memory wide through transfer. A combined reversal
// and gear shift can exceed a signed Q20 word before the native limiter.
#include "../gutter35/side.h"
enum { ONE=1048576 };
static void dynamics(int gas,int brake,int down){
 const GripChannel21 *p=channel21;
 int v=car.v*4096+car.velFrac;
 int u=power21Norm(v);
 int prior=car.lastError,spin=u?clamp(car.spin,-45*ONE,45*ONE):0;
 int cross=((car.error<0&&car.oldError>0)||(car.error>0&&car.oldError<0));
 int flow=mul(spin,u,20);
 int impulse=down*45+(!(car.mask&steeringMask21))*20;
 int coeff=impulse*p->brake+cross*p->reversal;
 if(car.wall||car.peerTouch)coeff+=(p->brake+5)/10;
 long long stored=car.memory+(((long long)flow*coeff+262144)>>19);
 int transfer=stored < -p->transfer ? -p->transfer :
              stored > p->transfer ? p->transfer : (int)stored;
 int lift=u>104857?(gas?p->throttle:p->coast):0;
 stored+=(((long long)flow*((brake?p->brake:0)+lift)+262144)>>19)-transfer;
 int bound=mul(u,p->limit,20);
 car.memory=stored < -bound ? -bound : stored > bound ? bound : (int)stored;
 int load=car.loadQ+transfer;
 if(prior<104858)load=mul(load,838861,20);
 load=clamp(load,-70*ONE,70*ONE);
 int correction=mul(load,19522579,30);
 car.loadQ=load-clamp(correction,-1098066,1098066);
 int history=car.sum<<grip21->sumShift;
 int strength=brake?ONE:history;
 if(strength<u)strength=u;
 int base=car.stick*122880;
 int steer=clamp(base+mul(mul(correction,strength,20),60078979,20),-30*ONE,30*ONE);
 int m=ONE-mul(u,734003,20);
 int motion=mul(car.oldV==car.v?v:car.oldV*4096,p->primary,30);
 motion=mul(motion,mul(m,m,20),20);
 motion=mul(motion,ONE-mul(u,1038090,20),20);
 motion=mul(motion,ONE+mul(ONE-history,209715,20),20);
 int yaw=mul(mul(steer,motion,20),4*ONE+prior,22);
 int bodyStep=spin+yaw;
 int square=mul(u,u,20);
 car.spin=mul(bodyStep,clamp(mul(square,p->yawKeep,20),0,880804),20);
 if((yaw<0&&car.spin>0)||(yaw>0&&car.spin<0))car.spin=mul(car.spin,ONE-prior,20);
 car.oldError=car.error;
 car.error=car.deltaQ+bodyStep+base;
 int norm=clamp(mul(mag(car.error),11930465,30),0,ONE);
 car.lastError=norm;
 int scale=ONE+24*sine12(mul(norm,46080,20));
 int gain=mul(2883584-2*square,p->path,20);
 gain=mul(mul(gain,scale,20),4*ONE-prior,22);
 int side=inside35(car.velocityYaw);
 int f=car.surface[side],b=car.surface[side+2];
 if(ROAD_WET)gain=mul(gain,grip21->type==3?891290:838861,20);
 if(akinaSurface21&&inGutter35(f,b))gain=mul(gain,p->surface,20);
 if(!ROAD_WET && !ignoreRoad24 && f==24)gain=2*gain/5;
 int change=car.velocityYaw+mul(car.error,gain,30);
 car.velocityYaw=mul(change,p->pathKeep,20);
 car.deltaQ=clamp(car.deltaQ+bodyStep-change,-120*ONE,120*ONE);
 car.slip=rnd(car.deltaQ,12);
 car.noseRate=rnd(bodyStep,8);car.trackRate=rnd(change,8);
 car.loose=clamp(mag(car.slip)>>3,0,256);
 unsigned slot=(car.frames-1)&grip21->historyMask,bit=1u<<(slot&31);
 unsigned *bank=&car.pedals[slot>>5];
 car.sum+=gas-!!(*bank&bit);
 if(gas)*bank|=bit;else *bank&=~bit;
 car.seed=car.seed*1103515245u+12345u;car.mask+=(car.seed>>16)&3;
}
