// Distances from the route centreline. Cross-sections are one metre apart.
static inline int widthAtRow(int m,int sign){return sign>0?edges[m].r:edges[m].l;}
static inline int widthAt(int s,int sign){
 int z=clamp(s,0,ROAD_END*4096),m=z>>12;
 int a=widthAtRow(m,sign),b=widthAtRow(m+1,sign);
 return a+mul(b-a,z&4095,12);
}
// The sloped face uses d = route half-width minus 2048. Shipped widths
// give d in [7168,30719]; the shoulder uses constant 2048 instead.
// Seed floor(2^28 / (128*k + 64)), k=56..239. One Newton step gives
// a low estimate by <1 quotient unit at n <= 4096.5*d; restore that bit.
static inline int faceRatio22(unsigned n,unsigned d){
 static const unsigned short seed[184]={
    37117,36472,35848,35246,34663,34100,33554,33026,
    32513,32017,31536,31068,30615,30174,29746,29330,
    28926,28532,28149,27776,27413,27060,26715,26379,
    26051,25731,25420,25115,24818,24528,24244,23967,
    23696,23431,23172,22919,22671,22429,22192,21959,
    21732,21509,21290,21076,20867,20661,20460,20262,
    20068,19878,19691,19508,19328,19152,18978,18808,
    18641,18477,18315,18157,18001,17848,17697,17549,
    17403,17260,17119,16980,16844,16710,16578,16448,
    16320,16194,16070,15947,15827,15709,15592,15477,
    15363,15252,15141,15033,14926,14820,14716,14614,
    14513,14413,14315,14217,14122,14027,13934,13842,
    13751,13662,13573,13486,13400,13315,13231,13148,
    13066,12985,12905,12826,12748,12671,12595,12520,
    12446,12372,12300,12228,12157,12087,12018,11949,
    11881,11814,11748,11683,11618,11554,11491,11428,
    11366,11305,11244,11184,11125,11066,11008,10951,
    10894,10837,10782,10727,10672,10618,10564,10512,
    10459,10407,10356,10305,10255,10205,10155,10106,
    10058,10010,9962,9915,9868,9822,9776,9731,
    9686,9642,9597,9554,9510,9467,9425,9383,
    9341,9300,9258,9218,9177,9137,9098,9058,
    9020,8981,8943,8905,8867,8830,8793,8756,
 };
 if(d==2048)return (int)(n>>11);
 unsigned a=seed[(d>>7)-56];
 unsigned b=(unsigned)(((unsigned long long)a*((2u<<28)-a*d))>>28);
 unsigned q=(unsigned)(((unsigned long long)b*n)>>28);
 return (int)(q+(n-q*d>=d));
}
static int floorAt(int x,int s,int *type,int *id){
 int z=clamp(s,0,ROAD_END*4096),row=z>>12,t=z&4095;
 const Edge *e=edges+row;
 int a=(x<0?e[0].l:e[0].r)-2048;
 int b=(x<0?e[1].l:e[1].r)-2048;
 int width=a+rnd((b-a)*t,12);
 int ab=mag(x),edge=ab>width;
 int pos=ab;
 const Section *p=mesh+row;
#ifdef ROAD43
 int datum=origin43[courseId];
 int y0=(int)p[0].level+datum,y1=(int)p[1].level+datum;
 int b0=bank43(route[row].curve),b1=bank43(route[row+1].curve);
 int slope0=(x<0?b0:-b0)-246;
 int slope1=(x<0?b1:-b1)-246;
#else
 int y0=p[0].y,y1=p[1].y;
 int slope0=(x<0?p[0].bank:-p[0].bank)-246;
 int slope1=(x<0?p[1].bank:-p[1].bank)-246;
#endif
 if(edge){
  a=b=2048;
  pos=clamp(ab-width,0,2048);
  y0+=slope0;y1+=slope1;
  slope0=slope1=-164;
 }
 int remaining=a*(4096-t)-pos*4096;
 int hi=remaining<0;
#ifdef TOUR21
 // Geometric shoulder slopes and triangle IDs are unchanged. The 0x18
 // material occupies a short strip on one course, not every shoulder.
 *type=ab>width+2048?0:16;
#else
 *type=ab>width+2048?0:edge?24:16;
#endif
 *id=row*8+(x<0?4:0)+edge*2+hi;
 if(!hi){
  int u=faceRatio22(pos*4096+a/2,a);
  return y0+rnd(slope0*u+(y1-y0)*t,12);
 }
 int v=faceRatio22(remaining+b*t+b/2,b);
 return y1+slope1+rnd((y0+slope0-y1-slope1)*(4096-t)-slope1*v,12);
}
// A swept segment is safely inside only below the smallest half-width
// in the shipped collision banks. Matched by qa64/bounds.py at build.
enum { WALL_INTERIOR30=9216 };
// Traverse each crossed row in time order, intersect the actual boundary
// segment, then apply the terminal penetration along its inward normal.
static int sweepWall(int x0,int z0,int x1,int z1,int *along){
 *along=0;
 if(mag(x1)<WALL_INTERIOR30&&mag(x0)<WALL_INTERIOR30)return 0;
 int side=x1>=0?1:-1;
 x0*=side;x1*=side;
 z0=clamp(z0,0,ROAD_END*4096);z1=clamp(z1,0,ROAD_END*4096);
 int dir=z1>=z0?1:-1,stop=z1>>12;
 for(int m=z0>>12;;m+=dir){
  int a=widthAtRow(m,side),slope=widthAtRow(m+1,side)-a;
  int h0=(x0-a)*4096-slope*(z0-m*4096);
  int h1=(x1-a)*4096-slope*(z1-m*4096);
  if(h0<=0&&h1>0){
   long long den=h1-(long long)h0;
   long long q=(z0-m*4096)*den-(long long)h0*(z1-z0);
   if(q>=0&&q<=4096*den){
#ifdef P28_EDGES
    int normal=wallScale28(slope);
#else
    int normal=side>0?edges[m].nr:edges[m].nl;
#endif
    int k=rnd((long long)h1*normal,26);
    *along=mul(k,slope,12);
    return -side*k;
   }
  }
  if(m==stop)break;
 }
 return 0;
}
#ifdef DUSK_TA
static unsigned impact24;
#endif
static int wallAxes25(int origin,int start,int curve,Axes25 axis){
#ifdef DUSK_TA
 impact24=0;
#endif
 int sum=0,forward=0,bits=0;
 int corners=4;
#ifdef TOUR21
 // For any orientation |x| <= r + round(f*|sin|), |z| <= f+r.
 // At f+r <= 14000 the Q12 z^2 term is below 4*12288.
 // Skip only when every sweepWall would take its initial zero return.
 // Do not skip the decay of old impulses or the reset of contact flags.
 int fmax=grip21->nose>-grip21->tail?grip21->nose:-grip21->tail;
 int rmax=grip21->noseHalf>grip21->tailHalf?grip21->noseHalf:grip21->tailHalf;
 int reach=rmax+rotate25(fmax,mag(axis.sn))+4*mag(curve);
 if(fmax+rmax<=14000&&mag(origin)<WALL_INTERIOR30&&mag(car.x)<WALL_INTERIOR30-reach)
  corners=0;
#endif
 for(int j=0;j<corners;j++){
#ifdef TOUR21
  int f=j<2?grip21->nose:grip21->tail;
  int r=(j<2?grip21->noseHalf:grip21->tailHalf)*((j&1)?-1:1);
#else
  int f=j<2?8827:-8700,r=(j<2?3023:3129)*((j&1)?-1:1);
#endif
  int x=rotate25(r,axis.cs)+rotate25(f,axis.sn);
  int z=rotate25(f,axis.cs)-rotate25(r,axis.sn);
  int end=car.x+x-mul(z,z,12)*curve/12288;
  int ds,dx=sweepWall(origin,start,end,car.s+z,&ds);
#ifdef DUSK_TA
  // Original 157A80 records only a new first wheel contact. Keep both
  // components of its normal displacement before aggregation or damping.
  if(dx&&!bits&&!(car.impacts&(1<<j)))impact24=(unsigned)dx*dx+(unsigned)ds*ds;
#endif
  if(dx){sum+=dx;forward+=ds;bits|=1<<j;}
 }
 int hit=bits&&!car.impacts;
 car.impacts=bits;
 if(sum||forward){
  car.push=clamp(sum,-40960,40960);car.forward=clamp(forward,-40960,40960);
 }else if(car.push|car.forward){
  car.push=mul(car.push,28836,16);car.forward=mul(car.forward,28836,16);
 }
 car.wall=sum<0?1:sum>0?-1:0;
 if(car.contact)car.contact--;
 if(bits){
  if(hit&&!car.contact)car.hits++;
  car.contact=24;
 }
 // Independent GBA anti-stall. Ordinary glancing contacts and active
 // steering never enter this branch. Follow the local rail, not zero yaw.
 if(bits&&car.wall*car.path>25*256&&!car.stick){
  if(++car.rubbing>24){
   int m=car.s>>12;
   int gradient=widthAtRow(m+1,car.wall)-widthAtRow(m,car.wall);
   int tangent=car.wall*mul(gradient,58671,14);
   car.path=follow(car.path,tangent,448);
   car.body=car.path+car.slip;
   car.assists++;
  }
 }else car.rubbing=0;
 return hit;
}
static inline __attribute__((unused)) int wallStep(int origin,int start,int curve){
 return wallAxes25(origin,start,curve,axes25(car.body));
}
static int wallLoss(int u){
 // Neither a stored wall impulse nor any accumulated loss to apply.
 // The trailing-car boost only clears a penalty, it never creates one.
 if(!(car.push|car.forward|car.penalty))return 0;
 int amount=0;
 if(u>409){
#ifdef P28_SURFACE
  int world=surfaceWorld28(mesh,ROAD_END,car.s>>12);
#else
  int world=mesh[car.s>>12].world;
#endif
  int magWorld=mul(mag(car.push)+mag(car.forward),world,12);
#ifdef TOUR21
  if(courseId<2)magWorld=mul(magWorld,9830,16);
  amount=mul(magWorld,94372,8);
  car.penalty=clamp(car.penalty+mul(magWorld,power21PenaltyGrowth(),16),0,power21PenaltyCap());
#else
  amount=mul(magWorld,94372,8);
  car.penalty=clamp(car.penalty+mul(magWorld,91750,16),0,18*4096);
#endif
 }
#ifdef TWIN_VS_BOOST29
 car.penalty=twinPenalty29(car.penalty);
#endif
 if(u>2048)amount+=mul(car.penalty,86283,16);
 car.penalty-=car.penalty/700;
 return amount;
}
// Snapshot only the mutable drive channels; retain the live input, clock,
// scoring, route checkpoints and gearbox. A scrape is not a recovery.
static int recoverRoad(void){
 int invalid=0;
 for(int j=0;j<4;j++)invalid+=!(car.surface[j]&240);
 if(!invalid){
  car.saved=1;
  car.safe=(Kinematic){car.s,car.x,car.path,car.v,car.slip,car.deltaQ,car.velocityYaw,car.spin,car.trackRate,car.memory,car.loadQ,car.error,car.oldError,car.lastError,car.push,car.forward,car.velFrac,car.rem};
 }else if(invalid>=3&&car.saved){
  Kinematic p=car.safe;
  car.s=p.s;car.x=p.x;car.path=p.path;car.v=car.oldV=p.v;
  car.slip=p.slip;car.body=p.slip+p.path;car.deltaQ=p.deltaQ;
  car.velocityYaw=p.yaw;car.spin=p.spin;car.trackRate=p.rate;
  car.memory=p.memory;car.loadQ=p.load;car.error=p.error;car.oldError=p.old;car.lastError=p.norm;
  car.push=p.push;car.forward=p.forward;car.velFrac=p.frac;car.rem=p.rem;
  car.recovered++;car.grounded=15;
  for(int j=0;j<4;j++)car.surface[j]=16;
  return 1;
 }
 return 0;
}
