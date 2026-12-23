#include <stdint.h>
#include <math.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
enum{ A=1, B=2 };
typedef struct {int v,slip,contactAngle;} Car;
static Car car;
static int clamp(int v,int a,int b){return v<a?a:v>b?b:v;}
static int mul(int a,int b,int q){return (int)(((int64_t)a*b+(1<<(q-1)))>>q);}
static int sine12(int v){return (int)round(32768*sin(v*3.141592653589793/46080.));}
#include "spin.h"
unsigned counter25(unsigned v,int slip,int steer,unsigned keys){
    car.v=v;car.slip=slip;car.contactAngle=steer;
    spinFront25=spinRear25=0;
    advanceSpin25(keys);
    return ((unsigned)spinRear25<<16)|spinFront25;
}
unsigned test25(unsigned model,unsigned pose,int lock,unsigned f,unsigned r,unsigned prior,u8 *canvas){
    SpinPair25 p;
    spinFront25=f;spinRear25=r;
    unsigned mask=selectSpin25(model,pose,lock,&p);
    applySpin25(canvas,p,mask,prior);
    return mask;
}
