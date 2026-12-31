// Driver menu. The front end uses a dedicated, native 240 x 160 Mode 3 canvas.
// Only menu inputs trigger a redraw. The raster IRQ/DMA state is owned by the race.
#include "profiles.h"
#ifdef DUSK_TA
#include "rankings.h"
static int taContinue,taPlace;
static unsigned taSeed=1;
static void recordStrip(void);
static void taTime(char *out,unsigned frames);
#endif
extern const u32 titleV3Frame[19200];
#include "../build/panel31/options.h"
#ifdef S31_PANEL
#include "../panel31/panel.h"
#else
extern const u16 uiArt[63296];
#endif
#define screen shared.canvas
#include "letters.h"
#define RGB5(r,g,b) ((r)|((g)<<5)|((b)<<10))
enum {INK=RGB5(1,1,2), DARK=RGB5(2,2,3), PANEL=RGB5(3,3,4), RAISED=RGB5(5,5,6),
      EDGE=RGB5(9,9,11), TEXT=RGB5(30,30,31), MUTED=RGB5(20,21,23),
      RED=RGB5(28,4,6), GOLD=RGB5(31,25,6), SEA=RGB5(3,11,25),
      NAVY=RGB5(1,3,8), ICE=RGB5(20,27,31), SHADE=RGB5(4,6,11)};
enum {UI_SAVE,UI_ACTIONS,UI_DELETE,UI_DATA,UI_MAKE,UI_CAR,UI_GEAR,UI_TUNE,
      UI_NAME,UI_MODE,UI_COURSE,UI_ROUTE,UI_WEATHER,UI_TIME,UI_RIVAL};
