// Time Attack pages are rendered only on entry or a fresh button press.
// The race itself continues to use the regular R16 tile and raster renderer.
extern const u8 taLoading[];
// Slice the cold work over the existing loading wait. Even A/Start on the
// first frame must finish all course chunks before presenting the course card.
static int taButtons(void);
// Timer 2 wraps after about 15 frames. Sum short intervals and include
// both bitmap transfers, so the full countdown stays independent of tune
// overlays, course chunk costs and the selected song.
static unsigned preloadRoad(int elapsed, u16 accepted){
    u16 last=TICK;
    unsigned loaded=(u16)(last-accepted);
    int skip=0;
    int chunks=(ROAD_END+104+2047)>>11;
    for(int t=0;t<75-elapsed;t++){
        int i=t;
        if(i<8)decodeChunk(tourRoads,(courseId>>1)*8+i,roadImage+i*4096);
        else if(i<16){
            const u8 *src=i<12?world_back:world_actors;
            u8 *dst=i<12?skyImage:objectImage;
            decodeChunk(src,((courseId&~1u)+night)*4+(i&3),dst+(i&3)*4096);
        }
        else if(i<16+chunks)decodeChunk((const u8*)ACTIVE.turns,i-16,turnIds+(i-16)*2048);
        if(skip){
            audioPump(1);
        }else{
            blank();
            skip=taButtons()&(A|START);
        }
        if(skip && t>=15+chunks)return 0;
        u16 now=TICK;
        loaded+=(u16)(now-last);last=now;
    }
    return loaded;
}
enum {TA_MAP=12+26*1024,
#ifdef SUMMIT_TILES
      TA_BLUE=TA_MAP,
#else
      TA_BLUE=TA_MAP+88*88,
#endif
      TA_GOLD=TA_BLUE+240*24};
