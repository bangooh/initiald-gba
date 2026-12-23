#ifndef TOUR_TWIN29_H
#define TOUR_TWIN29_H
// Include after rival/battle.h. Both machines use physical link order throughout.
// The input transport, start/finish rules, clock and result UI belong to the caller.
#ifdef TWIN_VS_BOOST29
#include "../vsrules29/boost29.h"
#endif

typedef struct {
    u8 model,gearbox;
    Tune22 tune;
    u8 paint;
} TwinSeat29;
enum { TWIN_SEAT_WORDS29=9 };
_Static_assert(sizeof(Tune22)==16,"expected the 16-byte R22 tune record");
static inline int twinSeatValid29(const TwinSeat29 *s){
    return s && s->model<35 && s->gearbox<3 && s->paint<64 &&
           s->paint<carsInfo20[s->model].colors && tuneValid22(&s->tune,s->model);
}
// The descriptor is nine link words. Never transmit a pointer, native struct
// padding, driver identity, mutable progress or any part of the local save file.
static inline void twinPack29(u16 dst[TWIN_SEAT_WORDS29],const TwinSeat29 *s){
    const u8 *b=(const u8*)&s->tune;
    dst[0]=(u16)(s->model|((unsigned)s->gearbox<<8)|((unsigned)s->paint<<10));
    for(unsigned i=0;i<8;i++)dst[i+1]=(u16)(b[2*i]|(b[2*i+1]<<8));
}
static inline int twinUnpack29(TwinSeat29 *s,const u16 src[TWIN_SEAT_WORDS29]){
    TwinSeat29 x;
    x.model=(u8)src[0];
    x.gearbox=(u8)((src[0]>>8)&3);
    x.paint=(u8)(src[0]>>10);
    u8 *b=(u8*)&x.tune;
    for(unsigned i=0;i<8;i++){
        b[2*i]=(u8)src[i+1];
        b[2*i+1]=(u8)(src[i+1]>>8);
    }
    if(!twinSeatValid29(&x))return 0;
    *s=x;
    return 1;
}

typedef struct {
    Car pose;
    const PowerCurve21 *base;
    int cap,growth,tach,oldS;
    unsigned phase,impact;
} TwinDriver29;
static struct {
    TwinSeat29 seats[2];
    TwinDriver29 drivers[2];
    PowerCurve21 tunes[2];
    int local,collisions,leader,passes,contacts,cool;
#ifdef TWIN_VS_BOOST29
    int boost,applying,gap;
#endif
} twin29;

static inline unsigned twinLocal29(void){return (unsigned)twin29.local;}
static inline const TwinSeat29 *twinSeat29(unsigned i){return &twin29.seats[i];}
static inline const Car *twinCar29(unsigned i){return &twin29.drivers[i].pose;}
static inline int twinOldS29(unsigned i){return twin29.drivers[i].oldS;}
static inline void twinCollisions29(int enabled){twin29.collisions=!!enabled;}
#ifdef TWIN_VS_BOOST29
static inline void twinBoost29(int enabled){twin29.boost=!!enabled;}
// In wallLoss, call after adding the current wall impulse and before reading
// either persistent loss term. Outside a paired solver call this is identity.
static int twinPenalty29(int penalty){
    return vsPenalty29(penalty,twin29.applying,twin29.gap);
}
#else
static inline void twinBoost29(int enabled){(void)enabled;}
#endif

// A vehicle state is all 32-bit words. Fixed-size copies let the ARM compiler
// use aligned word transfers instead of the byte-oriented runtime memcpy.
static __attribute__((noinline)) void twinCopy29(Car *dst,const Car *src){
    const u8 *p=(const u8*)src;
    u8 *q=(u8*)dst;
    unsigned i=0;
    for(;i+24<=sizeof(Car);i+=24)
        __builtin_memcpy(__builtin_assume_aligned(q+i,4),__builtin_assume_aligned(p+i,4),24);
    for(;i<sizeof(Car);i+=4)
        __builtin_memcpy(__builtin_assume_aligned(q+i,4),__builtin_assume_aligned(p+i,4),4);
}
_Static_assert(sizeof(Car)%4==0 && _Alignof(Car)>=4,"aligned R16 physics state");

