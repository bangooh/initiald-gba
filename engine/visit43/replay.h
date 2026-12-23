// Private post-race capture for the last Legend duel. Never aliases the
// saved time-attack ghost. The road texture DMA is complete on RUN 1.
#ifndef TOUR_REPLAY43_H
#define TOUR_REPLAY43_H
typedef struct {
    u16 s,t;                // Q3 metres on the 7552 m Akina route
    signed char x,z,bend;   // Q4 metres and preview heading
    u8 lamps;
} Pose43;
typedef struct __attribute__((may_alias)) {
    unsigned length,frames;
    Pose43 best[1667],ring[1200];
} Film43;
#define film43 ((Film43*)(roadImage+4096))
_Static_assert(4096+sizeof(Film43)<=sizeof(roadImage),"replay staging");
// Native/src/ending_replay.h starts after the first strict 43% crossing.
// Capture endpoints at 20Hz and retain the exact source ticks separately.
static __attribute__((noinline)) void sample43(unsigned brake){
    Film43 *f=film43;
    unsigned age=car.frames-1u;
    if(!age)f->length=0;
    f->frames=age+1;
    unsigned n=f->length;
    int start=n<5000 && (n || car.s>(int)((long long)ROAD_END*4096*43/100));
    if(start)f->length=n+1;
    if(age%3&&(!start||n%3))return;
    int a=clamp(car.s>>12,0,ROAD_END),b=clamp(a+28,0,ROAD_END);
    int turn=(i16)(route[b].angle-route[a].angle);
    Pose43 p={(u16)clamp((car.s+256)>>9,0,65535),
              (u16)clamp((rival.s+256)>>9,0,65535),
              clamp(car.x>>8,-128,127),clamp(rival.x>>8,-128,127),
              clamp(turn>>6,-72,72),!!brake|((rival.lamps&1)<<1)};
    if(!age || !(age%3))f->ring[age%3600/3]=p;
    if(start&&!(n%3))f->best[n/3]=p;
}
#endif