static int page,driverIndex,actionRow,confirmErase,typing,editLen,replacing,started;
static unsigned played;
static int allow53;
static Driver draft;
static const char kb[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-. ";
// Gearbox 2 is an existing saved AT+ record. Display it as AT without
// changing its identity in driver, ranking or linked-seat storage.
static const char *gearNames[]={"AT","MT","AT"};
static const char *sectionNames[]={"FULL RUN","SECTION 1","SECTION 2","SECTION 3","SECTION 4"};
static const char *stageTitles[]={"SAVE SELECT","SAVE SELECT","SAVE SELECT","SAVED DATA",
    "SELECT MAKE","SELECT CAR","TRANSMISSION","TUNING COURSE","NAME ENTRY",
    "SELECT MODE","SELECT COURSE","SELECT ROUTE","WEATHER","TIME OF DAY","SELECT RIVAL"};
#ifdef DUSK_AUDIO
static const char *trackTitle(int index){
    static const char *const titles[]={
#include "tracks.h"
    };
    return titles[index];
}
#endif
static int profilesUsed(void){
    int n=0; for(int i=0;i<5;i++)n+=drivers[i].used;return n;
}
// Keep one ARM implementation for the menu and overlays.
#if defined(__arm__) && !defined(TOUR_LARGE_MENU37)
__attribute__((noinline))
#endif
static void fillBox(int x,int y,int w,int h,int ink){
    if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;}
    if(x+w>240)w=240-x;
    if(y+h>160)h=160-y;
    if(w<=0||h<=0)return;
    u32 pair=(unsigned)ink*65537u;
    for(int j=0;j<h;j++){
        u16 *p=screen+(y+j)*240+x;
        int n=w;
        if(x&1){*p++=ink;--n;}
        u32 *d=(u32*)p;
        for(;n>=8;n-=8){d[0]=d[1]=d[2]=d[3]=pair;d+=4;}
        for(;n>=2;n-=2)*d++=pair;
        if(n)*(u16*)d=ink;
    }
}
// Keep one ARM implementation for the menu and overlays.
#if defined(__arm__) && !defined(TOUR_LARGE_MENU37)
__attribute__((noinline))
#endif
static void borderBox(int x,int y,int w,int h,int ink){
    fillBox(x,y,w,1,ink);fillBox(x,y+h-1,w,1,ink);
    fillBox(x,y,1,h,ink);fillBox(x+w-1,y,1,h,ink);
}
static void artRect(int x,int y,int w,int h,int offset){
#ifdef S31_PANEL
    const u16 *p=panelWeather31(offset);
#else
    const u16 *p=uiArt+offset;
#endif
    for(int j=0;j<h;j++){
        u16 *out=screen+(y+j)*240+x;
        for(int i=0;i<w;i++,p++)if(!(*p&32768))out[i]=*p;
    }
}
static void twoDigits(char *out,unsigned n){
    out[0]='0'+(n/10)%10;out[1]='0'+n%10;
}
static void formatBest(char *out,unsigned n){
#ifdef DUSK_TA
    taTime(out,n);
#else
    if(!n){out[0]='-';out[1]=':';out[2]=out[3]='-';out[4]='.';out[5]=out[6]='-';out[7]=0;return;}
    unsigned cs=((unsigned long long)n*438900u+131072)>>18;
    if(cs>=60000){out[0]='0'+(cs/60000)%10;out++;}
    out[0]='0'+cs/6000%10;out[1]=':';twoDigits(out+2,cs/100%60);
    out[4]='.';twoDigits(out+5,cs%100);out[7]=0;
#endif
}
static void timePlayed(char *out,unsigned ticks){
    unsigned seconds=(unsigned)(((unsigned long long)ticks*4389u)>>18);
    if(seconds>=36000000)seconds=35999999;
    unsigned hours=seconds/3600;
    if(hours>99){*out++='0'+hours/1000;*out++='0'+(hours/100)%10;}
    twoDigits(out,hours);out[2]=':';twoDigits(out+3,(seconds/60)%60);
    out[5]=':';twoDigits(out+6,seconds%60);out[8]=0;
}
#include "../garage/preview/show.h"
static void keyPrompt(int x,int y,const char *btn,const char *labelText,int accent){
    int w=textRun(0,0,btn,SMALL,-1)+6;
    fillBox(x,y,w,9,accent);
    centerText(x+w/2,y+2,btn,SMALL,TEXT);
    textRun(x+w+4,y+2,labelText,SMALL,TEXT);
}
#include "../garage/menu.h"
static void fileRow(int i){
    const Driver *d=&drivers[i];int x=10,y=36+21*i,sel=i==driverIndex;
    fillBox(x,y,98,19,sel?RAISED:PANEL);
    borderBox(x,y,98,19,sel?RED:EDGE);
    if(sel)fillBox(x,y,3,19,RED);
    char num[3]={'0',(char)('1'+i),0};
    textRun(x+6,y+6,num,NORMAL,sel?TEXT:MUTED);
    fillBox(x+20,y+4,1,11,EDGE);
    textRun(x+25,y+3,d->used?d->name:"NEW DRIVER",HEAVY,d->used||sel?TEXT:MUTED);
    textRun(x+25,y+12,d->used?carsInfo20[d->model].code:"EMPTY SLOT",SMALL,MUTED);
}
#ifdef TOUR_RED72
#include "../red72/prompt.h"
#endif
static void saveSelect(void){
    const Driver *d=&drivers[driverIndex];
    fillBox(0,0,240,160,INK);
    fillBox(5,4,230,153,DARK);borderBox(5,4,230,153,EDGE);
#ifdef DUSK_AUDIO
    // A full-card repaint can overlap a short queue after Back. Feed
    // Direct Sound before the five rows and again before the car panel.
    audioPump(1);
#endif
    fillBox(5,4,230,2,RED);
    textRun(10,9,"SAVE SELECT",DISPLAY_FACE,TEXT);
    textRun(11,26,"INITIAL D / SELECT A DRIVER",SMALL,MUTED);
    char used[]="0 / 5 USED";used[0]+=(char)profilesUsed();
    rightText(228,15,used,SMALL,MUTED);
#ifdef TOUR_RED72
    rightText(228,26,offline72?"NO SAVE":"R75 RED6",SMALL,offline72?RED:ICE);
#endif
    fillBox(6,33,228,1,EDGE);
    for(int i=0;i<5;i++)fileRow(i);
#ifdef DUSK_AUDIO
    audioPump(1);
#endif
    fillBox(113,36,116,103,PANEL);fillBox(113,36,2,13,RED);
    if(!d->used){
        char name[]="FILE 01";name[6]+=driverIndex;
        textRun(119,40,name,SMALL,MUTED);
        borderBox(161,59,20,20,EDGE);
        fillBox(170,64,2,10,MUTED);fillBox(166,68,10,2,MUTED);
        centerText(171,88,"NEW DRIVER",HEAVY,TEXT);
        centerText(171,101,"EMPTY SLOT",SMALL,MUTED);
    }else{
        int act=page!=UI_SAVE;
        textRun(119,39,"LAST USED CAR",SMALL,MUTED);
        modelLabel20(171,47,d->model,108);
        fillBox(118,57,106,act?44:49,INK);
        drawCar20(d->model,d->paint,171,act?79:82,act?82:91);
        char play[12],pb[10];timePlayed(play,d->ticks);formatBest(pb,d->best);
        if(!act){
            textRun(118,110,"PLAY TIME",SMALL,MUTED);
            rightText(224,110,"BEST",SMALL,MUTED);
#ifdef DUSK_TA
            textRun(118,118,play,play[8]?SMALL:NORMAL,TEXT);
#else
            textRun(118,118,play,NORMAL,TEXT);
#endif
            rightText(224,118,pb,NORMAL,TEXT);
            fillBox(118,128,106,1,EDGE);
            textRun(118,131,paintName20(d->model,d->paint),SMALL,MUTED);
            rightText(224,131,gearNames[d->gearbox],SMALL,TEXT);
        }else{
            const char *names[]={"CONTINUE","CHANGE CAR","DELETE SAVE"};
            for(int a=0;a<3;a++){
                int x=117+(a==1?56:0),y=104+(a==2?17:0);
                int w=a==2?108:52;
                fillBox(x,y,w,14,actionRow==a?RED:RAISED);
                borderBox(x,y,w,14,actionRow==a?TEXT:EDGE);
                centerText(x+w/2,y+5,names[a],SMALL,TEXT);
            }
        }
    }
    fillBox(10,142,219,1,EDGE);
    keyPrompt(11,145,"D-PAD","SELECT",EDGE);
    keyPrompt(98,145,"A","CONFIRM",RED);
    keyPrompt(184,145,"B","BACK",EDGE);
    if(page==UI_DELETE){
        fillBox(43,49,158,67,INK);fillBox(40,46,158,67,DARK);
        borderBox(40,46,158,67,EDGE);fillBox(40,46,158,2,RED);
        centerText(119,54,"ARE YOU SURE?",HEAVY,TEXT);
        centerText(119,68,"DELETE DRIVER",SMALL,MUTED);
        centerText(119,77,d->name,HEAVY,TEXT);
        for(int i=0;i<2;i++){
            int x=52+70*i;fillBox(x,91,64,15,i==confirmErase?RED:RAISED);
            borderBox(x,91,64,15,i==confirmErase?TEXT:EDGE);
            centerText(x+32,95,i?"YES":"NO",NORMAL,TEXT);
        }
    }
}
static void ribbon(int x,int y,int w,int h,int color){
    for(int i=0;i<h;i++)fillBox(x+(h-i)/4,y+i,w,1,color);
}
static void drawRoute(int x,int y){
    const u8 *q=ACTIVE.preview;
    fillBox(x,y,88,56,NAVY);
    for(int i=1;i<150;i++){
        int a=q[2*i-2],b=q[2*i-1],dx=q[2*i]-a,dy=q[2*i+1]-b;
        int n=mag(dx)+mag(dy)+1;
        // Same integer samples as j*delta/n, including negative deltas.
        int ex=0,ey=0;
        for(int j=0;j<n;j++){
            fillBox(x+a,y+b,2,2,ICE);
            ex+=mag(dx);ey+=mag(dy);
            if(ex>=n){ex-=n;a+=dx<0?-1:1;}
            if(ey>=n){ey-=n;b+=dy<0?-1:1;}
        }
#ifdef DUSK_AUDIO
        if(i==75)audioPump(1);
#endif
    }
    fillBox(x+q[298]-1,y+q[299]-1,4,4,RED);
    fillBox(x+q[0]-1,y+q[1]-1,4,4,GOLD);
}
static int loopEntry27(void);
static void uiFooter(void){
    fillBox(0,141,240,19,NAVY);
    fillBox(0,141,240,1,SEA);fillBox(0,142,240,1,ICE);
#ifdef DUSK_TA
    if(page>=UI_COURSE)recordStrip();
    if(page==UI_ROUTE||page==UI_WEATHER||page==UI_TIME){
        int last=page==UI_TIME||(mode19==ATTACK&&
            ((page==UI_ROUTE&&courseId>=16)||(page==UI_WEATHER&&courseId/2==4)));
        keyPrompt(5,147,"D-PAD",page==UI_ROUTE?"ROUTE":page==UI_WEATHER?"WEATHER":"DAY/NIGHT",SEA);
        keyPrompt(103,147,"A",last?"START":"OK",RED);
        keyPrompt(188,147,"B","BACK",EDGE);
        return;
    }
    if(page==UI_COURSE){
        keyPrompt(5,147,BATTLE?"D-PAD":"L",BATTLE?"MOVE":timedMode?"FREE RUN":"TIME LIMIT",SEA);
        keyPrompt(80,147,"R","RANKS",SEA);
        keyPrompt(143,147,"A","OK",RED);
        keyPrompt(188,147,"B","BACK",EDGE);
        return;
    }
#endif
    if(page==UI_TUNE){
        keyPrompt(4,147,"<>","COURSE",SEA);keyPrompt(73,147,"R","PARTS",SEA);keyPrompt(141,147,"A","OK",RED);keyPrompt(187,147,"B","BACK",EDGE);
    }else if(page==UI_DATA&&loopEntry27()){
        keyPrompt(4,147,"L","TUNE",SEA);keyPrompt(62,147,"R","LEGEND",SEA);
        keyPrompt(142,147,"A","OK",RED);keyPrompt(187,147,"B","BACK",EDGE);
    }else if(page==UI_DATA||page==UI_GEAR){
        keyPrompt(5,147,"L","TUNING",SEA);keyPrompt(104,147,"A","CONFIRM",RED);keyPrompt(188,147,"B","BACK",EDGE);
    }else if(page==UI_NAME){
        keyPrompt(5,147,"A","TYPE",SEA);keyPrompt(61,147,"B",editLen?"ERASE":"BACK",EDGE);
        keyPrompt(133,147,"START","FINISH",RED);
    }else{
        int move=(page==UI_WEATHER&&courseId<16)||page==UI_MODE||page==UI_ROUTE||page==UI_CAR||page==UI_GEAR||page==UI_COURSE||page==UI_TIME;
        if(move)keyPrompt(5,147,"L/R","COURSE",SEA);
        else keyPrompt(5,147,"SELECT","VIEW",SEA);
        keyPrompt(103,147,"A",page==UI_TIME?"START":"CONFIRM",RED);
        keyPrompt(188,147,"B","BACK",EDGE);
    }
}
static void optionBar(const char *value,const char *hint,int change){
    ribbon(16,105,204,20,NAVY);
    ribbon(18,106,200,17,SEA);
    fillBox(29,105,186,1,ICE);
    centerText(120,111,value,HEAVY,TEXT);
    if(change){
        textRun(29,111,"<",HEAVY,GOLD);textRun(205,111,">",HEAVY,GOLD);
    }
    centerText(120,130,hint,SMALL,NAVY);
}
static void keyboard(void){
    fillBox(10,31,220,102,NAVY);
    borderBox(10,31,220,102,SEA);
    textRun(19,40,"DRIVER",HEAVY,ICE);
    for(int i=0;i<5;i++){
        char name[2]={draft.name[i],0};
        int x=87+i*25;
        if(i<editLen)centerText(x+8,36,name,DISPLAY_FACE,TEXT);
        fillBox(x,52,17,2,i==editLen?GOLD:SEA);
    }
    for(int i=0;i<40;i++){
        int x=15+21*(i%10),y=59+17*(i/10);
        char letter[2]={i<39?kb[i]:0,0};
        fillBox(x,y,20,16,i==typing?RED:SHADE);
        if(i==typing)borderBox(x,y,20,16,TEXT);
        if(i<38)centerText(x+10,y+5,letter,HEAVY,TEXT);
        else centerText(x+10,y+6,i==38?"SP":"END",SMALL,GOLD);
    }
}
#include "../arcade/progress.h"
#include "../arcade/pages.h"
#include "../card22/menu.h"
#include "../loop27/controls.h"
#include "../loop27/menu.h"
#include "../prefs34/store.h"
#include "../prefs34/menu.h"
#include "../card37/menu.h"
#ifdef TOUR_CARD43
#include "../card43/select.h"
static void codes43(void);
#endif
static void menuPaint(void){
#ifdef TOUR_CARD43
    if(notice43){message43();return;}
    if(codePage43){codes43();return;}
#endif
    if(page==UI_DATA&&recordPage37){paintRecords37();return;}
    if(page==UI_DATA&&panel27){drawLoop27();return;}
    if(page==UI_DATA&&prefPanel34){paintPref34();return;}
    if(page==UI_MODE){drawMode19(mode19,buntaOK(),points19);
        if(found84){fillBox(0,131,240,13,NAVY);
            centerText(120,133,muted84?"AUTO OFF   SELECT FOR LINK":"WIRELESS   ACCEPTING CHALLENGERS",NORMAL,GOLD);}
        else if(allow53){fillBox(0,131,240,13,NAVY);centerText(120,133,"ACCEPTING CHALLENGERS",NORMAL,GOLD);}
        return;}
    if(page<=UI_DELETE){saveSelect();return;}
#ifdef S31_PANEL
    panelBack31(screen,page==UI_MAKE||page==UI_CAR||page==UI_RIVAL||
                         (page==UI_COURSE&&(mode19==STREET||mode19==CHALLENGE)));
#else
    dma(uiArt,screen,sizeof(screen));
    dma(uiArt+38400,screen,240*24*2);
#endif
#ifdef DUSK_AUDIO
    // The backdrop, car and text together can span four LCD frames.
    // Refill after the blocking background copies as well as at VBlank.
    audioPump(1);
#endif
    textRun(7,6,stageTitles[page],DISPLAY_FACE,INK);
    textRun(6,5,stageTitles[page],DISPLAY_FACE,TEXT);
    char file[]="FILE 01";file[6]+=driverIndex;
    rightText(234,5,file,SMALL,TEXT);
    rightText(234,14,draft.front?"FRONT":"CHASE",SMALL,GOLD);
    if(page==UI_NAME){
        keyboard();
    }else if(page==UI_DATA){
        const Driver *d=&drivers[driverIndex];
        fillBox(9,30,222,103,NAVY);borderBox(9,30,222,103,SEA);
        char play[12],pb[10];timePlayed(play,d->ticks);formatBest(pb,d->best);
        textRun(17,38,d->name,DISPLAY_FACE,TEXT);
        rightText(222,42,carsInfo20[d->model].name,fitFace20(carsInfo20[d->model].name,130),ICE);
        fillBox(16,57,207,1,SEA);
#ifdef TOUR_CARD43
        char left43[]="PLAYS 00";twoDigits(left43+6,uses43);
        textRun(17,62,left43,SMALL,uses43<5?GOLD:ICE);
#endif
        drawCar20(d->model,d->paint,72,94,108);
        char pack[12],lvl[]="LV 00";courseName22(pack,d->model,tuning22.package);
        twoDigits(lvl+3,tuning22.level);textRun(18,119,pack,SMALL,ICE);rightText(122,119,lvl,SMALL,GOLD);
        textRun(137,65,"PLAY TIME",SMALL,ICE);textRun(137,74,play,HEAVY,TEXT);
        textRun(137,85,"FULL RUN BEST",SMALL,ICE);textRun(137,93,pb,HEAVY,GOLD);
        char racer[]="00";twoDigits(racer,rank27);
        textRun(137,106,"RACER LV",SMALL,ICE);rightText(221,105,racer,HEAVY,TEXT);
        centerText(119,135,"<> RECORDS     UP/DOWN CARD OPTIONS",SMALL,NAVY);
        char account[13];writeAmount19(account,points19,0);
        textRun(137,118,"PTS",SMALL,ICE);rightText(221,117,account,HEAVY,GOLD);
    }else if(page==UI_MAKE){
        makerPage20();return;
    }else if(page==UI_CAR){
        vehiclePage20();return;
    }else if(page==UI_GEAR){
        const char *gears[]={"AUTOMATIC","MANUAL"};
        const char *controls[]={"L KICKDOWN","L DOWN   /   R UP"};
        int selected=draft.gearbox==1;
        for(int j=0;j<2;j++){
            int sel=selected==j,x=23+100*j;
            ribbon(x,49,86,34,NAVY);ribbon(x+1,50,84,32,sel?RED:SHADE);
            centerText(x+47,59,gearNames[j],DISPLAY_FACE,sel?TEXT:ICE);
        }
        optionBar(gears[selected],controls[selected],1);
    }else if(page==UI_TUNE){
        paintPackage22();
    }else if(page==UI_RIVAL || (page==UI_COURSE && (mode19==STREET||mode19==CHALLENGE))){
        arcadeCourse19();return;
    }else if(page==UI_COURSE||page==UI_ROUTE){
        fillBox(11,35,110,60,NAVY);drawRoute(21,37);
        ribbon(121,38,104,54,NAVY);
        centerText(175,47,ACTIVE.name,HEAVY,TEXT);
        if(mode19==ATTACK&&(courseId/2==4||courseId>=16))
            centerText(176,59,courseId>=16?"SNOW / NIGHT":"NIGHT ONLY",SMALL,ICE);
        int j=draft.section,len=j?ACTIVE.check[j]-ACTIVE.check[j-1]:ROAD_END;
        centerText(178,70,ACTIVE.direction,HEAVY,GOLD);
        char distance[]="0000 M";
        twoDigits(distance,len/100);twoDigits(distance+2,len%100);
        centerText(176,81,distance,SMALL,ICE);
        if(page==UI_COURSE){optionBar(BATTLE?class18[level18]:timedMode?"TIME LIMIT":sectionNames[j],"",1);centerText(63,95,"LEFT/RIGHT COURSE",SMALL,NAVY);centerText(171,95,BATTLE?"UP/DOWN LEVEL":timedMode?"L  FREE RUN":"UP/DOWN SECTION",SMALL,NAVY);}
        else if(mode19==ATTACK){
            textRun(129,70,"<",HEAVY,GOLD);textRun(215,70,">",HEAVY,GOLD);
            raceSong19(105,20);
        }else optionBar(ACTIVE.direction,"",1);
    }else if(page==UI_WEATHER){
        fillBox(68,38,104,54,NAVY);artRect(70,40,100,50,53296);
        if(mode19==ATTACK){
            for(int wet=0;wet<2;wet++){
                int x=9+wet*173;
                fillBox(x,56,49,17,NAVY);
                fillBox(x+1,57,47,15,rainMode==wet?RED:SHADE);
                centerText(x+24,61,wet?"RAIN":"DRY",HEAVY,rainMode==wet?TEXT:MUTED);
            }
            centerText(120,96,courseId/2==4?"NIGHT ONLY":ACTIVE.caption,SMALL,NAVY);
            raceSong19(105,20);
        }else optionBar(courseId>=16?"SNOW":rainMode?"RAIN":"DRY",ACTIVE.caption,courseId<16);
    }else{
        for(int j=0;j<2;j++){
            int x=11+j*113;
            fillBox(x-2,30,104,68,draft.night==j?RED:NAVY);
            artRect(x,32,100,50,53296+5000*j);
            centerText(x+50,86,j?"NIGHT":"DAY",HEAVY,TEXT);
#ifdef DUSK_AUDIO
            // Back-to-back L/R redraws include both time-of-day previews.
            if(!j)audioPump(1);
#endif
        }
#ifdef DUSK_AUDIO
        ribbon(9,104,216,20,NAVY);
        keyPrompt(17,110,"L","",SEA);
        keyPrompt(209,110,"R","",SEA);
        char song[]="BGM 00";twoDigits(song+4,music.pick);
        textRun(34,112,music.pick && music.pick<13?song:"BGM",SMALL,GOLD);
        centerText(134,111,trackTitle(music.pick),NORMAL,TEXT);
#else
        optionBar(draft.night?"NIGHT":"DUSK","AKINA  /  DRY  /  DOWNHILL",1);
#endif
    }
    uiFooter();
}
static void storeShared(int j){
    // Keep the dry PB in the shared driver record even after rain runs.
    if(rainMode){
        unsigned pb=drivers[j].best;u8 saved[2][DRIVER_RECORD_BYTES];
        int n=driverLatest(j,saved);
        drivers[j].best=n>=0&&saved[n][3]?driverWord(saved[n]+12):0;
        storeDriver(j);drivers[j].best=pb;
    }else storeDriver(j);
    if(courseId){
        unsigned id=courseId,pb=drivers[j].best;
        courseId=0;
        u8 records[2][DRIVER_RECORD_BYTES];int n=driverLatest(j,records);
        drivers[j].best=n>=0?driverWord(records[n]+12):0;
        storeDriver(j);courseId=id;drivers[j].best=pb;
    }
}
static void commitDraft(void){
    Driver *d=&drivers[driverIndex];
#ifdef TOUR_CARD43
    if(d->used&&draft.model!=activeModel22){
        // Normalize legacy v1/v2 first. A cut after updating the profile
        // but before switching the active progress must expose its old ID.
        save19(driverIndex);
        if(!parkProgress43(driverIndex,activeModel22)||
            restoreProgress43(driverIndex,draft.model,1)<0){notice43=3;return;}
    }
#endif
    int tuneDirty=selectModel22(d->used);
    *d=draft;
    d->used=draft.used=1;
    storeShared(driverIndex);
#ifdef TOUR_CARD43
    if(accepted43!=draft.model+1)accept43(driverIndex);
    else
#endif
    if(tuneDirty)save19(driverIndex);
}
static int cyclePick(int current,int delta,int count){
    if(!delta)return current;
    int n=current+delta;
    return n<0?count-1:n>=count?0:n;
}
static void makeDraft(void){
    draft=drivers[driverIndex];if(draft.section>ACTIVE.sections)draft.section=0;
    if(!draft.used)draft.night=1;
    initGarage20();
    editLen=typing=0;
    while(editLen<5&&draft.name[editLen])editLen++;
}
static void nameKeys(int hit){
    if(hit&B){
        if(editLen){draft.name[--editLen]=0;if(typing==39)typing=0;}
        else page=tuneCount22(draft.model)==1?UI_GEAR:UI_TUNE;
        return;
    }
    if(hit&LEFT)typing=typing%10?typing-1:typing+9;
    if(hit&RIGHT)typing=typing%10==9?typing-9:typing+1;
    if(hit&UP)typing=(typing+30)%40;
    if(hit&DOWN)typing=(typing+10)%40;
    if((hit&START)||((hit&A)&&typing==39)){
        while(editLen && draft.name[editLen-1]==' ')draft.name[--editLen]=0;
        if(!editLen){
            draft.name[0]='S';draft.name[1]='E';draft.name[2]='G';draft.name[3]='A';
            draft.name[4]=0;editLen=4;
        }
        commitDraft();mode19=STREET;page=UI_MODE;
    }else if((hit&A)&&editLen<5&&(typing!=38||editLen)){
        draft.name[editLen++]=kb[typing];draft.name[editLen]=0;
        if(editLen==5)typing=39;
    }
}
// Native advanceSavedCarSelection asks stock Change Car candidates for a
// package. Read the highlighted car, which may still be parked. Package A,
// paint, the optional-part cursor and cooldown do not indicate progress.
static int needsPackage36(void){
    if(!replacing||tuneCount22(draft.model)<=1)return 0;
    Tune22 t=forModel22();
    if(t.flags||t.step||t.level||t.mask||t.special)return 0;
    for(int i=0;i<8;i++)if(t.parts[i])return 0;
    return 1;
}
static void menuBack(void){
    switch(page){
    case UI_DELETE:page=UI_ACTIONS;break;
    case UI_TUNE:
        page=editCourse22==1?UI_DATA:editCourse22==4?UI_CAR:UI_GEAR;
        editCourse22=0;break;
    case UI_ACTIONS:page=UI_SAVE;break;
    case UI_MAKE:page=replacing?UI_ACTIONS:UI_SAVE;break;
    case UI_GEAR:page=(draft.used&&!replacing)?UI_ACTIONS:UI_CAR;break;
    case UI_DATA:page=UI_ACTIONS;break;
    case UI_MODE:page=UI_GEAR;replacing=0;break;
    default:page--;break;
    }
}
static void setBitmap(void){
    DISPLAY=0;stopRaster();
    REG(0x50)=REG(0x54)=0;
    REG(0x0c)=0;
    REG(0x20)=REG(0x26)=256;
    REG(0x22)=REG(0x24)=REG(0x28)=REG(0x2a)=REG(0x2c)=REG(0x2e)=0;
}
// Both the cold title and the menu return display the same Mode 3 frame.
// The canvas is idle here. Paint once, then switch only the prompt rows in VBlank.
enum { PROMPT_TOP75=120, PROMPT_ROWS75=10, PROMPT_ON75=36, PROMPT_PERIOD75=60 };
static void copyPrompt75(int visible){
    const int word=PROMPT_TOP75*120;
    const void *src=visible?(const void *)(screen+2*word):(const void *)(titleV3Frame+word);
    dma(src,VR(4*word),PROMPT_ROWS75*480);
}
static __attribute__((noinline)) void showTitle75(void){
    const char *label="PRESS START";
    int x=120-textRun(0,0,label,HEAVY,-1)/2,y=PROMPT_TOP75+1;
    dma(titleV3Frame,VR(0),sizeof(titleV3Frame));
    dma(titleV3Frame+PROMPT_TOP75*120,screen+PROMPT_TOP75*240,PROMPT_ROWS75*480);
    // The fixed label fits inside this band. Outline both pixels of each
    // heavy stroke in one pass, including the lower-right shadow.
    int pen=x;
    for(const char *p=label;*p;p++){
        const MenuGlyph *g=&menuAlphabet[*p-32];
        int w=g->advance;
        for(int r=0;r<7;r++){
            unsigned bits=g->row[r];
            for(int col=w-1;bits;col--,bits>>=1)if(bits&1){
                u16 *d=screen+(y+r)*240+pen+col;
                for(int j=-240;j<=240;j+=240)
                    d[j-1]=d[j]=d[j+1]=d[j+2]=INK;
                d[481]=d[482]=INK;
            }
        }
        pen+=w+2;
    }
    textRun(x,y,label,HEAVY,RGB5(31,26,7));
    copyPrompt75(1);
    blank();DISPLAY=0x0403;
}
static __attribute__((noinline)) void waitTitle75(int fresh){
    int phase=0;
    for(;;){
        blank();
        int k=(~REG(0x130))&1023;
        int press=fresh?k&~prev:k;prev=k;
        if(press&(A|START))return;
        if(++phase==PROMPT_ON75)copyPrompt75(0);
        else if(phase==PROMPT_PERIOD75){phase=0;copyPrompt75(1);}
    }
}
static void menuTitle(void){
#ifdef DUSK_AUDIO
    menuAudio(-1);
#endif
    setBitmap();showTitle75();
    report[1]=MENU;report[2]=255;
    waitTitle75(1);
    page=UI_SAVE;actionRow=0;
}
#ifdef DUSK_TA
#include "ta_pages.h"
#endif
static void switchRoute(unsigned next){
    courseId=next;
    if(courseId>=16)rainMode=0;
    loadRankings();
    u8 records[2][DRIVER_RECORD_BYTES];
    for(int j=0;j<5;j++){
        if(rainMode){
            u8 data[2][HUD_SPLIT_BYTES];int k=hudSplitLatest(j,data);
            drivers[j].best=k<0?0:driverWord(data[k]+8);continue;
        }
        int n=driverLatest(j,records);
        drivers[j].best=n>=0&&records[n][3]?driverWord(records[n]+12):0;
    }
    draft.best=drivers[driverIndex].best;
    if(draft.section>ACTIVE.sections)draft.section=0;
}
#include "../arcade/select.h"
#include "../program29/lobby.h"
static __attribute__((noinline)) int handleMenu(int hit){
    int delta=!!(hit&(RIGHT|DOWN))-!!(hit&(LEFT|UP));
    int accept=hit&(A|START);
#ifdef TOUR_CARD43
    if(notice43){
        if(hit&B){
            notice43=0;page=UI_ACTIONS;replacing=0;makeDraft();load19(driverIndex);
        }else if(accept&&notice43==1){
            notice43=0;
            if(replacing){commitDraft();mode19=STREET;page=UI_MODE;}
            else{accept43(driverIndex);page=UI_DATA;}
        }
        return 0;
    }
    if(codePage43){
        if(hit&(B|A|START))codePage43=0;
        return 0;
    }
    if(page==UI_DATA&&recordPage37&&(hit&L)){codePage43=1;return 0;}
#endif
    if(page==UI_DATA&&prefPanel34){menuPref34(hit,driverIndex);return 0;}
    if(page==UI_DATA&&panel27){
        unsigned before=cleared19;
        loopKeys27(hit,driverIndex);
        if(before!=cleared19)phase28=cleared19?CARD28:ROLLED28;
        return 0;
    }
    if(page==UI_DATA&&(recordPage37||hit==LEFT||hit==RIGHT)){
        recordKeys37(hit);return 0;
    }
    if(page==UI_NAME){nameKeys(hit);return 0;}
    // TA Course owns L/R for run type and rankings. Its route/weather
    // pages also cover forced-night races that skip the Time page.
    int songPage=page==UI_RIVAL||page==UI_TIME||
        (page==UI_COURSE&&(mode19==STREET||mode19==CHALLENGE))||
        (mode19==ATTACK&&(page==UI_ROUTE||page==UI_WEATHER));
    if(hit&B){
#ifdef ENABLE_PREFS34
        if(songPage)music.pick=(int)getPref34(GLOBAL_SONG34);
#endif
        if(page==UI_SAVE)menuTitle();
        else if(page==UI_RIVAL){page=UI_COURSE;selectCourse19();}
        else if(page==UI_COURSE){
            if(mode19==QUICK)mode19=STREET;
            page=UI_MODE;rainMode=0;switchRoute(courseId);
        }
        else{
            if(mode19!=ATTACK&&page==UI_WEATHER&&rainMode){rainMode=0;switchRoute(courseId);}
            menuBack();
        }
        return 0;
    }
    if(page>=UI_DATA && (hit&SELECT))draft.front^=1;
    // Browsing changes only the on-screen choice. The course controller
    // delivers the accepted A/START once the current page is confirmed.
    if(songPage){
        if(hit&(L|R))music.pick=cyclePick(music.pick,(hit&R)?1:-1,14);
#ifdef ENABLE_PREFS34
        if(accept)putPref34(GLOBAL_SONG34,music.pick);
#endif
    }
    switch(page){
    case UI_SAVE:
        driverIndex=cyclePick(driverIndex,delta,5);
        if(accept){
            options34=drivers[driverIndex].used?(u8)getPref34(driverIndex):0;
            makeDraft();load19(driverIndex);replacing=actionRow=0;phase28=CARD28;
#ifdef TOUR_CARD43
            accepted43=0;
#endif
            page=draft.used?UI_ACTIONS:UI_MAKE;
        }
        break;
    case UI_ACTIONS:
        actionRow=cyclePick(actionRow,delta,3);
        if(accept){
            makeDraft();replacing=actionRow==1;confirmErase=0;
#ifdef TOUR_CARD43
            if(!actionRow){
                if(!inspect43(driverIndex,draft.model,0))break;
                accept43(driverIndex);
            }
#endif
            page=actionRow==0?UI_DATA:replacing?UI_MAKE:UI_DELETE;
        }
        break;
    case UI_DELETE:
        if(delta)confirmErase^=1;
        if(accept){
            if(confirmErase){
                putPref34(driverIndex,0);options34=0;
#ifdef DUSK_HUD
                unsigned keepId=courseId;
                for(courseId=0;courseId<18;courseId++){
                    hudForgetSplits(driverIndex);
                    if(courseId<16){
                        rainMode=1;hudForgetSplits(driverIndex);rainMode=0;
                    }
                }
                courseId=keepId;
#endif
#ifdef TOUR_CARD43
                clearProfiles43(driverIndex);
#else
                ghost31Forget(driverIndex);
                clearDriver(driverIndex);
#endif
                erase19(driverIndex);actionRow=0;page=UI_SAVE;
            }
            else page=UI_ACTIONS;
        }
        break;
    case UI_DATA:
        if(hit&(UP|DOWN)){prefPanel34=1;prefRow34=0;prefDraft34=options34;hillDraft34=hills34;}
        else if((hit&R)&&loopEntry27()){panel27=1;choice27=0;}
        else if(hit&L)openTune22(1);
        else if(accept)page=UI_GEAR;
        break;
    case UI_MAKE:
        if(delta)moveMake20(delta);
        if(accept)page=UI_CAR;
        break;
    case UI_CAR:
        moveCar20(hit);
        if(accept)page=UI_GEAR;
        break;
    case UI_GEAR:
        if(hit&L){openTune22(2);break;}
        if(delta)draft.gearbox=draft.gearbox!=1; // Only an explicit change replaces legacy 2.
        if(accept){
            // Origin 4 returns to Car on cancel. Hold both writes until OK.
            if(draft.used&&needsPackage36()){openTune22(4);break;}
#ifdef TOUR_CARD43
            if(draft.used&&!inspect43(driverIndex,draft.model,0))break;
#endif
            if(draft.used){commitDraft();mode19=STREET;page=UI_MODE;}
            else if(tuneCount22(draft.model)==1){packagePick22=0;editCourse22=0;page=UI_NAME;}
            else openTune22(0);
        }
        break;
    case UI_TUNE:
        packagePick22=cyclePick(packagePick22,delta,tuneCount22(draft.model));
        if(delta)packagePage22=0;
        if(hit&(L|R))packagePage22=cyclePick(packagePage22,(hit&R)?1:-1,(tuneSteps22(draft.model,packagePick22)+2)/3);
        if(accept){
            if(draft.used){
                editCourse22=3;
#ifdef TOUR_CARD43
                if(!inspect43(driverIndex,draft.model,0))break;
#endif
                commitDraft();mode19=STREET;page=UI_MODE;
            }else page=UI_NAME;
        }
        break;
    case UI_MODE:
        if(hit&L)clockLevel19=cyclePick(clockLevel19,1,5);
        if(delta)mode19=cyclePick(mode19,delta,3);
        if(hit&R){mode19=QUICK;accept=1;}
        if(accept){
            if(mode19==CHALLENGE && !buntaOK())break;
            timedMode=mode19==ATTACK?LIMIT_DRIVE:DUEL;
            draft.section=0;slot19=0;selectCourse19();page=UI_COURSE;
        }
        break;
    case UI_COURSE:
        if(mode19==STREET || mode19==CHALLENGE){
            if(delta){
                slot19=cyclePick(slot19,delta,mode19==STREET?9:8);
                selectCourse19();
            }
            if(accept){
                if(mode19==CHALLENGE)return startRace19();
                pick19=initialPick28(courseOrder19[slot19],cleared19,openMask27(),phase28);
                page=UI_RIVAL;selectRival19();
            }
            break;
        }
        if(hit&R){browseRankings();break;}
        if((hit&L)&&mode19==ATTACK){timedMode^=1;draft.section=0;}
        if(hit&(LEFT|RIGHT)){
            slot19=cyclePick(slot19,hit&RIGHT?1:-1,9);
            selectCourse19();
        }
        if(BATTLE && (hit&(UP|DOWN)))level18=cyclePick(level18,delta,3);
        if(!timedMode && (hit&(UP|DOWN)))draft.section=cyclePick(draft.section,delta,ACTIVE.sections+1);
        if(accept){
            if(mode19==ATTACK){
                // Native resets TA on Course confirmation. Night shares the same record bank.
                draft.night=courseId/2==4||courseId>=16;
                if(rainMode||(courseId&1)){rainMode=0;switchRoute(courseId&~1u);}
            }
            page=UI_ROUTE;
        }
        break;
    case UI_RIVAL:
        if(delta){
            pick19=cyclePick(pick19,delta,legendChoices(courseOrder19[slot19],openMask27()));
            selectRival19();
        }
        if(accept)return startRace19();
        break;
    case UI_ROUTE:
        if(delta)switchRoute(courseId^1);
        if(accept){
            if(mode19==ATTACK&&courseId>=16){draft.night=1;return startRace19();}
            page=UI_WEATHER;
        }
        break;
    case UI_WEATHER:
        if(delta && courseId<16){rainMode^=1;switchRoute(courseId);}
        if(accept){
            if(mode19==ATTACK&&courseId/2==4){draft.night=1;return startRace19();}
            page=UI_TIME;
        }
        break;
    case UI_TIME:
        if(delta)draft.night^=1;
        if(accept)return startRace19();
        break;
    }
    return 0;
}
#include "../visit43/owner.h"
static void openDriverMenu(void){
    int checked84=0;
    if(allow53==2)allow53=0;
    if(!reserved84){
        leave83(0);
        found84=muted84=solo84=intrusion84=0;
        wait84=retry84=0;
        choice84=rematch32?vs29.mode:6|DAYLIGHT29|SPEEDUP29|BODY29;
    }
    recordPage37=recordRow37=0;
    prefPanel34=0;options34=0;music.pick=(int)getPref34(GLOBAL_SONG34);
    hills34=(u8)getPref34(GLOBAL_HILLS34);
    rainMode=0;setBitmap();soundInit();
#ifdef TOUR_RED72
    if(dirty72)sync72(0);
#endif
    {unsigned id=courseId;courseId=0;loadDrivers();switchRoute(id);}
    page=UI_SAVE;actionRow=0;
#ifdef DUSK_TA
    loadRankings();
    int direct=0;
    if(taContinue){
        int action=taContinue;taContinue=0;
        options34=drivers[driverIndex].used?(u8)getPref34(driverIndex):0;
        makeDraft();load19(driverIndex);
        if(action==COURSE_SELECT23||action==COURSE_LOAD23){
            if(rival.win>0)phase28=WON28;
            int track=courseId/2;
            slot19=0;
            while(slot19<8&&courseOrder19[slot19]!=track)++slot19;
            selectCourse19();
            if(action==COURSE_LOAD23){
                pick19=enemy19==30?5:enemy19-legendFirst[track];
                selectRival19();draft.section=0;direct=startRace19();
            }else page=UI_COURSE;
        }else nextCourse19();
    }else if(rematch32&&drivers[driverIndex].used){
        // No solo result processing, profile commit or automatic rematch.
        options34=(u8)getPref34(driverIndex);
        makeDraft();load19(driverIndex);
        page=UI_MODE;
#ifdef DUSK_AUDIO
        menuAudio(M_SELECT);
#endif
        direct=lobby29();
    }else{
        rematch32=0;
        allow53=0;if(started)menuTitle();
    }
#else
    allow53=0;if(started)menuTitle();
#endif
    started=1;
    CourseConfirm course43={.phase=CC_DONE};
    int bypass43=0;
    int redraw=1,heldFrames=0;u16 accepted=0;
    for(;;){
#ifdef TOUR_RED72
        if(dirty72)sync72(0);
#endif
#ifdef DUSK_TA
        if(direct)break;
#endif
        if(redraw){
#ifdef DUSK_AUDIO
            menuAudio(page<UI_MODE?M_TYPE:M_SELECT);
#endif
            if(page!=UI_MODE&&wireless83)leave83(0);
            menuPaint();
#ifdef DUSK_AUDIO
            audioPump(1);
#endif
            blank();dma(screen,VR(0),sizeof(screen));DISPLAY=0x0403;
            report[0]=0;report[1]=MENU;report[2]=page;report[4]=driverIndex;
            report[5]=profilesUsed();report[6]=actionRow;report[7]=confirmErase;
            report[8]=draft.paint;report[9]=draft.gearbox;report[10]=draft.section;
            report[11]=draft.night;report[12]=draft.front;report[13]=typing;
            report[59]=courseId;report[60]=ROAD_END;report[14]=editLen;report[15]=drivers[driverIndex].best;
#ifdef DUSK_TA
            report[16]=rankCount?rankings[0].frames:0;report[17]=rankCount;
#endif
            report[27]=draft.front<<1;
            report[28]=draft.model;report[29]=makerOf20[draft.model];report[30]=carsInfo20[draft.model].colors;
            report[40]=prefPanel34;report[41]=prefRow34;report[42]=prefDraft34;
            report[43]=options34;report[44]=music.pick;
            if(page==UI_DATA){report[45]=recordPage37;report[46]=recordRow37;}
#ifdef TOUR_CARD43
            report[47]=uses43;report[48]=notice43;report[49]=codePage43;
#endif
            report[35]=tuning22.level;report[32]=page==UI_TUNE?packagePick22:tuning22.package;
            report[33]=tuning22.step;report[34]=tuning22.flags;
            report[19]=mode19;report[20]=enemy19;report[21]=points19;
            report[36]=loop27;report[37]=panel27;report[38]=choice27;report[39]=archive27;
            report[22]=rainMode;report[23]=level19;report[24]=cleared19;report[25]=timedMode;report[26]=clockLevel19;
            redraw=0;
        }else{
            blank();
        }
#ifdef DUSK_TA
        taSeed++;
        accepted=TICK;// latest input frame, including the time spent in its menu DMA
        accepted-=(u16)(((LINE+68)%228)*1232u/64u);
#endif
        int k=(~REG(0x130))&1023;
        int hit=k&~prev;
        if((k&240) && k==prev && page==UI_NAME){
            if(++heldFrames>=19){hit|=k&240;heldFrames=14;}
        }else heldFrames=0;
        int last43=prev;
        prev=k;report[3]=k;
        report[57]=0; // Reserved setup countdown field.
        if(page>=UI_COURSE&&mode19<=CHALLENGE){
            if(course43.phase==CC_DONE||cc_ready(&course43))bypass43=hit&START;
            if(courseTick43(&course43,k,last43,&redraw)){
                // START accepted on the initiating tick retains its GBA
                // dialog shortcut. Held keys during the lock do not add one.
                prev=(prev&~START)|bypass43;
                break;
            }
            continue;
        }
        report[58]=0;
        if(page==UI_MODE&&!allow53&&!wireless83&&!muted84&&!retry84&&(!checked84||found84)){
            detect84();checked84=1;
            if(found84)redraw=1;
        }
        // Never require a search, a host pick or a join button.
        int connected84=page==UI_MODE&&!hit&&found84?seek84():0;
        if(connected84<0)redraw=1;
        if(page==UI_MODE && ((hit&SELECT)||connected84>0)){
            if(lobby29())break;
            redraw=1;continue;
        }
        if(!hit)continue;
        soundChime((hit&B)?1780:(hit&(A|START))?1936:1870,3);
        if(handleMenu(hit))break;
        redraw=1;
    }
#ifdef DUSK_TA
#ifdef DUSK_HUD
#ifdef TOUR_RED72
    if(dirty72 && !vs29.active)sync72(0);
#endif
    drivingModel20=draft.model;
    selectEngine22(tuneSoundLevel22(&tuning22),tuneOverride22(&tuning22,drivingModel20),tuning22.package);
    gripEnemy21(mode19==STREET?enemy19:mode19==CHALLENGE?31:0);
    v3Begin(driverIndex,draft.name,rankCount?rankings[0].frames:0,draft.best,modelBest20(drivingModel20));
#endif
#ifdef TOUR_CARD43
    restoreGhost43();
#endif
    presentRace(accepted,vs29.active||direct);
    if(!vs29.active&&found84&&!muted84&&!allow53){
        detect84();
        if(found84)allow53=2;
    }
#endif
    DISPLAY=0;
}
static void profileAfterStep(int prior){
    if((prior==RUN&&state!=PAUSE)||(prior==COUNT&&state==RUN&&car.frames))played++;
    int resultEdge=state==RESULT&&(prior==RUN||
        (prior==PAUSE&&retire27==RETIRE_BRAKE27&&mode19==STREET));
    if(resultEdge){
        int full43=!BATTLE&&!stage;
        beginResults26(full43,!timeUp,timedMode==LIMIT_DRIVE,full43?currentGate28(3):0);
        if(full43&&!timeUp&&car.frames>=3000&&car.frames<357900){
            newBest=!!(records26.flags&4);
            best=newBest?car.frames:(int)drivers[driverIndex].best;
        }
        settle19();
    }
    if(resultEdge||state==MENU||(prior==PAUSE&&state==COUNT)){
        Driver *d=&drivers[driverIndex];
        d->ticks=(~0u-d->ticks<played)?~0u:d->ticks+played;
        played=0;d->best=best;d->front=frontView;d->gearbox=manual?1:plusMode?2:0;
        storeShared(driverIndex);
#ifdef DUSK_TA
        if(resultEdge)taPlace=0;
#endif
    }
#ifdef DUSK_TA
    // The driver is committed on GOAL. Keep the heavier SRAM writes on
    // separate display ticks, before either finish presentation can exit.
    if(prior==RESULT && state==RESULT && tick<=3 && !BATTLE && !stage && !timeUp){
        if(tick==1)taPlace=addRanking43(&drivers[driverIndex],car.frames,crossing28.lag[3]);
#ifdef DUSK_HUD
        else if(tick==2 && newBest)writeSplits28(driverIndex,car.frames,car.gate,&crossing28);
        else if(tick==3 && taPlace==1)writeSplits28(5,car.frames,car.gate,&crossing28);
#endif
    }
#endif
}
static void applyPaint(void){
    int paint=drivers[driverIndex].paint;
    volatile u16 *palette=(volatile u16*)0x05000200;
    for(int i=8;i<=15;i++)palette[i]=night?paintNight20(drivingModel20,paint,i):paint20(drivingModel20,paint,i);
}

static void ghostSetup31(int seconds){
    ghost31Begin(mode19==ATTACK&&timedMode==LIMIT_DRIVE&&!stage&&!BATTLE,
                 driverIndex,courseId,!!ROAD_WET,drivingModel20,draft.paint,
                 seconds+ACTIVE.limit[3]-ACTIVE.limit[0]);
}
