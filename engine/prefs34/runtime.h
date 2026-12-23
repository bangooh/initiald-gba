#ifndef CUP34_RUNTIME
#define CUP34_RUNTIME
// 17D2A0. Inputs come from the simulated vehicle. The cup is read-only,
// separate from steering, engine, collision counters and the race RNG.
typedef struct {
    unsigned frame;
    u8 page,mode,severity;
} Cup34;
static Cup34 cup34;
static u8 start34,view34;
static void resetCardRace34(void){
    cup34=(Cup34){.page=29};
    start34=view34=0;
}
static int allowChord34(void){
    return (options34&OPT_RETIRE34)&&!stage&&
        ((mode19==ATTACK&&timedMode==LIMIT_DRIVE)||mode19==CHALLENGE||mode19==STREET);
}
static void buttonLevels34(unsigned key34){
    if(key34&START){if(start34<4)++start34;}else start34=0;
    if(key34&SELECT){if(view34<4)++view34;}else view34=0;
}
static int forceExit34(GateClock *clock,int positive){
    if(positive&&start34&&start34<4&&view34&&view34<4){
        start34=view34=4;
        clock->remaining=clock->shown=0;
        clock->refilling=0;
        return 1;
    }
    return 0;
}
static void advanceCup34(Cup34 *c,int moving,int rough,int side,unsigned strength){
    if(c->mode<3)c->mode=rough?2:moving?1:0;
    if(side){
        c->mode=side<0?4:3;
        c->severity=(u8)strength;c->frame=0;
    }
    int water=29,f;
    if(c->mode==1){
        f=c->frame%14;water=f<=6?26+f:40-f;
    }else if(c->mode==2){
        f=c->frame%7;water=f<=2?22+4*f:36-4*(f-3);
    }else if(c->mode>=3){
        static const u8 shape[6][3]={{45,15,1},{50,10,2},{59,5,6},{15,15,1},{10,10,2},{0,5,6}};
        int left=c->mode==4,sign=left?-1:1;
        const u8 *s=shape[c->severity+left*3];
        f=(int)c->frame;
        water=f<s[1]?(left?29:30)+sign*f*s[2]:s[0]-sign*(f-s[1])*s[2];
        if(c->severity==2&&f>=4&&f<=6)water=(left?63:60)+f-4;
        else if(water>59)water=59;
        else if(water<0)water=0;
        if(f>=2*s[1])c->mode=1;
    }
    c->page=(u8)water;++c->frame;
}
#endif
