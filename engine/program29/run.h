// Imported after the precision and HUD helpers so the same gate crossing
// measurement drives the local display and the canonical photo finish.
static int syncClock29(unsigned i){
    const Car *driver=twinCar29(i);
    VsClock29 *clock=vs29.clocks+i;
    unsigned n=clock->extensions;
    int goal=ROAD_END*4096;
    int due=n<3 && driver->s>=addAt[courseId][n];
    unsigned when=VS_NO_FINISH29;
    if(driver->s>=goal){
        int old=twinOldS29(i);
        when=precise28(driver->frames,lag28(driver->frames,old,driver->tickAdvance,goal));
    }
    return (int)vsTickClock29(clock,courseId,due,when,driver->v==0);
}
static __attribute__((noinline)) void linkDrive29(void){
    int hit=key&~prev;prev=key;event=0;gateClock.refillCue=0;
    if(hit&SELECT){frontView^=1;pending=-1;skyPrepare();event=6;}
    if(rainMode)rainStep();else flockAdvance();
    if(courseId>=16 && ++snowTick==36000)snowTick=0;
    unsigned phase=vsStart29(vs29.serial);
    ++tick;
    if(phase&VS_BEEP29)event=1;
    if(phase&VS_GO29){
        twinLaunch29(vs29.buttons);
        state=RUN;tick=0;event=2;
    }
    if(phase&VS_DRIVE29){
        if(flash>0)--flash;
        int stopped=vs29.clocks[0].brake|(vs29.clocks[1].brake<<1);
        if(twinStep29(vs29.buttons,stopped))event=3;
        for(unsigned i=0;i<2;i++){
            int add=syncClock29(i);
            if(i==vs29.local)clockAdvance(&gateClock,add);
        }
        if(sector<ACTIVE.sections-1&&car.gate[sector]){sector++;flash=94;event=4;}
        if(vs29.clocks[0].expired||vs29.clocks[1].expired)twinCollisions29(0);
        vs29.outcome=vsOutcome29(vs29.clocks,vs29.clocks+1,vs29.outcome);
    }
    // Never include camera, draw timing, audio or other local state here.
    unsigned signature=twinSignature29()^(vs29.serial*257u);
    for(int i=0;i<2;i++){
        const VsClock29 *c=vs29.clocks+i;
        signature=33*signature+(unsigned)c->remaining+7*c->extensions+3*c->brake+c->expired;
    }
    vs29.sig=(u16)(signature^(signature>>16));
}
