#ifndef TOUR_COLOR_SPIN46_H
#define TOUR_COLOR_SPIN46_H
// Optional independent rival counter. Include after spin44/rear.h.
// Use spinIncrement25(rival.v) each simulation tick to advance a u16 counter.
// Do not borrow the player's global spinFront25 or spinRear25.
static inline unsigned chooseSpin46(unsigned model,unsigned pose,int lock,
                                    unsigned counter,SpinPair25 *pair){
    unsigned phase=0;
    if(model<2){
        const u32 *group=spinArt25+model*(18*53)+pose;
        pair->front=group[(9+lock)*53];
        pair->rear=group[0];
        if(pair->front)phase=spinPhase25(counter,SPIN_FRONT25);
    }else{
        pair->front=0;
        pair->rear=rear44[(model-2)*53+pose];
    }
    if(pair->rear)phase|=spinPhase25(counter,SPIN_REAR25)<<5;
    return phase;
}
static inline void drawSpin46(u8 *canvas,unsigned command,unsigned phase){
    wheelPixelsW5(canvas,command,phase,1);
}
static inline void applySpin46(unsigned model,u8 *dst,SpinPair25 spin,
                               unsigned phase,unsigned prior){
    if(model>=2){
        if(phase!=prior)drawRear44(dst,spin.rear,phase>>5);
        return;
    }
    unsigned changed=phase^prior;
    if(changed&31)drawSpin46(dst,spin.front,phase&31);
    if(changed>>5)drawSpin46(dst,spin.rear,phase>>5);
}
#endif