static void twinBind29(unsigned i,unsigned stopMask){
    TwinDriver29 *d=twin29.drivers+i;
    const TwinSeat29 *s=twin29.seats+i;
    drivingModel20=s->model;
    gripSelect21(s->model,courseId);
    // Online roadModeOverride is zero, even if the last race was a Legend.
    gripEnemy21(0);
    powerCurve21=d->base;
    powerCap21=d->cap;
    powerGrowth21=d->growth;
    powerTach21=d->tach;
    powerPhase21=d->phase;
    autoBrake=(int)((stopMask>>i)&1u);
#ifdef DUSK_TA
    impact24=d->impact;
#endif
}
static void twinSave29(unsigned i){
    TwinDriver29 *d=twin29.drivers+i;
    d->tach=powerTach21;
    d->phase=powerPhase21;
#ifdef DUSK_TA
    d->impact=impact24;
#endif
}

// Publish only after both solvers. Keep the art/clock caches across ticks.
static void twinShow29(int braking){
    const Car *peer=twinCar29(twinLocal29()^1u);
    rival.s=peer->s;
    rival.x=peer->x;
    rival.v=peer->v;
    rival.side=peer->x<car.x?-1:1;
    rival.preLead=peer->s>car.s;
    rival.passes=twin29.passes;
    rival.contact=twin29.contacts;
    rival.cool=twin29.cool;
    rival.lamps=2*!!night+!!braking;
}

static __attribute__((noinline)) int twinStart29(unsigned local,const TwinSeat29 seats[2]){
    if(local>=2 || (unsigned)courseId>=18 || !seats ||
       !twinSeatValid29(seats) || !twinSeatValid29(seats+1))return 0;
    twin29.local=(int)local;
    twin29.collisions=1;
    twin29.leader=-1;
    twin29.passes=twin29.contacts=twin29.cool=0;
#ifdef TWIN_VS_BOOST29
    twin29.boost=twin29.applying=twin29.gap=0;
#endif
    for(unsigned i=0;i<2;i++){
        const TwinSeat29 *s=seats+i;
        TwinDriver29 *d=twin29.drivers+i;
        twin29.seats[i]=*s;
        drivingModel20=s->model;
        tuning22=s->tune;
        gripEnemy21(0);
        resetCar();
        car.x=grid22[courseId*2+i];
        car.manual=s->gearbox==1;
        car.plus=s->gearbox==2;
        d->oldS=car.s;
        d->cap=powerCap21;
        d->growth=powerGrowth21;
        d->base=powerCurve21;
        // tunePower22 uses one temporary curve. A driver's immutable tuned
        // base must survive both the second reset and the next gap boost.
        if(powerCurve21==&powerLive22){
            twin29.tunes[i]=powerLive22;
            d->base=&twin29.tunes[i];
        }
#ifdef DUSK_TA
        impact24=0;
#endif
        twinCopy29(&d->pose,&car);
        twinSave29(i);
    }
    // Tune22 is read by resetCar only. The hot solver uses the cached curve.
    // Keep the menu, audio and garage metadata local for the whole race.
    tuning22=seats[local].tune;
    twinBind29(local,0);
    twinCopy29(&car,&twin29.drivers[local].pose);
    rival.pose=rival.shown=rival.gapShown=rival.speedShown=rival.clockShown=-1;
    rival.win=rival.brakeAge=rival.following=rival.goalGap=0;
    rival.speedRemainder=rival.stationRemainder=0;
    rival.lightAge=0;
    twinShow29(0);
    return 1;
}
static inline unsigned twinKeys29(unsigned value){
    return value&(A|B|LEFT|RIGHT|L|R);
}
static void twinLaunch29(const u16 keys[2]){
    // Match the R16 GO edge so holding a shift button during the countdown
    // never becomes a new manual shift on one of the two machines.
    for(unsigned i=0;i<2;i++)twin29.drivers[i].pose.previous=(int)twinKeys29(keys[i]);
    car.previous=twinCar29(twinLocal29())->previous;
}

// Native online_race_simulation.cpp reads both published actors at the
// beginning of the tick. In GBA road space, express slot 0 in slot 1's
// rotated frame, reuse the R23 planar intersection, then rotate its single
// separation vector back to the common tangent plane.
static __attribute__((noinline)) int twinContact29(void){
    Car *a=&twin29.drivers[0].pose,*b=&twin29.drivers[1].pose;
    int dx=b->x-a->x,dz=b->s-a->s;
    int x=0,z=0,hit=0;
    if(twin29.collisions && a->s<ROAD_END*4096 && b->s<ROAD_END*4096 &&
       mag(dx)<6*4096 && mag(dz)<6*4096){
        const GripShape21 *pa=shapes21+twin29.seats[0].model;
        const GripShape21 *pb=shapes21+twin29.seats[1].model;
        int sn=sine12(b->body),cs=sine12(23040-b->body);
        int rel=a->body-b->body;
        int localX=0,localZ=0;
        hit=body23(rot23(cs,-sn,dx,dz),rot23(sn,cs,dx,dz),
                   sine12(rel),sine12(23040-rel),
                   pa->noseHalf,pa->nose,pb->noseHalf,pb->nose,&localX,&localZ);
        if(hit){
            x=rot23(cs,sn,localX,localZ);
            z=rot23(-sn,cs,localX,localZ);
        }
    }
    a->peerTouch=b->peerTouch=hit;
    a->peerX=response23(hit,x,a->peerX);
    a->peerZ=response23(hit,z,a->peerZ);
    b->peerX=response23(hit,-x,b->peerX);
    b->peerZ=response23(hit,-z,b->peerZ);
    if(twin29.cool)--twin29.cool;
    if(!hit || twin29.cool)return 0;
    ++twin29.contacts;
    twin29.cool=20;
    return 1;
}

