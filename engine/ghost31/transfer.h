#ifndef TOUR_GHOST31_TRANSFER_H
#define TOUR_GHOST31_TRANSFER_H
// Aligned EWRAM -> EWRAM on the first quiet result tick. The scanline
// window still owns DMA3. Four-word chunks use burst transfers on ARM.
typedef unsigned word31 __attribute__((may_alias));
static __attribute__((noinline)) void copyGhost31(void *dst,const void *src,unsigned count){
    word31 *d=dst;
    const word31 *s=src;
    while(count>=16){
        word31 a=s[0],b=s[1],c=s[2],e=s[3];
        d[0]=a;d[1]=b;d[2]=c;d[3]=e;
        d+=4;s+=4;count-=16;
    }
    while(count>=4){*d++=*s++;count-=4;}
}
#define GHOST31_COPY copyGhost31
#endif
