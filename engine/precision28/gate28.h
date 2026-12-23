#ifndef TOUR_GATE28_H
#define TOUR_GATE28_H
// GBA physical tick = 4389/262144 seconds. Absolute timestamps are rounded
// separately, so a 1/6000 s interval has either 100 or 101 ticks.
static inline unsigned clock28(unsigned frames){
    return (unsigned)(((unsigned long long)frames*26334000u+131072u)>>18);
}
typedef struct {unsigned char lag[4];} Stamp28;
static unsigned precise28(unsigned frames,unsigned lag){
    unsigned value=clock28(frames);
    // Keep the full measured residue in SRAM. The native appenders clear
    // the two low bits of each absolute crossing before differencing.
    return value>lag?(value-lag)&~3u:0;
}
// originalRaceCrossingTime uses distances along a unit gate normal then
// binary32 division, multiplication and truncation. In GBA road coordinates
// the distances are signed Q12 metres along the local centreline.
static __attribute__((noinline)) unsigned char lag28(unsigned frame,int oldQ12,int spanQ12,int gateQ12){
    int distance=gateQ12-oldQ12;
    if(!frame||spanQ12<=0||distance<0||distance>spanQ12)return 0;
    unsigned dt=clock28(frame)-clock28(frame-1);
    float fraction=(float)distance/(float)spanQ12;
    return (unsigned char)(dt-(unsigned)((float)dt*fraction));
}
#endif
