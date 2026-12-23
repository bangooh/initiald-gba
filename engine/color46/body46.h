#ifndef TOUR_COLOR_BODY46_H
#define TOUR_COLOR_BODY46_H
// Include after garage/turn22/turn.h and lamp34/lamp.h.
// Player32 token streams stay shared. Only the literal dictionaries differ.
extern const u32 rivalWords46[],rivalQuad46[];
extern const u32 rivalLamps46[],rivalTurn46[],rivalTrueno46[];

static __attribute__((noinline)) void applyLamps46(unsigned model,unsigned pose,
                                                    unsigned lights,u8 *dst){
    const u8 *src=(const u8*)truenoArt+truenoArt[model]
                 +halfIndex34(truenoArt+35,model*53+pose);
    const u32 *table=rivalLamps46+(lights?lights-1:0)*(TURN_OFFSETS34-LAMP_TABLE34);
#if defined(__arm__) && !defined(__thumb__) && !defined(LAMP34_PORTABLE)
    // lampCore34 must preserve all eight colour bits if shift==24.
    lampCore34(src,dst,table,24);
#else
    for(;;){
        unsigned id=*src++,extra=0;
        if(!id)return;
        if(id>=NIBBLE_START34){
            unsigned b=*src++;
            if(id>=LONG_START34){
                id=LONG_INDEX34+((id-LONG_START34)<<8)+b;
                extra=*src++;
            }else{
                id=NIBBLE_START34+((id-NIBBLE_START34)<<4)+(b>>4);
                extra=b&15;
            }
        }else if(id>=WIDE_START34)extra=*src++;
        unsigned op=table[id]+extra;
        unsigned ink=op>>24,n=(op>>12)&3;
        dst+=op&4095;
        if(ink!=63)for(unsigned i=0;i<=n;++i)dst[i]=(u8)ink;
        dst+=n;
    }
#endif
}
static __attribute__((noinline)) void applyTurn46(unsigned model,unsigned pose,
                                                 int lock,u8 *canvas){
    u16 *dst=(u16*)canvas;
    if(!model){
        const u8 *src=(const u8*)(truenoArt+TURN_DATA34)
                     +halfIndex34(truenoArt+TURN_OFFSETS34,pose*17u+(unsigned)(lock+8));
        for(;;){
            unsigned id=*src++;
            if(!id)return;
            if(id>=253)id=253+((id-253)<<8)+*src++;
            unsigned op=rivalTrueno46[id];
            dst+=op>>16;
            *dst=(u16)op;
        }
    }
    const u8 *base=(const u8*)turnArt22+turnArt22[model-1];
    unsigned slot=16*pose+(unsigned)(lock+8-(lock>0));
    const u8 *src=base+((const u16*)base)[slot];
    // The high byte of a remapped colour pair can now set bit 15. Shift by
    // 16 and work in halfwords. The old 15-bit byte displacement is unsafe.
    for(;;){
        unsigned id=*src++;
        if(!id)return;
        if(id>=192)id=192+((id-192)<<8)+*src++;
        if(id<4288){
            const u32 *pair=rivalTurn46+2*id;
            unsigned a=pair[0],b=pair[1];
            dst+=a>>16;*dst=(u16)a;
            dst+=b>>16;*dst=(u16)b;
        }else{
            unsigned a=rivalTurn46[id+4288];
            dst+=a>>16;*dst=(u16)a;
        }
    }
}
// Destination is a 10,240-byte, 4-byte-aligned player-format tile canvas.
// Caller supplies model 0..34, pose 0..52, wheel -8..8 and lights 0..3.
static inline void applyBody46(unsigned model,unsigned pose,int wheel,
                               unsigned lights,u8 *canvas){
    if(lights!=1)applyLamps46(model,pose,lights,canvas);
    if(wheel)applyTurn46(model,pose,wheel,canvas);
}
#endif