static __attribute__((noinline)) int twinStep29(const u16 keys[2],unsigned stopMask){
    TwinDriver29 *d=twin29.drivers;
    d[0].oldS=d[0].pose.s;
    d[1].oldS=d[1].pose.s;
    int sound=twinContact29();
    unsigned drive[2];
    for(unsigned i=0;i<2;i++){
        twinBind29(i,stopMask);
        drive[i]=twinKeys29(keys[i]);
        if(autoBrake)drive[i]&=~(unsigned)A;
#ifdef TWIN_VS_BOOST29
        twin29.gap=d[i].oldS-d[i^1u].oldS;
        twin29.applying=twin29.boost;
        powerCurve21=vsPower29(d[i].base,&powerLive22,twin29.boost,twin29.gap);
#endif
        // Pair contact and both old positions are already frozen. Solver
        // writes may go straight to this seat, never through the HUD copy.
        motionCar30=&d[i].pose;
        int wall=updateCar(drive[i],curveAtS30(d[i].pose.s));
#ifdef TWIN_VS_BOOST29
        twin29.applying=0;
        powerCurve21=d[i].base;
#endif
        if(i==twinLocal29() && wall)sound=1;
        twinSave29(i);
    }
    motionCar30=&car;
    if(d[0].pose.s!=d[1].pose.s){
        int leader=d[1].pose.s>d[0].pose.s;
        if(twin29.leader>=0 && twin29.leader!=leader && d[0].pose.frames>60)
            ++twin29.passes;
        twin29.leader=leader;
    }
    // Publish the completed local pose once. Slot 1 metadata is already bound.
    unsigned local=twinLocal29();
    if(local==0)twinBind29(0,stopMask);
    twinCopy29(&car,&d[local].pose);
    unsigned other=local^1u;
    twinShow29((drive[other]&B)||((stopMask>>other)&1u));
#ifdef DUSK_AUDIO
    advanceSpin25(drive[local]);
#ifdef ORIGINAL_CAMERA39
    // Same physical inputs and axle integration as the other console.
    advanceAxles54(&d[other].pose,drive[other],&motion41.front,&motion41.rear);
#endif
#endif
    return sound;
}

// Compact gameplay consistency check. Exclude local display state, pointers,
// framebuffer timing and padding. The caller mixes in tick and race clocks.
static __attribute__((noinline)) u16 twinSignature29(void){
    u32 h=5381;
    for(unsigned i=0;i<2;i++){
        const TwinDriver29 *d=twin29.drivers+i;
        const Car *c=&d->pose;
        const TwinSeat29 *s=twinSeat29(i);
#define TWIN_MIX29(v) h=(h*33u)^(u32)(v)
        TWIN_MIX29((u32)s->model|((u32)s->gearbox<<8)|((u32)s->tune.level<<16)|((u32)s->tune.package<<24));
        TWIN_MIX29(c->s);TWIN_MIX29(c->x);TWIN_MIX29(c->v);TWIN_MIX29(c->velFrac);
        TWIN_MIX29(c->path);TWIN_MIX29(c->slip);TWIN_MIX29(c->gear);TWIN_MIX29(c->rpm);
        TWIN_MIX29(c->rack);TWIN_MIX29(c->spin);TWIN_MIX29(c->penalty);
        TWIN_MIX29(c->peerX);TWIN_MIX29(c->peerZ);TWIN_MIX29(c->grounded);
        // The hold can differ before gear or speed changes (e.g. first gear).
        // Preserve the zero-hold row and the same 16-bit stream width.
        TWIN_MIX29(c->previous);TWIN_MIX29((u32)c->shift|((u32)c->hold<<8));TWIN_MIX29(c->velocityYaw);
        TWIN_MIX29(d->tach);TWIN_MIX29(d->phase);
#undef TWIN_MIX29
    }
    return (u16)(h^(h>>16));
}
#endif
