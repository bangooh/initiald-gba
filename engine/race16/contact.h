// GBA road coordinates in 1/4096 m. Wheel order FR FL RR RL.
// Quarter-wave interpolation, exact tick length of the reference integrator.
static int sine12(int deg){
 static const unsigned short lut[]={0,572,1144,1715,2286,2856,3425,3993,4560,5126,5690,6252,6813,7371,7927,8481,9032,9580,10126,10668,11207,11743,12275,12803,13328,13848,14365,14876,15384,15886,16384,16877,17364,17847,18324,18795,19261,19720,20174,20622,21063,21498,21926,22348,22763,23170,23571,23965,24351,24730,25102,25466,25822,26170,26510,26842,27166,27482,27789,28088,28378,28660,28932,29197,29452,29698,29935,30163,30382,30592,30792,30983,31164,31336,31499,31651,31795,31928,32052,32166,32270,32365,32449,32524,32588,32643,32688,32723,32748,32763,32768,32763};
 int a=mag(deg)%92160;
 if(a>46080){a=92160-a;deg=-deg;}
 if(a>23040)a=46080-a;
 int i=a>>8,y=lut[i]+(((lut[i+1]-lut[i])*(a&255)+128)>>8);
 return deg<0?-y:y;
}
#include "axes25.h"
#include "mesh.h"
#ifdef TOUR21
#include "../gutter35/road.h"
#endif
static FAST void translate(int curve){
 int len=(car.v*2+13)/27;
 int raw=car.path*16+car.rem+car.trackRate;
 int heading=rnd(raw,4);
 Axes25 axis=axes25(heading);
 int dx=rotate25(len,axis.sn),dz=rotate25(len,axis.cs);
 car.dx=dx;car.dz=dz;
 // Map the tangent displacement back to the curving centreline.
 int k=mul(curve,car.x+dx/2,10); // kappa*x before Q14 rescaling
 k=k*2/3;
 int span=mul(dz+car.forward+car.peerZ,16384+k+mul(k,k,14),14);
 int road=mul(curve*span,978,17);
 car.x+=car.push+car.peerX+dx-mul(mul(span,road,12),572,16);
 car.tickAdvance=span;
 car.s=clamp(car.s+span,0,ROAD_END*4096);
 raw-=road;
 car.path=clamp(rnd(raw,4),-180*256,180*256);
 car.rem=clamp(raw-car.path*16,-8,8);
 car.body=car.path+car.slip;
}
static FAST void suspension35(int longitudinal,int transverse,int curve,Axes25 axis){
 int h[4],flags=0;
 for(int i=0;i<4;i++){
#ifdef TOUR21
  int f=i<2?grip21->front:grip21->rear;
  int r=(i<2?grip21->halfTrack:grip21->rearTrack)*((i&1)?-1:1);
#else
  int f=i<2?5325:-4669,r=(i&1)?-2806:2806;
#endif
  int x=rotate25(r,axis.cs)+rotate25(f,axis.sn);
  int z=rotate25(f,axis.cs)-rotate25(r,axis.sn);
  int side=car.x+x-((mul(z,z,12))*curve)/12288;
  int y=floorAt(side,car.s+z,&car.surface[i],&car.patch[i]);
  car.wheelX[i]=side;car.wheelZ[i]=car.s+z;
  if(car.surface[i]&240)flags|=1<<i;
  // Native original_road_contact.cpp:176..188 uses the actor's local +Z,
  // opposite travel (original_dynamics.cpp:460..467). Keep world positions
  // for road queries above and change only the longitudinal torque sign.
  int goal=clamp(rnd(((long long)transverse*r-(long long)longitudinal*f)*5,2),i<2?-20972:-62915,62915);
  int vel=clamp(car.spring[i]+(goal-car.load[i])/100,-8389,8389);
  car.load[i]+=vel;car.spring[i]=mul(vel,3,2);
  car.force[i]=(flags&(1<<i))?clamp(car.load[i],-110100,110100):73400;
  h[i]=y+rnd(car.force[i],8);
 }
 car.grounded=flags;
 car.pitch=(h[2]+h[3]-h[0]-h[1])/2;
 car.roll=(h[0]+h[2]-h[1]-h[3])/2;
}
// Keep the infrequent material lookup outside the IWRAM suspension loop.
static inline void wheelAxes25(int longitudinal,int transverse,int curve,Axes25 axis){
 suspension35(longitudinal,transverse,curve,axis);
#ifdef TOUR21
 if(akinaSurface21 || (courseId>>1)==7)material35(curve,axis);
#endif
}
// Preserve the direct probe entry point for host validation.
static inline __attribute__((unused)) void wheelStep(int longitudinal,int transverse,int curve){
 wheelAxes25(longitudinal,transverse,curve,axes25(car.body));
}
