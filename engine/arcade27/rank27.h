#ifndef TOUR_RACER_RANK27
#define TOUR_RACER_RANK27
// Native original_legend_progress.cpp, 18A940 and 05D026. This is common
// profile word 496. It is independent of Legend loop 148 and car tuning.
enum { STAR_UP27=1, RACER_UP27=2, FRESH_VS27=1 };
static unsigned char rank27, rankNotice27;
static inline unsigned driverRank27(unsigned wins,unsigned finalLosses,
                                    unsigned loops,unsigned stars,unsigned versus){
    // The source skips course 0 and counts courses 1..8, including rivals
    // 28 and 29 on course 7. The separate encounter 30 is not in that mask.
    static const unsigned masks[]={
        7u<<3,7u<<6,31u<<9,7u<<18,7u<<14,7u<<21,63u<<24,1u<<17
    };
    unsigned cleared=0;
    for(unsigned i=0;i<8;i++)cleared+=(wins&masks[i])==masks[i];
    unsigned legend=cleared;
    if(loops){
        legend=loops+7;
        if(cleared==8&&((wins&(1u<<30))||finalLosses))++legend;
        if(legend>10)legend=10;
    }
    // GBA's 15 + a separate MASTER bit and Native's 16 contribute the
    // same capped minimum. Permuting menu slots 4/5 does not change it.
    unsigned minimum=10;
    for(unsigned i=0;i<8;i++,stars>>=4)if((stars&15)<minimum)minimum=stars&15;
    unsigned battle=versus/3;
    if(battle>10)battle=10;
    return legend+minimum+battle;
}
// V3 has always written zero in byte 26. A tagged zero preserves a real
// stored level even across a loop change before the next settled result.
static inline unsigned char storedRank27(unsigned level){
    return (unsigned char)(128u|level);
}
static inline unsigned char readRank27(unsigned version,unsigned byte,unsigned fallback){
    return (unsigned char)(version==3&&byte>=128&&byte<=158?byte-128:fallback);
}
static inline unsigned char ranked27(unsigned char *rank,unsigned next,int starUp){
    unsigned flags=starUp?STAR_UP27:0;
    if(next>*rank){*rank=(unsigned char)next;flags|=RACER_UP27;}
    return (unsigned char)flags;
}
#endif
