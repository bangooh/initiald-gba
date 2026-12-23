#ifndef REAR44_H
#define REAR44_H
// The two AE86s keep the existing, full-colour, both-axle path.
extern const u32 rear44[];
static inline unsigned choose44(unsigned model,unsigned pose,int lock,SpinPair25 *spin){
    if(model<2)return selectSpin25(model,pose,lock,spin);
    unsigned cmd=rear44[(model-2)*53+pose];
    spin->rear=cmd;
    return cmd?spinPhase25(spinRear25,23)<<5:0;
}
static FAST void drawRear44(u8 *dst,unsigned cmd,unsigned phase){
    const u32 *data=rear44+(cmd&65535);
    unsigned count=cmd>>16;
    const u16 *coords=(const u16 *)(data+count);
    unsigned mask=(1u<<phase)>>1;
    for(unsigned i=0;i<count;i++){
        unsigned w=data[i],at=coords[i];
        unsigned ink=(w&mask)?((w>>22)&63):((w>>28)|((at>>14)<<4));
        dst[at&16383]=ink;
    }
}
static inline void apply44(unsigned model,u8 *dst,SpinPair25 spin,unsigned phase,unsigned prior){
    if(model<2)applySpin25(dst,spin,phase,prior);
    else if(phase!=prior)drawRear44(dst,spin.rear,phase>>5);
}
#endif
