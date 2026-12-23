#ifndef RACE_CUES24_H
#define RACE_CUES24_H
// Dry engine cues from original_engine_playback.cpp and original_engine_control.cpp.
// boostMode23, selected by the existing R23 engine row, accounts for all
// auxiliary-loop exceptions, including the Levin A Step 3 boundary.
typedef struct {
    unsigned short pattern;
    unsigned char kind,prevGear,prevGas,cooldown,decay;
} RaceCues24;
static RaceCues24 raceCues24;
static inline void startCues24(unsigned model,int level,int package,int exhaust,int special,unsigned mode){
    int kind=0;
    if(mode){
        if(model==19 && exhaust && special)kind=S_BACKFIRE24;
        else if(level && !(model==1 && package==0 && level>3))kind=S_RELEASE24;
    }
    raceCues24=(RaceCues24){0,(u8)kind,0,0,0,31};
}
// car.seed already contains the first draw used by the shared steering RNG.
// Never let a presentation cue alter driving or persisted randomness.
static inline int engineCue24(int gear,int rpm,int gas,int suppress,
                              unsigned firstDraw,unsigned mode,int previousBoost){
    RaceCues24 *q=&raceCues24;
    if(!q->kind)return -1;
    int out=-1;
    if(q->kind==S_BACKFIRE24){
        if(gas){q->decay=0;q->pattern=0;}
        else if(q->decay<31){
            ++q->decay;
            // Evo III family maximum is 9000. Normalized RPM > .5 at >4700.
            if(q->decay==5 && rpm>4700){
                unsigned r=(firstDraw>>16)&32767;
                q->pattern=backfire24[r-3*((r*43691u)>>17)];
            }
            if(q->pattern&32768)out=S_BACKFIRE24;
            q->pattern=(u16)(q->pattern*2u);
        }
    }else{
        int shift=gear>q->prevGear && gear!=1 && gas;
        int lift=gear==q->prevGear && q->prevGas && !gas;
        if(!suppress && !q->cooldown && (shift||lift)){
            // Match controller draw order at idle and when boost falls.
            unsigned d=firstDraw;
            if(rpm<(int)(mode>>2))d=d*1103515245u+12345u;
            if(!gas||previousBoost>=100)d=d*1103515245u+12345u;
            unsigned r=(d>>16)&32767;
            q->cooldown=(u8)(10+r-20*((r*52429u)>>20));
            out=S_RELEASE24;
        }
        if(q->cooldown)--q->cooldown;
        q->prevGas=(u8)gas;
        q->prevGear=(u8)gear;
    }
    return out;
}
#endif
