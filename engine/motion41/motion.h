#ifndef RIVAL_MOTION41_H
#define RIVAL_MOTION41_H
// R41 graphics only. Rival speed is Q16 km/h. Native's two divisors are
// 777.5999755859375 and 776.5999755859375, then 1.8849557638168335.
// Each high product approximates truncation to a 16-bit turn increment.
static struct {
    u16 front, rear;
    int steer, key;
} motion41;
static inline void advance41(int speed,int lateral,int distance){
    if(speed<=0)return;
    motion41.front+=(unsigned long long)(unsigned)speed*2930235u>>32;
    motion41.rear +=(unsigned long long)(unsigned)speed*2934008u>>32;
    // The port has no separate floating-point body/motion pair for the AI.
    // Low-pass lateral vs forward motion on Tour's local road plane.
    int x=mag(lateral);
    int turn=distance<32?0:x*12>distance?256:x*30>distance?128:0;
    int side=lateral<0?-turn:turn;
    motion41.steer+=(side-motion41.steer)*18/256;
}
static inline int phase41(unsigned a,unsigned n){
    unsigned p=(a*n+32768)>>16;
    return p>=n?0:(int)p;
}
static inline int key41(int pose,int w,int h){
    if(pose>=8 || w<36 || h<12)return 0;
    int steer=motion41.steer;
    int f=mag(steer)<56 ? phase41(motion41.front,7) :
          mag(steer)<174 ? (steer<0?13:16)+phase41(motion41.front,3) :
          (steer<0?7:10)+phase41(motion41.front,3);
    return f+32*phase41(motion41.rear,7);
}
static inline int tag41(void){
    int tag=rival.pose+64*(rival.lamps|(!!night<<1));
    return tag+(motion41.key<<8);
}
extern const u32 wheels41[];
// The first 4096 bytes of staging30 survive after the road upload. Each
// sparse plane includes the neutral samples, so a changed axle can also
// restore phase zero without reading VRAM or unpacking the body again.
static __attribute__((noinline,unused)) void axle41(unsigned at,unsigned phase,u8 *dst){
    if(!at)return;
    const u16 *h=(const u16*)((const u8*)wheels41+at);
    unsigned n=h[0];
    const u8 *p=(const u8*)(h+2),*colors=p+h[1]+phase*((n+1)>>1);
    unsigned loc=0;
    for(unsigned i=0;i<n;i++){
        unsigned d=*p++;
        if(d)loc+=d;
        else{loc=p[0]|(p[1]<<8);p+=2;}
        unsigned shift=(loc&1)*4;
        unsigned v=(colors[i>>1]>>((i&1)*4))&15;
        dst[loc>>1]=(dst[loc>>1]&~(15u<<shift))|(v<<shift);
    }
}
#endif
