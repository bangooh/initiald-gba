#ifndef TOUR_SCREEN24_H
#define TOUR_SCREEN24_H
static Input24 input24;
static Advice24 advice24;
static void prepareAdvice24(void){
#ifdef ENABLE_PREFS34
    // Native profile flag 0x20000 suppresses a lecture after forced quit.
    if(timeUp&&retire27==RETIRE_FAST35)return;
#endif
    Input24 *s=&input24;
    s->course=courseId>>1;s->model=drivingModel20;s->manual=!!car.manual;
    s->status=timeUp?2:0;s->filtered=sample24.filtered;s->topGear=sample24.topGear;
    s->walls=sample24.walls;s->ditches=sample24.ditches;
    unsigned n=sample24.samples?sample24.samples:1;
    s->gas=(float)sample24.gas/n;s->brake=(float)sample24.brake/n;
    s->steering=(float)sample24.delta*(1.f/256.f);
    unsigned now[3],previous[3],completed=0;
    for(int i=0;i<3;i++){
        // Usui has four HUD checkpoint rows, but the source lecture
        // compares its two laps and uses checkpoint 1 as the lap crossing.
        int gate=s->course==1?1:i;
        now[i]=currentGate28(gate);completed+=car.gate[gate]!=0;
        previous[i]=meter.available[1]==2?precise28(meter.targets[1][i],comparison28[1].lag[i]):
            meter.available[1]?framesTo6000_24(meter.targets[1][i]):0;
    }
    unsigned beam=timeUp?0:currentGate28(3);
    unsigned prior=meter.available[1]==2?precise28(draft.best,comparison28[1].lag[3]):framesTo6000_24(draft.best);
    timing24(s,now,completed,beam,previous,prior);
    // The native advice compares official rankings. Same-frame ties must
    // never trigger a win, extra points, or a personal-record message.
    s->finish=timeUp?0:framesTo6000_24(car.frames);
    s->best=framesTo6000_24(draft.best);
    // Prepare once, before SRAM is updated. Back cannot change a quote or
    // accidentally compare the just-finished lap against itself.
    advice24=analyze24(s,&taSeed);
    s->finish=beam;s->best=prior;
}
static void speech24(int top){
    fillBox(3,top,234,38,SHADE);fillBox(3,top,34,38,SEA);
    for(int y=0;y<38;y++)for(int x=0;x<34;x++){
        unsigned px=coach24[y*34+x];
        if(px)screen[240*(top+y)+x+3]=(u16)(px&32767);
    }
    for(int i=0;i<3;i++){
        const char *line=line24(&input24,advice24,i);
        int width=0;
        for(const char *p=line;*p;p++)width+=letter22(0,0,*p,-1);
        int x=40;
        for(const char *p=line;*p;p++){
            if(*p==' '&&width>195)x+=2;
            else x+=letter22(x,top+4+i*11,*p,i==0?GOLD:TEXT);
        }
    }
    report[36]=advice24.kind;report[37]=advice24.index;
    report[38]=advice24.worst;report[39]=input24.filtered;
}
static void clock24(int end,int y,unsigned ticks,int ink){
    // Use the same two-digit minutes as the finish and split screens.
    char t[12];taMillis28(t,ticks/6u);
    rightText(end,y,t,NORMAL,ink);
}
static void figure24(int y,const char *label,unsigned n,int fraction){
    textRun(6,y+1,label,SMALL,ICE);
    char value[8];writeAmount19(value,fraction?n/100:n,0);
    if(!fraction){rightText(96,y,value,NORMAL,TEXT);return;}
    int len=0;while(value[len])++len;
    value[len]='.';twoDigits(value+len+1,n%100);value[len+3]=0;
    rightText(89,y,value,NORMAL,TEXT);letter22(91,y,'%',ICE);
}
static void drawAdvice24(void){
    const Input24 *s=&input24;
    taHeader("ANALYSIS",ACTIVE.caption,0);
    speech24(25);
#ifdef DUSK_AUDIO
    audioPump(1);
#endif
    fillBox(3,65,96,10,SEA);fillBox(101,65,136,10,SEA);
    textRun(6,67,"RACE DATA",SMALL,TEXT);
    rightText(96,67,gearNames[drivers[driverIndex].gearbox],SMALL,GOLD);
    textRun(104,67,s->course<2?"LAP":"SECT",SMALL,TEXT);
    rightText(177,67,s->best&&meter.available[1]!=2?"OLD FRAME":"PREV BEST",SMALL,ICE);
    rightText(233,67,"THIS RUN",SMALL,TEXT);
    figure24(78,"MAX KM/H",sample24.peak>>8,0);
    figure24(87,"BRAKE",percent24(s->brake),1);
    figure24(96,"THROTTLE",percent24(s->gas),1);
    figure24(105,"WALL HITS",s->filtered>99?100:s->filtered,0);
    figure24(114,"DITCH",s->ditches>99?100:s->ditches,0);
    figure24(123,"SLIP DEG",car.peak>>8,0);
    figure24(132,"END KM/H",car.v>>8,0);
    int count=sections24[s->course];
    for(int i=0;i<=count;i++){
        int total=i==count,y=total?130:78+(46*i/count);
        unsigned now=total?s->finish:s->now[i],old=total?s->best:s->old[i];
        int faster=old&&now&&old/6>now/6;
        if(total||!(i&1))fillBox(101,y-2,136,11,total?SEA:SHADE);
        if(total)textRun(104,y+1,"GATE",SMALL,TEXT);
        else{
            char index[]="01";index[1]+=i;
            textRun(108,y,index,NORMAL,TEXT);
            if(old&&advice24.worst==(unsigned)i&&now>old)fillBox(101,y-2,3,11,RED);
        }
        clock24(177,y,old,ICE);
        if(faster)textRun(180,y,"+",NORMAL,GOLD);
        clock24(233,y,now,faster?GOLD:TEXT);
    }
    keyPrompt(8,146,"B","BACK",EDGE);
    keyPrompt(151,146,"A",timedMode?"POINTS":"RANKING",RED);
}
static void timeoutAdvice24(void){
#ifdef ENABLE_PREFS34
    if(retire27==RETIRE_FAST35)centerText(120,86,"QUICK RETIRE",HEAVY,GOLD);
    else
#endif
    speech24(71);
    char amount[14];
    textRun(7,114,"METRES",SMALL,ICE);
    writeAmount19(amount,car.s>>12,0);rightText(96,113,amount,NORMAL,TEXT);
    textRun(119,114,"TO GO",SMALL,ICE);
    writeAmount19(amount,endAt-(car.s>>12),0);rightText(232,113,amount,NORMAL,TEXT);
}
#endif
