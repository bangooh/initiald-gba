#ifndef RESULT_CUES_27
#define RESULT_CUES_27
// Native 0709E0. Entry phase 0 occupies ticks 0..30, phase 1 ticks
// 31..91. Counter is sampled before the confirm edge. Only the GBA
// page owner decides whether a new input advances to the next page.
static inline unsigned amount27(int tick,unsigned start,int delta){
    if(tick<31)return start;
    if(tick>91)tick=91;
    unsigned n=start+(int)((unsigned)delta*(unsigned)(tick-31))/60;
    return n>999999999u?999999999u:n;
}
static inline int pulse27(int tick){
    return (unsigned)(tick-31)<=60 && !((tick-31)%3);
}
static inline int notice27(int tick,int kind){
    return kind==3&&tick==61;
}
// The child enters phase 0 at frame 0. Later phase entries begin at 1.
// One basic row with the same threshold adds 151+61+31 more ticks.
static inline int upgrade27(int tick,int kind,int rows,unsigned flags){
    if(kind!=1&&kind!=2)return 0;
    if(tick==40||tick==101)return 11;
    if(tick==61||tick==122)return 12;
    if(tick<183||rows<1)return 0;
    int t=tick-183;
    for(int i=1;i<rows;i++,t-=243){
        if(t==0)return 6;
        if(t==161)return 11;
        if(t==182)return 12;
    }
    if(!t)return 6;
    if(t==31&&!(flags&(unsigned)kind))return 13;
    if(kind==1&&(flags&1u)){
        if(t==184)return 11;
        if(t==204)return 12;
    }
    return 0;
}
// Child 117F40, accepted optional part. Tick 0 is the YES edge.
// Command 10 uses owner frame modulo 3, not the child's local frame.
static inline int debitCue27(int tick,int owner){
    return tick==0?11:tick==61?6:tick>=123&&tick<=182&&(tick+owner)%3==0?5:0;
}
static inline unsigned debit27(int tick,unsigned total,unsigned cost){
    return tick<123?total+cost:tick>=182?total:total+cost-cost*(tick-122)/60;
}
#endif
