// Two screens of confirmation keep the mode choice, local settings and car
// under the player's control. No driver name or garage save is exchanged.
enum { VS_CONFIG29=211,VS_SEARCH29,VS_READY29,VS_LOCK29,VS_LOST29,VS_END29 };
static void vsBox29(const char *title,const char *caption){
    fillBox(0,0,240,160,INK);fillBox(0,0,240,20,NAVY);
    fillBox(0,19,240,1,SEA);fillBox(0,142,240,1,SEA);
    textRun(7,6,title,HEAVY,TEXT);rightText(233,7,caption,NORMAL,ICE);
    audioPump(1);
}
static void vsFlush29(unsigned id){
    audioPump(1);
    videoBlank();dma(screen,VR(0),sizeof(screen));DISPLAY=0x0403;
    report[0]=0;report[1]=MENU;report[2]=id;
    report[36]=vs29.mode;report[37]=vs29.local;report[38]=vs29.serial;
    report[39]=vs29.outcome;
}
// Idas3CourseCatalog.RequiresNight, Idas3RaceChoice, and ReadChoice.
// Keep free preferences while scrolling. Only publish legal choices.
static unsigned linkOptions32(unsigned opts){
    unsigned routeId=opts&31;
    if(routeId>=16)return (opts|32u)&~DAYLIGHT29;
    return routeId/2==4 ? opts&~DAYLIGHT29 : opts;
}
static const char *climate29(unsigned opts){
    if((opts&31)>=16)return "SNOW / NIGHT";
    if(opts&32)return (opts&DAYLIGHT29)?"WET / DAY":"WET / NIGHT";
    return (opts&DAYLIGHT29)?"DRY / DAY":"DRY / NIGHT";
}
static void lobbyPaint29(unsigned opts,int row){
    vsBox29("LINK BATTLE",found84?"WIRELESS":"GBA LINK CABLE");
    centerText(120,29,"PLAYER 1 SETS THE COURSE",NORMAL,ICE);
    unsigned id=opts&31;
    const char *names[]={"COURSE",id>=16?"FIXED":id/2==4?"NIGHT ONLY":"CONDITIONS","BOOST","CONTACT"};
    const char *values[]={tour[opts&31].caption,climate29(opts),
                             opts&SPEEDUP29?"ON":"OFF",opts&BODY29?"ON":"OFF"};
    for(int i=0;i<4;i++){
        int y=43+19*i;
        fillBox(8,y,224,17,i==row?SEA:NAVY);
        fillBox(8,y,3,17,i==row?GOLD:SHADE);
        textRun(16,y+5,names[i],NORMAL,i==row?TEXT:ICE);
        rightText(226,y+5,values[i],NORMAL,i==row?GOLD:TEXT);
    }
    if(found84){
        keyPrompt(8,124,"L",muted84?"ENTRY OFF":"ENTRY ON",SEA);
        rightText(230,126,muted84?"AUTO OFF":"AUTO MATCH",NORMAL,GOLD);
    }else{
        keyPrompt(8,124,"L",allow53?"ENTRY ON":"ENTRY OFF",SEA);
        keyPrompt(111,124,"R","CHALLENGE",RED);
        keyPrompt(94,146,"A","CONNECT",RED);
    }
    keyPrompt(8,146,"D-PAD","CHANGE",SEA);
    keyPrompt(180,146,"B","BACK",EDGE);
    vsFlush29(VS_CONFIG29);
}
static void seatCard29(int index,int y){
    const TwinSeat29 *seat=vs29.seats+index;
    int local=index==(int)vs29.local;
    fillBox(8,y,224,23,local?SEA:NAVY);fillBox(8,y,3,23,local?GOLD:EDGE);
    textRun(17,y+8,index?"P2":"P1",HEAVY,local?GOLD:ICE);
    textRun(45,y+8,carsInfo20[seat->model].name,NORMAL,TEXT);
    rightText(226,y+8,gearNames[seat->gearbox],NORMAL,ICE);
}
static void proposal29(void){
    unsigned mode=vs29.mode;
    vsBox29("MATCH FOUND",vs29.local?"YOU ARE PLAYER 2":"YOU ARE PLAYER 1");
    centerText(120,29,tour[mode&31].caption,HEAVY,TEXT);
    centerText(120,44,climate29(mode),NORMAL,ICE);
    seatCard29(0,62);seatCard29(1,88);
    centerText(62,119,mode&SPEEDUP29?"BOOST ON":"BOOST OFF",NORMAL,ICE);
    centerText(177,119,mode&BODY29?"CONTACT ON":"CONTACT OFF",NORMAL,ICE);
    keyPrompt(13,146,"START","READY",RED);keyPrompt(171,146,"B","BACK",EDGE);
    vsFlush29(VS_READY29);
    // Neither a carried accelerator nor START held while connecting is consent.
    prev=(~REG(0x130))&1023;
}
static inline int readyPress85(unsigned hit,unsigned keys){
    return (hit&START)&&!(keys&SELECT);
}
static void waitCard29(int ready){
    vsBox29("LINK BATTLE",ready?"CONFIRM":wireless83?"WIRELESS":"GBA LINK CABLE");
    fillBox(12,51,216,42,NAVY);fillBox(12,51,3,42,SEA);
    centerText(120,62,ready==2?"RETURN TO LOBBY":ready?"READY":"CONNECTING",HEAVY,TEXT);
    centerText(120,79,"WAITING FOR THE OTHER PLAYER",NORMAL,ICE);
    centerText(120,113,ready==2?"BOTH PLAYERS MUST CHOOSE LOBBY":"USE THE SAME GAME VERSION ON BOTH SYSTEMS",SMALL,MUTED);
    keyPrompt(93,146,"B","CANCEL",EDGE);
    vsFlush29(ready?VS_LOCK29:VS_SEARCH29);
}
// A transition always closes SIO on both ends. The next stage starts
// with a fresh handshake. Menu paint time never determines serial phase.
static int meet29(const u16 *tx,u16 *rx,int words,int count,int phase){
    if(!solo84||phase)waitCard29(phase);
    if(wireless83)return meet83(tx,rx,words*count,phase);
    linkOpen29();
    int done=0,port=-1;
    for(int wait=0;wait<(phase==2?879:3600) && done<count;wait++){
        audioPump(1);slotWait30();
        u16 k=(~REG(0x130))&1023;
        int result=linkFrame29(tx+done*words,rx+done*words,words);
        int cancel=(k&~prev)&B;prev=k;
        if(result<0)break;
        if(!result&&cancel){linkClose29();return -2;}
        if(result){port=linkPort29();done++;}
    }
    // Keep MULTI active until both ports have latched the last word.
    if(done==count)videoBlank();
    report[46]=done;report[47]=port;
    linkClose29();
    return done==count?port:-1;
}
static int exchange29(unsigned opts){
    TwinSeat29 self={.model=draft.model,.gearbox=draft.gearbox,.tune=tuning22,.paint=draft.paint};
    if(!twinSeatValid29(&self))return -1;
    // Earlier physics omit Akina gutter grip. Reject before starting.
    enum { DRIVE_VERSION35=0x5605 };
    u16 tx[12]={LINK_HELLO29,opts,DRIVE_VERSION35},rx[12];
    twinPack29(tx+3,&self);
    int port=meet29(tx,rx,6,2,0);
    if(port<0)return port;
    if(rx[0]!=LINK_HELLO29||rx[2]!=DRIVE_VERSION35||rx[1]>511u||(rx[1]&31)>=18||
       rx[1]!=linkOptions32(rx[1]))return -1;
    vs29.local=port;vs29.seats[port]=self;
    if(!twinUnpack29(vs29.seats+(port^1),rx+3))return -1;
    vs29.mode=port?rx[1]:opts;
    unsigned condition=vs29.mode&31;
    if(!vsValid29(condition,!!(vs29.mode&32),!(vs29.mode&DAYLIGHT29),
                  vs29.seats[0].model,vs29.seats[1].model))return -1;
    unsigned h=0x83529;
    for(int player=0;player<2;player++){
        const u16 *p=player==port?tx:rx;
        for(int j=0;j<12;j++)h=h*33u+p[j];
    }
    vs29.stamp=h;
    return 1;
}
static int checkReady84(void){
    u16 tx[]={LINK_HELLO29+1,vs29.mode,(u16)vs29.stamp,(u16)(vs29.stamp>>16)},rx[4];
    int port=meet29(tx,rx,4,1,1);
    if(port<0)return port;
    if(port!=(int)vs29.local)return -1;
    for(int i=0;i<4;i++)if(tx[i]!=rx[i])return -1;
    return 1;
}
static int activate84(void){
    int port=vs29.local;
    // Only change live race state. Never call commitDraft, addRanking or
    // settle19 for a cable race. Restore the driver from SRAM after exit.
    vs29.pending=0;vs29.ok=0;
    mode19=LINK_VS29;timedMode=DUEL;
    otherCar29=vs29.seats[port^1].model;otherSeat29=port^1;
    enemy19=0;level19=0;
    courseId=vs29.mode&31;rainMode=courseId<16&&!!(vs29.mode&32);
    stage=0;night=!(vs29.mode&DAYLIGHT29);frontView=draft.front;
    manual=draft.gearbox==1;plusMode=draft.gearbox==2;
    debug=0;best=0;played=0;allow53=0;vs29.active=1;
    return 1;
}
static int accept29(void){
    int r=checkReady84();
    return r==1?activate84():r;
}
static void failCard29(void){
    vsBox29("LINK BATTLE","RECONNECT");
    centerText(120,61,"COULD NOT CONNECT",HEAVY,GOLD);
    centerText(120,84,wireless83?"CHECK BOTH WIRELESS ADAPTERS":"CHECK BOTH GAMES AND THE CABLE",NORMAL,TEXT);
    keyPrompt(93,146,"A","BACK",EDGE);
    vsFlush29(VS_LOST29);
}
// Both drivers ask for another lobby. Reuse the bounded MULTI exchange.
// A stale offer, another race, unplug or cancellation cannot start a race.
static int returnLobby32(int result){
    if(result<VS_TIMEUP29||result>VS_DRAW29)return 0;
    u16 tx[5]={(u16)(LINK_HELLO29+4+(result+1)),(u16)vs29.stamp,
              (u16)(vs29.stamp>>16),(u16)vs29.serial,vs29.sig},rx[5];
    int port=meet29(tx,rx,5,1,2);
    if(port!=(int)vs29.local)return 0;
    for(int i=0;i<5;i++)if(tx[i]!=rx[i])return 0;
    return 1;
}
// A single finisher has a real time. Do not give the trailing car that time.
static void resultSeat32(unsigned index,int y){
    const TwinSeat29 *seat=vs29.seats+index;
    const VsClock29 *clock=vs29.clocks+index;
    int local=index==vs29.local;
    fillBox(8,y,224,30,local?SEA:NAVY);fillBox(8,y,3,30,local?GOLD:EDGE);
    textRun(17,y+5,index?"P2":"P1",HEAVY,local?GOLD:ICE);
    textRun(45,y+5,carsInfo20[seat->model].name,NORMAL,TEXT);
    rightText(226,y+5,gearNames[seat->gearbox],NORMAL,ICE);
    textRun(17,y+18,local?"YOU":"RIVAL",SMALL,local?GOLD:ICE);
    if(clock->finish==VS_NO_FINISH29){
        rightText(226,y+17,clock->expired?"TIME UP":"NO FINISH",NORMAL,ICE);
    }else{
        unsigned ms=clock->finish/6;
        char timed[]="0'00\"000";
        timed[0]+=(ms/60000)%10;twoDigits(timed+2,ms/1000%60);
        timed[5]+=ms/100%10;twoDigits(timed+6,ms%100);
        rightText(226,y+17,timed,HEAVY,GOLD);
    }
}
static void resultGap32(void){
    const VsClock29 *clock=vs29.clocks;
    if(clock[0].finish!=VS_NO_FINISH29&&clock[1].finish!=VS_NO_FINISH29){
        // Quantized crossings can differ by less than one displayed ms.
        unsigned a=clock[0].finish,b=clock[1].finish;
        unsigned units=((a>b?a-b:b-a)*10u+3u)/6u;
        char gap[]="0.0000 S";
        gap[0]+=units/10000u%10u;
        twoDigits(gap+2,units/100);twoDigits(gap+4,units%100);
        textRun(17,120,"TIME GAP",NORMAL,ICE);
        rightText(226,119,gap,HEAVY,TEXT);
    }else{
        int delta=car.s-rival.s;
        unsigned cm=((unsigned)mag(delta)*100u+2048u)>>12;
        char text[]=" 0000.00 M";
        twoDigits(text+1,cm/10000);twoDigits(text+3,cm/100);twoDigits(text+6,cm);
        char *p=text+1;
        while(p<text+4&&*p=='0')++p;
        *--p=!cm?' ':delta<0?'-':'+';
        textRun(17,120,"YOUR GAP",NORMAL,ICE);
        rightText(226,119,p,HEAVY,TEXT);
    }
}
static int rematch32;
#include "../challenge53/drop.h"
// Use the cable proposal on both screens. A held accelerator or an
// earlier menu confirmation cannot authorize a race.
static __attribute__((noinline)) int confirm84(void){
    proposal29();
    for(;;){
        blank();
        int hit=btn53();
        if((hit&B)||!idle83())return 0;
        if(readyPress85(hit,prev))return checkReady84()==1;
    }
}
// The bitmap proposal borrows the route and VRAM. Restore both on B,
// without touching the solo clock, car physics, profile or ghost recorder.
static __attribute__((noinline)) void resume84(void){
    setBitmap();
    for(int i=0;i<16;i++){
        if(i<8)decodeChunk(tourRoads,(courseId>>1)*8+i,roadImage+i*4096);
        else decodeChunk(i<12?world_back:world_actors,((courseId&~1u)+night)*4+(i&3),
                         (i<12?skyImage:objectImage)+(i&3)*4096);
        audioPump(3);
    }
    for(int i=0;i<((ROAD_END+513)>>9);++i){restoreRoad(i);audioPump(3);}
    dma(letters,VR(0xd000),HSIZE);
    oldAngle=shown=activeArt=navId=shownSignal=-1;meter.valid=0;
    music.paused=0;state=RUN;data();
}
static __attribute__((noinline)) int listen84(void){
    if(state!=RUN){
        if(state!=COUNT&&wireless83){leave83(0);retry84=6;}
        return 0;
    }
    if(seek84()!=1)return 0;
    solo84=1;prev=~REG(0x130)&1023;
    vs29.active=vs29.serial=vs29.local=0;vs29.outcome=VS_WAIT29;
    unsigned opts=linkOptions32(courseId|(night?0:DAYLIGHT29)|
                               (ROAD_WET?32:0)|SPEEDUP29|BODY29);
    int r=exchange29(opts);
    if(r!=1){
        if(r==-2){videoBlank();stopRaster();DISPLAY=0;decline84();
            videoBlank();raster53();DISPLAY=night?NIGHT_DISPLAY:0x1741;
        }else{leave83(0);retry84=45;}
        solo84=0;
        return 1;
    }
    offer53=vs29.mode;
    if(!notice53(1)){
        // notice53 restored the HUD and armed raster DMA for the next frame.
        solo84=0;return 1;
    }
    if(!confirm84()){
        decline84();resume84();solo84=0;return 1;
    }
    music.paused=0;solo84=0;
    reserved84=rematch32=1;taContinue=played=0;
    state=MENU;mode19=STREET;timedMode=FREE_DRIVE;tick=0;
    return 1;
}
static int lobby29(void){
    if(reserved84){
        reserved84=rematch32=0;
        return activate84();
    }
    unsigned opts=rematch32?vs29.mode:6|DAYLIGHT29|SPEEDUP29|BODY29;
    rematch32=0;
    int row=0,ready=0,redraw=1;
    vs29.active=vs29.serial=vs29.local=0;vs29.outcome=VS_WAIT29;
    if(!pending53)release53();
    if(!pending53&&!found84)detect84();
    if(found84)opts=choice84;
    if(pending53){
        pending53=0;
        ready=promote53(opts);if(ready==1)redraw=0;
    }
    for(;;){
        if(paired83)redraw=0;
        if(redraw){
            if(ready!=1)vs29.mode=linkOptions32(opts);
            if(ready<0)failCard29();
            else if(ready)proposal29();
            else lobbyPaint29(vs29.mode,row);
            redraw=0;
        }else blank();
        int k=(~REG(0x130))&1023;int hit=k&~prev;prev=k;
        if(found84){
            if((hit&B)&&!paired83){choice84=opts;return 0;}
            if((hit&L)&&!paired83){
                muted84=!muted84;wait84=retry84=0;
                if(muted84)leave83(0);else detect84();
                redraw=1;continue;
            }
            if(!paired83&&seek84()<0){redraw=1;continue;}
            if(paired83){
                choice84=opts;
                int status=exchange29(linkOptions32(opts));
                if(status==-1){leave83(0);retry84=45;return 0;}
                if(status==1){
                    offer53=vs29.mode;
                    if((!intrusion84||notice53(0))&&confirm84())return activate84();
                }
                decline84();return 0;
            }
            if(!hit)continue;
        }else{
            if(!hit)continue;
            if(hit&B){
                if(!ready)return 0;
                ready=0;redraw=1;continue;
            }
            // The cable setup and error cards keep their original controls.
            if(ready==1?readyPress85(hit,k):(hit&(A|START))){
                if(ready<0){ready=0;redraw=1;continue;}
                int r=ready?accept29():exchange29(vs29.mode);
                if(r==1&&ready)return 1;
                ready=r==-2?0:r;redraw=1;continue;
            }
        }
        if(ready)continue;
        if(!found84 && (hit&L)){entry53();return 0;}
        if(!found84 && (hit&R)){
            if(challenge53()){
                opts=offer53;ready=promote53(opts);
            }
            redraw=ready!=1;continue;
        }
        if(hit&(UP|DOWN))row=cyclePick(row,(hit&UP)?-1:1,4);
        else if(hit&(LEFT|RIGHT)){
            int delta=(hit&LEFT)?-1:1;
            if(!row){
                unsigned index=cyclePick(opts&31,delta,18);
                opts=(opts&~31u)|index;
            }else if(row==1){
                unsigned id=opts&31;
                if(id>=16)continue;
                if(id/2==4)opts^=32;
                else opts=(opts&~96u)|((unsigned)cyclePick((opts>>5)&3,delta,4)<<5);
            }else opts^=row==2?SPEEDUP29:BODY29;
        }
        redraw=1;
    }
}
// The session is disposable. An incomplete final acknowledgement reports
// a connection error even if the local simulation already crossed a gate.
static __attribute__((noinline)) int confirmMatch30(int result){
    u16 tx[4]={LINK_HELLO29+3,vs29.sig,(u16)(result+1),(u16)vs29.serial},rx[4];
    if(wireless83){
        if(sync83(AIR_FINISH83,tx,rx,4,180)!=1)return LINK_LOST29;
        for(int i=0;i<4;i++)if(tx[i]!=rx[i])return LINK_MISMATCH29;
        return result;
    }
    // Keep SIO active long enough for P1 to consume the final latched
    // word, even if P1 had to skip a display frame. Do not clock over it.
    if(!vs29.local)for(int n=0;n<9;n++){audioPump(2);videoBlank();}
    wire29.state=0;wire29.seq=0;
    for(int wait=0;wait<45;wait++){
        audioPump(2);
        slotWait30();
        int ok=linkFrame29(tx,rx,4);
        if(ok<0)break;
        if(!ok)continue;
        if(linkPort29()!=(int)vs29.local)return LINK_MISMATCH29;
        for(int i=0;i<4;i++)if(tx[i]!=rx[i])return LINK_MISMATCH29;
        return result;
    }
    return LINK_LOST29;
}
static void closeMatch29(void){
    cacheW5=0;packetsW5=0;
    int result=vs29.outcome;
#ifdef DUSK_AUDIO
    music.effect=-1;menuAudio(-1);
#endif
    if((result>=VS_TIMEUP29 || result==LINK_END29) && vs29.ready){
        videoBlank();stopRaster();
        DISPLAY=0;REG(0x50)=0xff;REG(0x54)=16;
        result=confirmMatch30(result);
    }
    vs29.outcome=result;
    videoBlank();if(!wireless83)linkClose29();setBitmap();soundInit();
    int settled=result>=VS_TIMEUP29&&result<=VS_DRAW29;
#ifdef DUSK_AUDIO
    // A draw or a failed connection gets no win or loss announcement.
    if(settled&&result!=VS_DRAW29)
        menuAudio(result==VS_TIMEUP29||vs29.clocks[vs29.local].expired?
                  M_TIMEUP24:result==(int)vs29.local?M_WIN:M_LOSE24);
#endif
    vsBox29("LINK BATTLE","EXHIBITION RESULT");
    const char *message=result==LINK_MISMATCH29?"SYNC ERROR":
        result==LINK_LOST29?"CONNECTION LOST":result==LINK_END29?"RACE CANCELLED":
        result==VS_TIMEUP29?"TIME UP":result==VS_DRAW29?"DRAW":
        result==(int)vs29.local?"YOU WIN":"YOU LOSE";
    centerText(120,29,message,HEAVY,result==(int)vs29.local?GOLD:TEXT);
    if(settled){
        resultSeat32(0,44);resultSeat32(1,78);resultGap32();
        keyPrompt(20,146,"A","LOBBY",RED);
        keyPrompt(142,146,"B","TITLE",EDGE);
    }else{
        seatCard29(0,54);seatCard29(1,81);
        centerText(120,119,"NO RESULT RECORDED",NORMAL,ICE);
        keyPrompt(92,146,"A","TITLE",RED);
    }
    vsFlush29(VS_END29);
    rematch32=0;
    for(int age=0;age<(settled?879:1200);age++){
        blank();int k=(~REG(0x130))&1023;int hit=k&~prev;prev=k;
        if(wireless83 && air83.phase==AIR_FINISH83 && !idle83())paired83=0;
        if(age<15)continue;
        if(hit&B)break;
        if(hit&(A|START)){
            if(settled)rematch32=returnLobby32(result);
            break;
        }
    }
    leave83(!rematch32);
    vs29.active=0;played=0;taContinue=0;
    mode19=STREET;timedMode=FREE_DRIVE;state=MENU;tick=0;
}
