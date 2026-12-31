#ifndef TOUR_COLOR_BODY46_H
#define TOUR_COLOR_BODY46_H
// Include after garage/turn22/turn.h and lamp34/lamp.h.
// Player32 token streams stay shared. Only the literal dictionaries differ.
extern const u32 rivalWords46[],rivalQuad46[];
static const u8 mapPeer9[64] __attribute__((used))={0,1,2,3,4,5,6,7,48,64,80,96,112,128,144,160,16,17,18,19,20,21,22,23,24,25,26,27,28,176,192,31,32,33,34,35,36,37,38,208,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63};

// Record the exact pre-lamp canvas bytes, including the 9m colour patch.
// Every full decode resets this log. Reversal tolerates repeated addresses.
// 35 * 53 lamp streams were checked for both bounds by the packer.
static u32 cachePeer9[192] __attribute__((used));
static int cacheUsed9;
static inline void undoPeer9(u8 *dst){
    (void)dst;
    while(cacheUsed9){
        u32 saved=cachePeer9[--cacheUsed9];
        *(u8*)(0x02000000u|(saved>>8))=(u8)saved;
    }
}
static inline u16 pairPeer9(u32 x){
    return (u16)(mapPeer9[x&63]|(mapPeer9[(x>>8)&63]<<8));
}
static __attribute__((noinline)) void applyLamps46(unsigned model,unsigned pose,
                                                    unsigned lights,u8 *dst){
    const u8 *src=(const u8*)truenoArt+truenoArt[model]
                 +halfIndex34(truenoArt+35,model*53+pose);
    const u32 *table=truenoArt+LAMP_TABLE34;
    unsigned shift=lights==0?14u:lights==2?20u:26u, at=0;
    (void)at;
    cacheUsed9=(int)(lampCore34(src,dst,table,shift|32u)-cachePeer9);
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
            unsigned op=truenoArt[TURN_TABLE34+id];
            dst+=op>>16;
            *dst=pairPeer9(op);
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
            const u32 *pair=(turnArt22+34)+2*id;
            unsigned a=pair[0],b=pair[1];
            dst+=a>>16;*dst=pairPeer9(a);
            dst+=b>>16;*dst=pairPeer9(b);
        }else{
            unsigned a=(turnArt22+34)[id+4288];
            dst+=a>>16;*dst=pairPeer9(a);
        }
    }
}
// Destination is a 10,240-byte, 4-byte-aligned player-format tile canvas.
// Caller supplies model 0..34, pose 0..52, wheel -8..8 and lights 0..3.
static inline void applyBody46(unsigned model,unsigned pose,int wheel,
                               unsigned lights,u8 *canvas){
    cacheUsed9=0;
    if(lights!=1)applyLamps46(model,pose,lights,canvas);
    if(wheel)applyTurn46(model,pose,wheel,canvas);
}
#endif