static void taMillis28(char *out,unsigned ms){
    if(!ms){
        const char *empty="-:--.---";
        while((*out++=*empty++)){}
        return;
    }
    // Gate rows are already truncated to milliseconds.
    if(ms>=600000)*out++='0'+(ms/600000)%10;
    *out++='0'+(ms/60000)%10;*out++=':';
    twoDigits(out,ms/1000%60);out+=2;*out++='.';
    *out++='0'+(ms/100)%10;twoDigits(out,ms%100);out[2]=0;
}
static void taTime(char *out,unsigned frames){
    taMillis28(out,wholeMs28(frames));
}
static void pbTime43(char *out,unsigned f){
    unsigned gates[3];Stamp28 stamp;
    if(readSplits28(driverIndex,f,gates,&stamp)==2)
        taMillis28(out,precise28(f,stamp.lag[3])/6u);
    else taTime(out,f);
}
static void recordStrip(void){
    unsigned modelRecord=modelBest20(draft.model);
    unsigned leader=rankCount?rankings[0].frames:0;
    fillBox(0,125,240,16,NAVY);
    const char *fields[]={"COURSE BEST","MODEL BEST","PERSONAL"};
    for(int i=0;i<3;i++){
        int x=40+80*i;char t[12];
        unsigned f=i?modelRecord:leader,q=rankQ43(i?draft.model:-1,f);
        if(i==2)pbTime43(t,draft.best);
        else if(q!=FRAME43)taMillis28(t,elapsed43(f,q)/6u);
        else taTime(t,f);
        if(i)fillBox(x-40,127,1,12,SHADE);
        centerText(x,127,fields[i],SMALL,ICE);
        centerText(x,134,t,SMALL,i==2?GOLD:TEXT);
    }
}
static int taButtons(void){
    int keys=(~REG(0x130))&1023;
    int hit=keys&~prev;prev=keys;report[3]=keys;
    return hit;
}
static void taPresent(const void *src,int id){
#ifdef DUSK_AUDIO
    audioPump(1);
#endif
    blank();
    if(id==190||id==192){REG(0x50)=0;REG(0x54)=0;}
    // A direct continuation can arrive here with all layers off. The
    // full-screen DMA finishes during visible lines. Enable BG2 in VBlank
    // before the top-to-bottom copy so the first scanlines are not lost.
    if(id==190)DISPLAY=0x0403;
    dma(src,VR(0),sizeof(screen));
    if(id!=190)DISPLAY=0x0403;
    report[1]=state;report[2]=id;
}
static void taHeader(const char *title,const char *side,int gold){
    fillBox(0,24,240,136,NAVY);
    dma(taArt+9516+(gold?5760:0),screen,240*24*2);
    if(gold){
        textRun(6,5,title,DISPLAY_FACE,INK);textRun(8,5,title,DISPLAY_FACE,INK);
        textRun(7,4,title,DISPLAY_FACE,INK);textRun(7,6,title,DISPLAY_FACE,INK);
    }
    textRun(8,6,title,DISPLAY_FACE,INK);textRun(7,5,title,DISPLAY_FACE,TEXT);
    rightText(233,8,side,SMALL,INK);rightText(232,7,side,SMALL,TEXT);
    fillBox(0,23,240,1,gold?GOLD:SEA);
    fillBox(0,141,240,19,INK);fillBox(0,141,240,1,SEA);
#ifdef DUSK_AUDIO
    // Refill before the result body. A full panel and ten rows can span several blanks.
    if(state==RESULT)audioPump(1);
#endif
}
// Restore independent groups of 512 samples during the course-card wait.
// Each of the four low 16-bit sums reproduces the original bit pattern.
_Static_assert(sizeof(Route)==8,"route ABI");
static void restoreRoad(int page){
    Route *r=route+page*512;
    decodeChunk((const u8*)ACTIVE.path,page,r);
    unsigned a=0,b=0,c=0,d=0,da=0,db=0,dc=0,dd=0;
    for(int i=0;i<512;i++){
        da+=r[i].curve; db+=r[i].angle; dc+=r[i].horizon; dd+=r[i].grade;
        r[i].curve=(i16)(a+=da); r[i].angle=(i16)(b+=db);
        r[i].horizon=(i16)(c+=dc); r[i].grade=(i16)(d+=dd);
    }
}
static void taWait(unsigned elapsed){
    u16 last=TICK;
    int ticks=elapsed?112:108;
    int pages=(ROAD_END+2+511)>>9,skip=0;
    for(int t=0;t<ticks;t++){
        if(t<pages)restoreRoad(t);
        if(skip)audioPump(1);
        else{blank();skip=taButtons()&(A|START);}
        if(skip && t+1>=pages)return;
        // Measure after a real VBlank, so an unusually long first restore
        // can never stretch the unskipped course card by a frame.
        if(elapsed){
            u16 now=TICK;
            elapsed+=(u16)(now-last);last=now;
            if(t+1>=pages && elapsed>=188*4389u-1100u)return;
        }
    }
}
#define SCENE22_STAGE tuning22.level
#define SCENE22_PACKAGE tuning22.package
#include "../scene22/dialog.h"
static void presentRace(u16 accepted,int direct){
    if(direct||rivalScene22(0))accepted=TICK;
    // OriginalLoadingOwner::TimeAttack chooses artwork 0..8,10,11.
    taSeed=taSeed*1103515245u+12345u;
    unsigned k=((taSeed>>16)&32767u)%11;
#ifdef DUSK_AUDIO
    chooseRaceTrack(taSeed);
#if PRE_BUNTA31
    // The opening has no previous music to resume. Its 21-block release
    // runs during loading; the selected race track remains independent.
    if(music.score==M_BUNTA33)afterClose28();
    else
#endif
    menuAudio(-1);
#endif
    report[18]=k>8?k+1:k;
    for(int part=0;part<19;part++){
        decodeChunk(taLoading,k*19+part,screen+part*2048);
        audioPump(1);
    }
    taPresent(screen,190);
    // The loading DMA completes inside the frame after its VBlank.
    unsigned flips=(u16)(TICK-accepted)/4389;
    unsigned loaded=preloadRoad(flips?flips-1:0,accepted);
    // Keep the countdown tied to the accepted input. A car with several
    // fitted parts can take extra VBlanks to assemble on the course card.
    u16 previewStart24=TICK;
    taHeader(BATTLE?(mode19==STREET?"LEGEND":arcadeTitle()):"TIME ATTACK",BATTLE?(mode19==QUICK?class18[level18]:model19()):timedMode?"TIME LIMIT":sectionNames[stage],0);
    fillBox(0,24,240,17,SEA);
    textRun(9,29,ACTIVE.caption,HEAVY,TEXT);
    rightText(231,29,courseId>=16?(night?"SNOW / NIGHT":"SNOW / DAY"):rainMode?(night?"RAIN / NIGHT":"RAIN / DAY"):(night?"DRY / NIGHT":"DRY / DAY"),HEAVY,GOLD);
    fillBox(7,47,126,87,INK);borderBox(7,47,126,87,SHADE);
    fillBox(7,47,3,18,RED);textRun(15,53,makerNames20[makerOf20[draft.model]],SMALL,ICE);
    drawCar20(draft.model,draft.paint,70,90,108);
    modelLabel20(70,122,draft.model,118);
    textRun(141,52,"DRIVER",SMALL,ICE);
    textRun(140,62,draft.name,DISPLAY_FACE,TEXT);
    textRun(141,83,carsInfo20[draft.model].code,HEAVY,GOLD);rightText(230,83,gearNames[draft.gearbox],HEAVY,GOLD);
    fillBox(141,97,90,1,SHADE);
    textRun(141,104,BATTLE?"RIVAL":"FULL RUN BEST",SMALL,ICE);
    char pb[12];pbTime43(pb,draft.best);
    textRun(141,117,BATTLE?opponent19():pb,BATTLE?SMALL:HEAVY,TEXT);
    keyPrompt(8,146,"A","SKIP",SEA);
#ifdef DUSK_AUDIO
    rightText(230,148,trackTitle(music.track<0?13:1+music.track-M_TRACK02),SMALL,TEXT);
#else
    rightText(230,148,frontView?"FRONT VIEW":"CHASE VIEW",SMALL,TEXT);
#endif
    taPresent(screen,191);
    unsigned elapsed24=loaded+(u16)(TICK-previewStart24);
    // A manual skip already shortens the first page. Preserve that choice.
    taWait(loaded?elapsed24:0);
}
static void drawRankings(int browse){
    taHeader(rainMode?"RAIN RANKING":"RANKING",ACTIVE.caption,1);
    const int ink=ICE;
    textRun(9,29,"NO",SMALL,ink);textRun(31,29,"DRIVER",SMALL,ink);
    textRun(80,29,"CAR",SMALL,ink);textRun(116,29,"GEAR",SMALL,ink);
    textRun(145,29,"SKY",SMALL,ink);rightText(230,29,"GATE / F",SMALL,ink);
    for(int i=0;i<10;i++){
        int y=38+i*10,selected=!browse&&i+1==taPlace;
#ifdef DUSK_AUDIO
        if(i==5)audioPump(1);
#endif
        int color=selected?TEXT:i==0?GOLD:TEXT;
        fillBox(6,y-1,228,10,selected?RED:(i&1)?SHADE:DARK);
        char num[3]={0},t[12];twoDigits(num,i+1);
        textRun(9,y,num,NORMAL,i==0&&!selected?GOLD:ICE);
        if(i>=rankCount){
            textRun(31,y,"-----",NORMAL,MUTED);
            rightText(230,y,"-:--.---",NORMAL,MUTED);continue;
        }
        const RankEntry *r=&rankings[i];
        if(r->q43==FRAME43){
            taTime(t,r->frames);
            textRun(172,y+1,"F",SMALL,ICE);
        }else taMillis28(t,row43(i)/6u);
        textRun(31,y,r->name,HEAVY,color);
        textRun(77,y+1,carsInfo20[r->model].code,SMALL,color);
        textRun(116,y,gearNames[r->gearbox],NORMAL,color);
        textRun(145,y+1,r->night?"NIGHT":"DAY",SMALL,color);
        rightText(230,y,t,NORMAL,color);
    }
    if(browse){
        keyPrompt(8,146,"B","BACK",EDGE);
        keyPrompt(58,146,"<>","ROUTE",SEA);
        if(courseId<16)keyPrompt(123,146,"UP/DOWN","WEATHER",SEA);
        else rightText(230,148,"SNOW ONLY",SMALL,ICE);
    }else{
        keyPrompt(8,146,"B","BACK",EDGE);keyPrompt(174,146,"A","NEXT",RED);
        centerText(120,148,taPlace?"TOP 10":"OUT OF RANK",SMALL,GOLD);
    }
}
static void browseRankings(void){
    // Only switch the address and caption of the local standings. Do not
    // touch the driver's course, records, stage or loaded race resources.
    unsigned origin=courseId;
    int weather=rainMode;
    for(;;){
        drawRankings(1);taPresent(screen,203);
        report[59]=courseId;report[22]=rainMode;
        report[16]=rankCount?rankings[0].frames:0;report[17]=rankCount;
        int hit;
        do{blank();hit=taButtons();}while(!(hit&(A|B|START|R|LEFT|RIGHT|UP|DOWN)));
        if(hit&(A|B|START|R))break;
        if(hit&(LEFT|RIGHT))courseId^=1;
        else if(courseId<16)rainMode^=1;
        else continue;
        loadRankings();
#ifdef DUSK_AUDIO
        effect(S_CHANGE);
#endif
    }
    if(courseId!=origin||rainMode!=weather){
        courseId=origin;rainMode=weather;loadRankings();
    }
#ifdef DUSK_AUDIO
    effect(S_BACK);
#endif
}
static void taNumber(int right,int y,unsigned value,int digits){
    char buf[8];buf[digits]=0;
    while(digits){buf[--digits]='0'+value%10;value/=10;}
    rightText(right,y,buf,HEAVY,TEXT);
}
#include "../advice24/screen24.h"
#include "../announce26/badges26.h"
static void taSummary(int settled36){
    taHeader("RESULT",BATTLE?arcadeTitle():stage?"PRACTICE":timedMode?"TIME ATTACK":"FREE RUN",0);
    // OriginalRaceRules::displayedElapsed returns the quantized finish.
    // Keep the whole-frame record visible below beside its saved target.
    int measured=!BATTLE&&!stage&&!timeUp;
    char t[12];
    if(measured)taMillis28(t,currentGate28(3)/6u);
    else taTime(t,car.frames);
    textRun(10,30,ACTIVE.caption,HEAVY,TEXT);
    rightText(230,30,drivers[driverIndex].name,HEAVY,ICE);
    ribbon(6,43,220,26,SEA);
    textRun(18,52,BATTLE?(timeUp?"TIME UP":rival.win>0?"YOU WIN":"YOU LOSE"):timeUp?"TIME UP":stage?sectionNames[stage]:records26.flags?"NEW RECORD":"FINISH",HEAVY,GOLD);
    if(measured)textRun(100,54,"GATE",SMALL,ICE);
    rightText(222,49,t,DISPLAY_FACE,TEXT);
    if(BATTLE){
        textRun(13,78,opponent19(),HEAVY,ICE);
        rightText(228,78,mode19==QUICK?class18[level18]:model19(),HEAVY,GOLD);
        textRun(13,94,timeUp?"FINAL GAP":"FINISH GAP",NORMAL,ICE);
        int margin=mode19==QUICK||(timeUp && retire27!=RETIRE_BRAKE27)?car.s-rival.s:rival.goalGap;
        unsigned cm=(mag(margin)*100u+2048)>>12;
        char gap[]="0000.00 M";
        twoDigits(gap,cm/10000);twoDigits(gap+2,cm/100);
        twoDigits(gap+5,cm);
        char *begin=gap;
        while(begin<gap+3 && *begin=='0')++begin;
        rightText(228,94,begin,HEAVY,TEXT);
        if(mode19==CHALLENGE){
            textRun(13,110,(rankNotice27&STAR_UP27)?"BUNTA LEVEL UP":"COURSE STARS",NORMAL,
                    (rankNotice27&STAR_UP27)?GOLD:ICE);
            for(int i=0;i<15;i++)fillBox(123+7*i,110,5,7,i<starsAt(slot19)?GOLD:EDGE);
        }else if(mode19==STREET){
            int cleared=0;
            for(unsigned i=0;i<31;i++)cleared+=(cleared19>>i)&1;
            char done[]="00 / 31";twoDigits(done,cleared);
            textRun(13,110,cleared==31?"ALL RIVALS DEFEATED":"RIVALS DEFEATED",NORMAL,ICE);
            rightText(228,110,done,HEAVY,GOLD);
        }else{
            textRun(13,110,"LEAD CHANGES",NORMAL,ICE);
            taNumber(228,110,clamp(rival.passes,0,999),3);
        }
    }else if(timeUp){
        timeoutAdvice24();
    }else if(!stage){
        badges26(records26.flags);
        unsigned start=0;
        for(int i=0;i<ACTIVE.sections;i++){
            unsigned stop=currentGate28(i<ACTIVE.sections-1?i:3);
            int y=85+i*10;
            if(!(i&1))fillBox(8,y-1,224,9,SHADE);
            textRun(13,y,sectionNames[i+1],NORMAL,ICE);
            taMillis28(t,(stop-start)/6u);rightText(228,y,t,HEAVY,TEXT);
            start=stop;
        }
    }else{
        textRun(13,78,"DISTANCE    M",NORMAL,ICE);taNumber(228,78,endAt-startAt,4);
        textRun(13,94,"FINISH    KM/H",NORMAL,ICE);taNumber(228,94,car.v>>8,3);
        textRun(13,110,"PRACTICE DOES NOT RANK",SMALL,MUTED);
    }
    fillBox(8,124,224,1,SEA);
    if(BATTLE && mode19!=QUICK){
        char delta[14],balance[14];
        writeAmount19(delta,lastAward,1);writeAmount19(balance,settled36,0);
        textRun(13,129,delta,HEAVY,GOLD);textRun(83,129,points19==settled36?"TOTAL PTS":"PRE-SHOP",NORMAL,ICE);
        rightText(228,129,balance,HEAVY,TEXT);
    }else if(measured){
        textRun(13,130,"FRAME",SMALL,ICE);
        taTime(t,car.frames);rightText(111,129,t,HEAVY,TEXT);
        textRun(125,130,"BEST",SMALL,ICE);
    }else textRun(13,129,BATTLE?"BATTLE DOES NOT RANK":"FULL RUN BEST",HEAVY,ICE);
    if(!BATTLE){pbTime43(t,best);rightText(228,129,t,HEAVY,GOLD);}
    keyPrompt(8,146,"A",BATTLE?"CONTINUE":timeUp?"POINTS":"ANALYSIS",RED);
    if(BATTLE&&(mode19==STREET||mode19==CHALLENGE)){
        char label[]="RACER LV 00 UP";twoDigits(label+9,rank27);
        if(!(rankNotice27&RACER_UP27))label[11]=0;
        rightText(230,148,label,SMALL,(rankNotice27&RACER_UP27)?GOLD:ICE);
    }else if(taPlace){
        char msg[]="RANK 00";twoDigits(msg+5,taPlace);rightText(230,148,msg,SMALL,GOLD);
    }
}
static void taAnalysis(void){
    if(!stage){drawAdvice24();return;}
    taHeader("ANALYSIS",sectionNames[stage],0);
    borderBox(8,31,94,101,SEA);
    drawRoute(12,49);
    centerText(55,123,ACTIVE.caption,SMALL,ICE);
    const char *keys[]={"CONTACTS","MAX SLIP DEG","FINISH KM/H","GEARBOX"};
    for(int i=0;i<4;i++){
        int y=41+23*i;
        if(!(i&1))fillBox(108,y-6,125,19,SHADE);
        textRun(114,y,keys[i],NORMAL,ICE);
        if(i==0)taNumber(226,y,clamp(car.hits,0,999),3);
        if(i==1)taNumber(226,y,car.peak>>8,2);
        if(i==2)taNumber(226,y,car.v>>8,3);
        if(i==3)rightText(226,y,gearNames[drivers[driverIndex].gearbox],HEAVY,GOLD);
    }
    keyPrompt(8,146,"B","BACK",EDGE);
    keyPrompt(151,146,"A",stage?"CONTINUE":timedMode?"POINTS":"RANKING",RED);
}
static void pointsPage19(int settled36){
    taHeader("POINTS","TIME ATTACK",1);
    char amount[14];
    const char *labels[]={"DRIVER","BEFORE","THIS RUN","TOTAL POINTS"};
    for(int i=0;i<4;i++){
        int y=34+i*21;
        if(i==3)fillBox(5,y-5,230,19,SEA);
        textRun(13,y,labels[i],HEAVY,ICE);
        int value=i==1?settled36-lastAward:i==2?lastAward:settled36;
        writeAmount19(amount,value,i==2);
        rightText(226,y,i?amount:draft.name,HEAVY,i>=2?GOLD:TEXT);
    }
    centerText(120,124,points19!=settled36?"BEFORE PARTS PURCHASE":
        settled36<4000?"4000 PTS FOR BUNTA CHALLENGE":
        settled36-lastAward<4000?"BUNTA CHALLENGE UNLOCKED":"BUNTA CHALLENGE AVAILABLE",HEAVY,GOLD);
    keyPrompt(8,146,"B","BACK",EDGE);
    keyPrompt(151,146,"A",grant22.kind?"TUNING":timeUp?"CONTINUE":rankCount?"RANKING":"NEXT",RED);
}
static void taChoice32(int no){
    for(int i=0;i<2;i++){
        int x=19+105*i;
        ribbon(x,81,90,31,i==no?RED:SHADE);
        centerText(x+48,89,i?"NO":"YES",DISPLAY_FACE,i==no?TEXT:MUTED);
    }
    centerText(120,124,no?"RETURN TO TITLE":mode19==STREET?(rival.win>0?"SELECT NEXT RIVAL":"RETRY RIVAL"):mode19==CHALLENGE&&!buntaOK()?"RETURN TO MODE SELECT":"RETURN TO COURSE SELECT",NORMAL,GOLD);
}
static void continueQuestion(int no){
    taHeader("CONTINUE?",BATTLE?arcadeTitle():"TIME ATTACK",1);
    centerText(120,35,drivers[driverIndex].name,DISPLAY_FACE,TEXT);
    centerText(120,60,"CONTINUE WITH THIS DRIVER?",HEAVY,ICE);
    taChoice32(no);
    keyPrompt(8,146,"D-PAD","CHANGE",SEA);
    keyPrompt(102,146,"A","OK",RED);keyPrompt(171,146,"B","BACK",EDGE);
}
#include "../card22/result.h"
#include "../audio27/pages.h"
#include "../scene23/return23.h"
#include "../parity32/clock.h"
#include "../story33/result.h"
#include "../result34/page.h"
#ifdef TOUR_CARD43
#include "../card43/codes.h"
#include "../card43/ghost.h"
#endif
static void showTaResults(void){
    setBitmap();soundInit();
#ifdef DUSK_AUDIO
    // Switch to the menu queue before loading advice.
    audioPump(1);
#endif
    if(!BATTLE&&!stage)prepareAdvice24();
#ifdef DUSK_AUDIO
    audioPump(1);
#endif
    // B may revisit the result after an optional purchase. Preserve its
    // balance while the shop, saves and continue check use live points19.
    const int settled36=points19;
    // Indices name pages rather than transitions so Back can never settle twice.
    // R23 handles Legend/Bunta dialogs once, after summary and tuning.
    int pages[7],length=0,index=0,no=0;
    u8 code34[14]={0};
    int buy=0,closed=0,buyPhase=-1,seen27=0;
    pages[length++]=201;
    if(!BATTLE && !timeUp)pages[length++]=202;
    if(timedMode==LIMIT_DRIVE&&!stage)pages[length++]=205;
    // beginTimeAttackVisit(false) follows the optional tuning child.
    int story33=BATTLE&&!stage&&(mode19==STREET||mode19==CHALLENGE);
    int timed32=mode19==ATTACK&&timedMode==LIMIT_DRIVE&&!stage;
#ifdef TOUR_CARD43
    if(timed32&&!timeUp){saveGhost43();audioPump(1);}
#endif
    if(grant22.kind)pages[length++]=206;
    if(!BATTLE&&!timeUp&&!stage&&(!timed32||rankCount))pages[length++]=203;
    // A completed timed run can have a code even with an empty board.
    if(timed32&&!timeUp&&prepareRecord34(code34)){
        pages[length++]=207;
#ifdef TOUR_CARD43
        remember43();
#endif
    }
    pages[length++]=204;
    for(;;){
        int which=pages[index];
#ifdef DUSK_AUDIO
        if(which>=202)menuAudio(M_RESULT);
#endif
        if(which==204&&BATTLE&&mode19!=QUICK){
            taContinue=return23();return;
        }
        if(which==201)taSummary(settled36);
        else if(which==202)taAnalysis();
        else if(which==203)drawRankings(0);
        else if(which==205)pointsPage19(settled36);
        else if(which==206)drawGrant22(buy,closed);
        else if(which==207)drawRecord34(code34);
        else continueQuestion(no);
        int panel27=panelPage27(which,buy,closed)&~seen27;
        if(panel27){initialPanel27(which);seen27|=panel27;}
        if(timed32&&which==203){
            REG(0x54)=16;REG(0x50)=0x00c4; // Darken only BG2 in Mode 3.
        }
        if(which==207){REG(0x54)=16;REG(0x50)=0x00c4;}
        if(story33&&which==201&&panel27){REG(0x54)=16;REG(0x50)=0x00c4;}
        taPresent(screen,which);
#ifdef TOUR_RED72
        // Commit awards, PB, splits, tuning, code and ghost together.
        if(dirty72)sync72(0);
#endif
        // The previous timed page may still be black. Restore this page
        // only after its pixels are in VRAM, including a B-button return.
        if(timed32&&which!=203&&which!=207){REG(0x50)=0;REG(0x54)=0;}
        int hit;
        if(which==206&&grant22.kind==3&&!closed){
#ifdef DUSK_AUDIO
            if(buyPhase<0)effect(S_CHANGE);
#endif
            // The debit sound uses the owner's phase modulo three.
            // Neither purchase nor refusal may be triggered by idling.
            do{
                blank();hit=taButtons();
                if(++buyPhase==3)buyPhase=0;
            }while(!(hit&(A|START|B|240)));
            if(hit&B)buy=0;
            else if(!(hit&(A|START))){
#ifdef DUSK_AUDIO
                effect(S_CHANGE);
#endif
                buy^=1;continue;
            }
            unsigned bal=(unsigned)points19;
            if(!tuneApply22(&tuning22,draft.model,buy?3:4,&bal))buy=0;
            points19=(int)bal;
            save19(driverIndex);closed=1;
            continue;
        }
        if(which==207){
            hit=waitRecord34();
            if(hit==A){++index;continue;} // No confirm sound from this owner.
        }else if(timed32&&(which==203||which==204)){
            int answer=waitPost32(which==203);
            if(which==204&&answer>=0){taContinue=!answer;return;}
            hit=answer<0?B:A;
        }else if(story33){
            hit=watchStory33(which,panel27,buyPhase,buy);
            if(!hit){++index;continue;}
        }else if(panel27)hit=watchPanel27(which,buyPhase);
        else do{blank();hit=taButtons();}while(!(hit&(A|START|B|(which==204?240:0))));
        if(hit&B){
            if(index>0)--index;
        }else if(hit&(A|START)){
            if(which==204){
#ifdef DUSK_AUDIO
                effect(S_CONFIRM);
#endif
                taContinue=!no;return;
            }
            if(index+1<length)++index;
        }else if(which==204)no^=1;
#ifdef DUSK_AUDIO
        soundChime((hit&B)?1780:(hit&(A|START))?1936:1870,3);
#else
        soundChime((hit&B)?1780:1936,3);
#endif
    }
}
