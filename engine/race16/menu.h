static int plusMode;
#ifdef TOUR21
#define SHOW_PLUS33 0
#else
#define SHOW_PLUS33 plusMode
#endif
static void changeGearbox33(void){
#ifdef TOUR21
    manual=!manual;plusMode=0;
#else
    if(manual){manual=0;plusMode=1;}else if(plusMode)plusMode=0;else manual=1;
#endif
}
// Ver.3 Native main.cpp canRetireLegendRace / retireCardRace.
// Only the offline Legend "return to title" path incurs a loss.
enum { RETIRE_OFF27,RETIRE_KEEP27,RETIRE_EXIT27,RETIRE_BRAKE27,RETIRE_FAST35 };
static unsigned char retire27;
#ifdef DUSK_HUD
#include "../prefs34/runtime.h"
#define CUP_ART34 1
#include "../cup34/cup.h"
#include "../title_v3/race_hud.h"
#endif
// Metres along the public road, four timed sections or one continuous run.
static void arrow(int kind,int approach){
    int base=mag(kind)==3?TURN:mag(kind)==2?CORNER:ARC;
    int style=approach>70?WHITE:AMBER;
    for(int y=0;y<3;y++)for(int x=0;x<3;x++)
        map[(y+3)*32+26+x]=(base+y*3+(kind<0?2-x:x))|style|(kind<0?0x400:0);
    if(approach>0){
        int count=approach<10?1:approach<100?2:3;
        number(28-count,6,approach,count,WHITE);label(28,6,"M",WHITE);
    }
}
// Reuse the exact route selected for this race, including a rival's forced
// direction. The menu slot is not a course ID. The longest line takes 20 tiles.
static HILL_ROM void raceInfo84(int x,int y){
    const char *mode;
    if(mode19==ATTACK){
        mode=stage?"PRACTICE":timedMode==LIMIT_DRIVE?"TIME ATTACK":"FREE RUN";
        if(stage)digit(x+9,y,stage,WHITE);
    }else if(mode19==QUICK)mode="QUICK BATTLE";
    else if(mode19==STREET)mode="LEGEND";
    else mode=arcadeTitle();
    label(x,y,mode,AMBER);
    label(x,y+1,ACTIVE.name,WHITE);
    label(x+12,y+1,ACTIVE.direction,AMBER);
}
static void hud(void){
    int keepInfo=0;
#if defined(DUSK_LAYOUT) || defined(SUMMIT_TILES)
    // While RUN is active the map indices only change for GO and the
    // sector extension. The clock, speed and tach tiles still update.
    static int cached;
    mapDirty=1;
    int count=stage?0:sector;
    int layout=state!=RUN?0:debug?-1:tick<60?1:
        gateClock.life?2:3;
    // Leaving GO in a race changes just its 12x4 map rectangle.
    // It never overlaps v3Draw's instruments, and layout 3 has no sector
    // banner. Keep mapDirty set for the usual VBlank transfer. A complete
    // rebuild here could miss a serial slot when both cars change pose.
    if(layout==3 && cached==1){
        for(int y=8;y<12;y++)
            for(int x=9;x<21;x++)map[32*y+x]=128;
        nextSignal=-1;
        cached=layout;
        v3Instruments(count);
        return;
    }
    if(layout>0 && layout==cached){
        mapDirty=0;
        nextSignal=layout==1?24:layout==2?26:-1;
        v3Instruments(count);
        return;
    }
    // During consecutive telemetry frames, the route and mode stay fixed.
    // Time, sector, distance and the progress bar are overwritten below.
    keepInfo=layout<0 && cached==layout;
    cached=layout;
#endif
    for(int i=keepInfo?3*32:0;i<640;i++)map[i]=128;
#ifdef DUSK_TA
    prepareSignal();
    if(state==RESULT)return;
#ifdef DUSK_HUD
    if(state==COUNT||(!debug&&state==RUN)){v3Draw();return;}
#endif
#endif
    if(state==MENU){
        label(1,16,"<",AMBER);
        if(stage){label(3,16,"SECTION",WHITE);digit(11,16,stage,AMBER);}
        else label(3,16,"FULL RUN",WHITE);
        label(13,16,">",AMBER);label(16,16,"UP/DN",WHITE);
        label(22,16,manual?"MT":SHOW_PLUS33?"AT+":"AT",AMBER);label(26,16,"R16",AMBER);
        label(1,17,"SELECT",AMBER);label(8,17,frontView?"FRONT":"CHASE",WHITE);
        label(16,17,"BEST",AMBER);clockText(21,17,best,WHITE);
        label(1,18,"START",AMBER);label(8,18,"RACE",WHITE);
        label(16,18,"B",AMBER);label(18,18,night?"NIGHT":"DUSK",WHITE);label(25,18,"AE86",AMBER);
        return;
    }
#ifndef DUSK_TA
    if(state==RESULT){
        panel(4,3,22,14);
        label(6,4,newBest?"NEW BEST":stage?"PRACTICE":"FINISH",AMBER);
        clockText(17,4,car.frames,WHITE);
        if(!stage){
            int from=0;
            for(int i=0;i<4;i++){
                int until=i<3?car.gate[i]:car.frames;
                label(6,6+i,"SECTOR",WHITE);digit(13,6+i,i+1,AMBER);
                clockText(17,6+i,until-from,WHITE);from=until;
            }
        }else{
            label(6,6,"SECTION",WHITE);digit(14,6,stage,AMBER);
            number(18,6,endAt-startAt,4,WHITE);label(22,6,"M",WHITE);
            label(6,8,"FINISH SPEED",WHITE);
            number(20,8,car.v>>8,3,AMBER);
        }
        label(6,11,"MAX SLIP",WHITE);number(18,11,car.peak>>8,2,AMBER);label(21,11,"DEG",WHITE);
        label(6,12,"CONTACTS",WHITE);number(18,12,clamp(car.hits,0,99),2,AMBER);
        label(6,13,"FULL BEST",AMBER);clockText(17,13,best,WHITE);
        label(6,15,"A RETRY",AMBER);label(16,15,"B TITLE",WHITE);
        return;
    }
#endif
    if(state==PAUSE){
        panel(4,1,22,16);
        label(5,2,"PAUSE",AMBER);clockText(17,2,car.frames,WHITE);
        raceInfo84(5,3);
        if(retire27){
            label(6,6,"END THIS RACE?",AMBER);
            label(6,7,"COUNTS AS A LOSS",WHITE);
            label(9,10,"KEEP RACING",retire27==RETIRE_KEEP27?AMBER:WHITE);
            label(9,11,"RETIRE",retire27==RETIRE_EXIT27?AMBER:WHITE);
            label(6,retire27==RETIRE_KEEP27?10:11,">",AMBER);
            label(6,14,"A OK      B BACK",WHITE);
            return;
        }
        const char *choices[]={"RESUME","RETRY",manual?"GEARBOX    MT":SHOW_PLUS33?"GEARBOX    AT+":"GEARBOX    AT",
                               debug?"TELEMETRY  ON":"TELEMETRY  OFF",mode19==STREET?"RETIRE":"TITLE"};
        for(int i=0;i<5;i++)label(9,6+i,choices[i],cursor==i?AMBER:WHITE);
        label(6,6+cursor,">",AMBER);
        if(ghost31Available())label(6,11,ghostHidden31?"R GHOST   OFF":"R GHOST   ON",AMBER);
        label(6,12,"A GAS     B BRAKE",WHITE);
#ifdef TOUR21
        label(6,13,manual?"L DOWN    R UP":"L KICKDOWN",AMBER);
#else
        label(6,13,manual?"L DOWN    R UP":plusMode?"L KICKDOWN":"AUTO SHIFT",AMBER);
#endif
        label(6,14,"SELECT    VIEW",WHITE);
        label(6,15,"START     RESUME",WHITE);
        return;
    }
    int m=car.s>>12;
    label(0,0," TIME ",AMBER);
    if(car.frames)clockText(6,0,car.frames,WHITE);
    else label(6,0,"0:00.00",WHITE);
    map[13]=CUT|AMBER;
    map[17]=(CUT+1)|AMBER;
    label(18,0," S",AMBER);digit(20,0,sector+1,WHITE);
    label(21,0," / ",AMBER);number(24,0,endAt-m,4,WHITE);label(28,0,"M ",WHITE);
    int progress=(m-startAt)*96/(endAt-startAt);
    for(int j=0;j<12;j++)map[32+18+j]=(BARS+clamp(progress-j*8,0,8))|AMBER;
#ifdef DUSK_TA
    if(state==RUN && flash>0){
#else
    if(state==COUNT){
        panel(7,4,16,4);
        label(8,5,stage?"PRACTICE":"AKINA DOWNHILL",AMBER);
        if(stage)digit(21,5,stage,WHITE);
#ifdef DUSK_PROFILES
        label(8,6,manual?"MT":SHOW_PLUS33?"AT+":"AT",WHITE);
#else
        label(8,6,manual?"MT":"AT",WHITE);
#endif
        number(14,6,endAt-startAt,4,WHITE);label(19,6,"M",WHITE);
        big(14,8,3-tick/30,AMBER);
    }else if(tick<29)label(13,6," GO ",AMBER);
    else if(flash>0){
#endif
        label(8,3,"CP",AMBER);digit(10,3,sector,WHITE);
        clockText(13,3,car.gate[sector-1],AMBER);
    }
    if(CUE_AT(m).direction && CUE_AT(m).metres<=endAt-m)arrow(CUE_AT(m).direction,CUE_AT(m).metres);
    if(car.contact>10)label(11,5," CONTACT ",AMBER);
    if(debug && state==RUN){
        if(!keepInfo){
            // The progress bar starts at column 18 on row 1. Row 2 is free.
            panel(0,1,18,2);
            raceInfo84(1,1);
        }
        int values[3]={car.path,car.slip,car.rack};
        label(0,3," PATH ",WHITE);label(0,4," SLIP ",WHITE);label(0,5," RACK ",WHITE);
        for(int j=0;j<3;j++){
            int v=values[j];
            label(6,3+j,v<0?"-":"+",AMBER);
            number(7,3+j,mag(v)>>8,2,AMBER);
        }
        for(int i=0;i<4;i++){
            int x=(i&1)?0:6,y=7+i/2;
            label(x,y,(car.grounded&(1<<i))?(car.force[i]<0?"-":"+"):"X",WHITE);
            number(x+1,y,mag(car.force[i])*1000>>20,3,AMBER);
        }
        label(0,6," RPM ",WHITE);number(5,6,car.rpm,5,AMBER);
    }else stamp(1,2,4,NAV,WHITE);
    int speed=car.v>>8;
    if(speed>=100)big(21,17,speed/100,WHITE);
    if(speed>=10)big(23,17,speed/10%10,WHITE);
    big(25,17,speed%10,WHITE);
    label(21,19,"KM/H",WHITE);
    digit(29,18,car.gear+1,AMBER);
    label(SHOW_PLUS33?27:28,17,manual?"MT":SHOW_PLUS33?"AT+":"AT",WHITE);
    for(int i=0;i<4;i++)map[19*32+26+i]=(BARS+clamp((car.rpm*3>>10)-8*i,0,8))|(car.rpm>9500?AMBER:WHITE);
    int drifting=mag(car.slip)>5*256;
    stamp(1,17,2,WHEELS+4*(8+car.lock),drifting?AMBER:WHITE);
    int pad=!!(key&RIGHT)-!!(key&LEFT);
    int counter=pad*car.lock>0 && pad*car.slip<0 && mag(car.slip)>256;
    label(3,18,counter?"COUNTER":drifting?" DRIFT":car.v<256?" STOP":key&B?" BRAKE":" GRIP",drifting?AMBER:WHITE);
    if(drifting || car.lock){
        label(3,19,"      ",WHITE);label(4,19,car.lock<0?"<":car.lock>0?">":"-",AMBER);
        number(5,19,(mag(car.rack)+128)>>8,2,WHITE);label(7,19,"DEG",WHITE);
    }
}
#ifdef DUSK_TA
#include "../advice24/sample24.h"
#include "../parity30/launch30.h"
#include "../visit43/replay.h"
#endif
static void stepCore35(int cabinet34);
static void reset(int quick){
    retire27=RETIRE_OFF27;
#ifdef DUSK_AUDIO
    spinFront25=spinRear25=0;
#endif
#ifdef DUSK_TA
    beginSample24();
#endif
    pending=-1;skyPrepare();rainTick=0;rainRand=1;
    flockTick=snowTick=autoBrake=timeUp=0;
#ifdef ENABLE_PREFS34
    resetCardRace34();
#endif
    if(BATTLE)rivalStart();
    hillPull1=BATTLE&&!vs29.active&&mode19!=LINK_VS29&&hills34>=HILLS_SPEED1;
    hillRace1=BATTLE;
    hillLeans1=!BATTLE&&!night&&courseId<16;hillHeld1=hillNod1=0;
    int seconds=startSeconds19[clockLevel19][courseId]+(ROAD_WET?7:0);
    if(BATTLE&&mode19==STREET)
        seconds=legendInitialSeconds[clockLevel19][enemy19]+((cleared19&(1u<<enemy19))?7:0);
    clockStart(&gateClock,seconds);
    ghostSetup31(seconds);
    state=COUNT;tick=quick?60:0;resetCar();newBest=0;
    if(BATTLE && mode19!=QUICK)car.x=grid22[courseId*2];
    // Native main.cpp:1952,1957 and originalSoloStartGridSlot(2).
    // Practice sectors have rolling starts away from the authored grid.
    else if(mode19==ATTACK && !stage)car.x=grid22[courseId*2+1];
#ifdef DUSK_TA
    if(quick)tick=120;
#endif
    startAt=stage?ACTIVE.check[stage-1]:0;
    endAt=stage?ACTIVE.check[stage]:ROAD_END;
    sector=stage?stage-1:0;
#ifdef DUSK_HUD
    v3Reset();
#endif
    car.s=startAt*4096;
    car.manual=manual;car.plus=plusMode;car.hold=0;
    if(startAt){
        car.v=car.oldV=100*256;car.gear=autoGear(100);
        car.rpm=power21Rpm(car.gear,car.v);
    }
#ifdef DUSK_TA
    if(soloStart30()){
        warmup30();
        // Native replays one frozen shift sample on all 60 warmup updates.
        // With L held each one ends at 59. COUNT receives no new edge.
        if(!car.manual&&(key&L)){car.hold=59;car.previous=key;}
        neutral30(key,tick); // COUNT creation Main. No countdown decrement yet.
    }
#endif
    flash=lookYaw=0;
    event=1;
}
static void step(void){
    int cabinet34=allowChord34()&&(state==RUN||state==COUNT);
    unsigned held=view34;
    if(cabinet34)buttonLevels34(key);
    stepCore35(cabinet34);
    // Native 0683C0 runs after 067D00. A valid chord consumes View (4).
    // A standalone View changes the camera on its third tick or short release.
    if(cabinet34&&(view34==3||(!view34&&held-1u<2u))){
        switchLensT2();
        if(!event)event=6;
    }
}
static void stepCore35(int cabinet34){
    event=0;gateClock.refillCue=0;
    int hit=key&~prev;
    prev=key;
    ++tick;
    if(!cabinet34&&(hit&SELECT)&&state!=RESULT){switchLensT2();event=6;}
    if(state==MENU){
        if(hit&B){night^=1;event=6;}
        if(hit&RIGHT){stage=stage==4?0:stage+1;event=6;}
        if(hit&LEFT){stage=stage?stage-1:4;event=6;}
        if(hit&(UP|DOWN)){changeGearbox33();event=6;}
        if(hit&(START|A))reset(0);
        return;
    }
    if(state==RESULT){
        // Finalise the session run away from the timed finish and SRAM
        // writes. The scratch buffer is valid until the next menu load.
        if(ghost31.key)ghost31Finish(roadImage+4096,car.frames,ROAD_END*4096,
                                     precise28(car.frames,crossing28.lag[3]),!timeUp);
        // Commit on the input edge. Hold the result clock while the car
        // slows down. No input, checkpoints or finish can supersede a loss.
        if(retire27==RETIRE_BRAKE27 && car.v>0 && rival.brakeAge<300){
            int elapsed=car.frames;
            car.peerTouch=car.peerX=car.peerZ=0;
            updateCar(0,curveAt());
            car.frames=elapsed;
            rival.brakeAge++;
#ifdef DUSK_AUDIO
            advanceSpin25(0);
#endif
            if(car.v>0&&rival.brakeAge<300)tick=0;
            return;
        }
#if defined(DUSK_TA) && TOUR26_ARCADE_FINISH
        if(finish26.phase)advance26(&finish26,!timeUp,hit&START);
#endif
#ifndef DUSK_TA
        if(hit&(A|START))reset(1);
        else if(hit&B){state=MENU;tick=0;event=6;}
#endif
        return;
    }
    if(state==PAUSE){
        if(retire27){
            if(hit&(B|START)){retire27=RETIRE_OFF27;event=6;return;}
            if(hit&(UP|DOWN|LEFT|RIGHT)){
                retire27=retire27==RETIRE_KEEP27?RETIRE_EXIT27:RETIRE_KEEP27;
                event=6;return;
            }
            if(hit&A){
                if(retire27==RETIRE_KEEP27){
                    retire27=RETIRE_OFF27;cursor=0;
                    state=pausedFrom;tick=pausedTick;event=6;car.previous=key;
                }else if(mode19==STREET&&(pausedFrom==RUN||pausedFrom==COUNT)){
                    retire27=RETIRE_BRAKE27;
                    autoBrake=timeUp=1;gateClock.remaining=0;
                    rival.win=-1;rival.goalGap=car.s-rival.s;rival.brakeAge=0;
                    state=RESULT;tick=0;event=7;
                }
            }
            return;
        }
        if((hit&R)&&ghost31Available()){ghostHidden31^=1;event=6;}
        if(hit&(UP|DOWN)){cursor=(cursor+(hit&UP?4:1))%5;event=6;}
        if((hit&(START|B)) || ((hit&A) && !cursor)){
            state=pausedFrom;tick=pausedTick;event=6;car.previous=key;
        }else if((hit&A) && cursor==1)reset(1);
        else if(hit&(A|LEFT|RIGHT)){
            if(cursor==2){
                changeGearbox33();car.manual=manual;car.plus=plusMode;car.hold=0;car.shift=0;
                if(!manual)car.gear=power21Gear(car.v);
            }else if(cursor==3)debug^=1;
            else if(cursor==4 && (hit&A)){
                if(mode19==STREET)retire27=RETIRE_KEEP27;
                else {state=MENU;tick=0;}
            }
            event=6;
        }
        return;
    }
    if((hit&START)&&!cabinet34){
        pausedFrom=state;pausedTick=tick-1;
        state=PAUSE;cursor=tick=0;event=6;return;
    }
    if(rainMode)rainStep();
    else flockAdvance();
    if(courseId>=16 && ++snowTick==36000)snowTick=0;
    if(state==COUNT){
#ifdef DUSK_TA
        if(tick==60||tick==120)event=1;
        if(tick<180){
            if(soloStart30())neutral30(key,tick);
            return;
        }
        state=RUN;tick=0;event=2;
        if(!soloStart30()){car.previous=key;return;}
        // OriginalRaceStart enables rules and the first drive tick on GO.
        engage30(key);
#else
        if(tick==30||tick==60)event=1;
        if(tick>=90){state=RUN;tick=0;event=2;car.previous=key;}
        return;
#endif
    }
    if(flash>0)--flash;
    // 067D00 requests braking after the rule step. Preserve steering.
    unsigned driveKeys=autoBrake?(key&~A):key;
    int playerOld=car.s;
    if(BATTLE&&mode19!=QUICK)rivalBody23();
#ifdef DUSK_TA
    if(!BATTLE&&!stage&&(courseId==6||courseId==7))beforeDitch24();
#endif
    if(updateCar(driveKeys,curveAt()))event=3;
    if(options34&OPT_CUP34){
        // Contact completion cues are copied after updateCar. Use the
        // undamped normal displacement for the original 5 cm threshold.
        int side=impact24?((car.impacts&1)?1:(car.impacts&2)?-1:(car.impacts&4)?1:-1):0;
        if(!side&&car.peerTouch==1)side=car.peerX>0?1:-1;
        int rough=(car.surface[0]&15)==4||(car.surface[1]&15)==4;
        advanceCup34(&cup34,car.v>1105,rough,side,impact24?1+(impact24>=41944u):0);
    }
    if(ghost31.key)ghost31Record(roadImage+4096,car.frames,clamp(car.s,0,ROAD_END*4096),car.x,car.body,car.lock,!!(driveKeys&B));
#ifdef DUSK_AUDIO
    advanceSpin25(driveKeys);
#endif
#ifdef DUSK_TA
    if(!BATTLE&&!stage)sampleRun24(driveKeys);
#endif
    if(BATTLE){
        int done43=rivalTick(playerOld);
        if(mode19==STREET&&enemy19==30)sample43(driveKeys&B);
        if(done43)return;
        if(mode19!=QUICK){
            unsigned i=gateClock.index;
            int add=0;
            if(i<3 && car.s>=addAt[courseId][i])
                add=mode19==STREET?legendBonusSeconds[enemy19][i]:ACTIVE.limit[i+1]-ACTIVE.limit[i];
            autoBrake=add<=0 && gateClock.remaining<=0;
            clockAdvance(&gateClock,add);
            if(cabinet34)forceExit34(&gateClock,!autoBrake);
            if(autoBrake && (car.v==0||++rival.brakeAge>=300)){
                timeUp=1;rival.win=-1;state=RESULT;tick=0;event=7;return;
            }
            if(!autoBrake)rival.brakeAge=0;
        }
        if(sector<ACTIVE.sections-1 && car.gate[sector]){sector++;flash=94;event=4;}
        return;
    }
    unsigned k=gateClock.index;
    int bonus=(!stage && k<3 && car.s>=addAt[courseId][k])?
        ACTIVE.limit[k+1]-ACTIVE.limit[k]:0;
    // An extension or a goal on the same tick takes precedence.
    autoBrake=timedMode && !stage && !bonus && gateClock.remaining<=0;
    clockAdvance(&gateClock,bonus);
    if(cabinet34&&forceExit34(&gateClock,!autoBrake))retire27=RETIRE_FAST35;
    if(car.s>=endAt*4096){
#ifdef DUSK_HUD
        // translate() clamps the rendered station. Use the pre-clamp
        // displacement so crossing the finish receives the same precision.
        if(!stage){
            crossing28.lag[3]=lag28(car.frames,playerOld,car.tickAdvance,endAt*4096);
            if(ACTIVE.sections==3)crossing28.lag[2]=crossing28.lag[3];
        }
#endif
        car.s=endAt*4096;state=RESULT;tick=0;event=5;
        if(!stage&&(!best||car.frames<best)&&car.frames<357900)keep(car.frames);
    }else if(autoBrake && car.v==0){
        ghost31.key=0;
        timeUp=1;state=RESULT;tick=0;event=7;
    }else if(!stage && sector<ACTIVE.sections-1 && car.gate[sector]){
#ifdef DUSK_HUD
        if(car.gate[sector]==car.frames)
            crossing28.lag[sector]=lag28(car.frames,playerOld,car.tickAdvance,ACTIVE.check[sector+1]*4096);
#endif
        sector++;flash=94;event=4;
    }
}
