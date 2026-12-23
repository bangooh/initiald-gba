// Stock Trueno and Levin. One counter per axle, as the Native contact
// increments are identical left/right. No write to the vehicle state.
#ifndef SPIN25_H
#define SPIN25_H
extern const u32 spinArt25[];
static u16 spinFront25,spinRear25;

static inline unsigned spinIncrement25(unsigned speed){
    // 0x4320F66E * (Q8 km/h / (3.6*256)) == 2930235 / 2^24.
    return ((unsigned long long)speed*2930235u)>>24;
}
static __attribute__((noinline)) void advanceAxles54(const Car *wheelCar,unsigned keys,u16 *f,u16 *r){
    int v=wheelCar->v;
    if(v<=0)return;
    int front=v,rear=v;
    // Original code projects per-wheel velocity onto the axle heading.
    // R24 stores road-frame motion, so use its slip and steer angles.
    int rearLoss=32768-clamp(sine12(23040-wheelCar->slip),0,32768);
    if(keys&B){
        int frontLoss=32768-clamp(sine12(23040-wheelCar->slip-wheelCar->contactAngle),0,32768);
        front-=mul(v,frontLoss,15);
        rear-=mul(v,rearLoss,15);
    }
    if(keys&A)rear+=mul(clamp(v*50,0,110592),rearLoss,15);
    *f+=spinIncrement25(front);
    *r+=spinIncrement25(rear);
}

static inline void advanceSpin25(unsigned keys){
    advanceAxles54(&car,keys,&spinFront25,&spinRear25);
}

enum { SPIN_FRONT25=17, SPIN_REAR25=23 };
typedef struct { unsigned front,rear; } SpinPair25;
static inline unsigned spinPhase25(unsigned counter,unsigned n){
    unsigned phase=(counter*n+32768u)>>16;
    return phase<n?phase:0;
}
static inline unsigned selectSpin25(unsigned model,unsigned pose,int lock,SpinPair25 *pair){
    const u32 *group=spinArt25+model*(18*53)+pose;
    pair->rear=group[0];
    pair->front=group[(9+lock)*53];
    // A fully occluded rim never invalidates the body cache.
    return (pair->front?spinPhase25(spinFront25,SPIN_FRONT25):0)|
           (pair->rear?spinPhase25(spinRear25,SPIN_REAR25)<<5:0);
}

// A command addresses a complete colour sequence for one OBJ pixel.
// Restoring phase zero needs no copy of the body or previous pixel values.
static __attribute__((noinline)) void drawSpin25(u8 *canvas,unsigned command,unsigned phase){
    const u32 *ops=spinArt25+(u16)command;
    const u8 *colours=(const u8*)spinArt25+phase;
    for(unsigned i=command>>16;i;i--){
        unsigned code=*ops++;
        canvas[code>>18]=colours[code&0x3ffff];
    }
}
static inline void applySpin25(u8 *canvas,SpinPair25 spin,unsigned phase,unsigned prior){
    unsigned changed=phase^prior;
    if(changed&31)drawSpin25(canvas,spin.front,phase&31);
    if(changed>>5)drawSpin25(canvas,spin.rear,phase>>5);
}
#endif
