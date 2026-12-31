// BG0 4bpp. Tile 128 is transparent. During a race the dial borrows the
// 64 pause-font tiles. Signals keep 193..256. Beam data begins at tile 423.
#include "../precision28/storage28.h"
static Stamp28 crossing28,comparison28[2];
static unsigned sectionStart28;
static unsigned currentGate28(int index){
    unsigned frame=index==3?(unsigned)car.frames:(unsigned)car.gate[index];
    return precise28(frame,crossing28.lag[index]);
}
static inline unsigned wholeMs28(unsigned frame){
    return (unsigned)(((unsigned long long)frame*4389000u+131072u)>>18);
}
#include "../meters21/dial.h"
enum { V3_LEFT=257,V3_RIGHT=320,V3_MAP=383 };
typedef struct {
    u16 palette[16],glyph[3][64][5];
    u32 left[42*8],right[63*8];
    u16 seconds[100][21];
    u16 tach[4*129][48],speed[256][10],gear[18][6];
    u32 extension[28*8];
} RaceTileBank;
extern const RaceTileBank v3Tiles;
extern const u32 hudDict[][8];
#include "../build/nav28/options.h"
#ifdef P28_NAV
#include "../nav28/nav.h"
#else
extern const u8 navDict[][16];
#endif
#ifdef ROAD43
// loadWorld finishes OBJ tile DMA before the first render(). In RESULT
// the record page can borrow this again. v3Init clears meter.valid.
#define dialSeconds ((u32*)(objectImage+0))
#define dialTach ((u32*)(objectImage+672))
#define dialSpeed ((u32*)(objectImage+2208))
#define dialGear ((u32*)(objectImage+2528))
_Static_assert(sizeof(objectImage)>=2720,"gauge staging");
#else
static u32 dialSeconds[21*8] __attribute__((section(".scratch")));
static u32 dialTach[48*8] __attribute__((section(".scratch")));
static u32 dialSpeed[10*8] __attribute__((section(".scratch")));
static u32 dialGear[6*8] __attribute__((section(".scratch")));
#endif
static __attribute__((noinline)) void dialDecode(u32 *out,const u16 *ids,int count){
    while(count--){
        const u32 *p=hudDict[*ids++];
        __asm__ volatile("ldmia %1,{r3-r10}\n stmia %0!,{r3-r10}" : "+r"(out) : "r"(p) : "r3","r4","r5","r6","r7","r8","r9","r10","memory");
    }
}
// The 48-tile face is already in dialTach whenever meter.valid==1.
// Keep the same upload and re-expand only changed dictionary entries.
static FAST void dialNeedle35(u32 *out,const u16 *ids,const u16 *before){
    for(unsigned i=0;i<48;i++,out+=8){
        unsigned id=ids[i];
        if(id==before[i])continue;
        const u32 *p=hudDict[id];
        __asm__ volatile("ldmia %1,{r3-r10}\n stmia %0,{r3-r10}" : : "r"(out),"r"(p) : "r3","r4","r5","r6","r7","r8","r9","r10","memory");
    }
}
_Static_assert(sizeof(RaceTileBank)==65280,"Run pack_hud before linking");
_Static_assert(V3_MAP+25<=128+HSIZE/32 && FREE==193 && PLATE==129,"BG0 collision");
static u16 leftTimes[42*16] __attribute__((aligned(4)));
static u16 rightTimes[63*16] __attribute__((aligned(4)));
static struct {
    unsigned targets[2][3];
    int available[2],second,rpm,speed,gear,valid,changed,split;
    int oldSecond,oldRpm,oldSpeed,oldGear;
} meter;
static FAST __attribute__((minsize)) void v3Char(u16 *buffer,int x,int y,int ch,int color){
    const u16 *p=v3Tiles.glyph[color][ch-32];
    // Each row is a 16-bit unit. Columns and digit cells are four pixels wide.
    int pos=((y>>3)*7+(x>>3))*16+(y&7)*2+((x>>2)&1);
    for(int j=0;j<5;j++){
        buffer[pos]=p[j];
        pos+=((y+j)&7)==7?98:2;
    }
}
// Runs about once a second, so it does not need IWRAM.
static __attribute__((noinline)) void v3Time(u16 *buffer,int x,int y,unsigned ms,int available){
    unsigned min=ms/60000,sec=ms/1000%60;
    const int color=0;
    if(min>99){min=99;sec=59;ms=999;}
    char row[9]={' ','-','\'','-','-','"','-','-','-'};
    if(available){
        if(min>=10)row[0]=(char)('0'+min/10);
        row[1]=(char)('0'+min%10);
        row[3]=(char)('0'+sec/10);row[4]=(char)('0'+sec%10);
        row[6]=(char)('0'+ms/100%10);row[7]=(char)('0'+ms/10%10);row[8]=(char)('0'+ms%10);
    }
    for(int i=0;i<9;i++)v3Char(buffer,x+4*i,y,row[i],color);
}
// Within one second, only the final three four-pixel cells change.
// x=36..47 fits tile columns 4 and 5. The five scanlines of the current
// section can cross one tile boundary; the TOTAL row always fits one.
static struct { unsigned total,part; int y,millis; } clock33;
static inline void millis33(int y,unsigned ms){
    v3Char(leftTimes,36,y,'0'+ms/100%10,0);
    v3Char(leftTimes,40,y,'0'+ms/10%10,0);
    v3Char(leftTimes,44,y,'0'+ms%10,0);
}
static void updateClock33(unsigned total,unsigned part,int y){
    clock33.millis=meter.valid==1 && !meter.changed && y==clock33.y &&
        total<6000000u && part<6000000u &&
        total/1000==clock33.total/1000 && part/1000==clock33.part/1000;
    if(clock33.millis){
        if(total!=clock33.total)millis33(9,total);
        if(part!=clock33.part)millis33(y,part);
    }else{
        v3Time(leftTimes,12,9,total,1);
        v3Time(leftTimes,12,y,part,1);
    }
    clock33.total=total;
    clock33.part=part;
    clock33.y=y;
}
// Called with the raster DMA stopped, just like the full panel transfer.
static __attribute__((noinline)) void uploadClock33(int reload){
    unsigned start=0xc000+(V3_LEFT+21)*32;
    if(reload || !clock33.millis){
        dma(leftTimes,VR(start),sizeof(leftTimes));
        return;
    }
    int tile=(clock33.y>>3)*7+4;
    dma(leftTimes+11*16,VR(start+11*32),64);
    dma(leftTimes+tile*16,VR(start+tile*32),64);
    if((clock33.y&7)>3)
        dma(leftTimes+(tile+7)*16,VR(start+(tile+7)*32),64);
}
static void battleLabel(int x,int y,const char *text,int ink){
    for(;*text;x+=4)v3Char(rightTimes,x,y,*text++,ink);
}
static __attribute__((noinline)) void battlePanel(void){
    int gap=clamp((mag(car.s-rival.s)+2048)>>12,0,9999);
    int ahead=car.s>=rival.s,km=rival.v>>8;
    if(mode19!=QUICK){
        int seconds=clamp(gateClock.shown/6000,0,999);
        if(vs29.active&&vs29.clocks[vs29.local].expired){
            if(rival.clockShown!=-2){
                battleLabel(12,17,"TIME UP ",1);
                rival.clockShown=-2;meter.changed=1;
            }
        }else if(seconds!=rival.clockShown){
            rival.clockShown=seconds;
            char timer[]="TIME 000";
            for(int i=7;i>=5;i--){timer[i]='0'+seconds%10;seconds/=10;}
            if(timer[5]=='0')timer[5]=' ';
            battleLabel(12,17,timer,rival.clockShown<=10?1:0);
            meter.changed=1;
        }
    }
    int signedGap=ahead?gap:-(gap+1);
    if(rival.gapShown!=signedGap||rival.speedShown!=km){
        rival.gapShown=signedGap;rival.speedShown=km;
        char d[]="0000 M";
        for(int i=3;i>=0;i--){d[i]='0'+gap%10;gap/=10;}
        for(int i=0;i<3&&d[i]=='0';i++)d[i]=' ';
        char v[]="000";
        for(int i=2;i>=0;i--){v[i]='0'+km%10;km/=10;}
        if(v[0]=='0'){v[0]=' ';if(v[1]=='0')v[1]=' ';}
        battleLabel(4,6,ahead?" AHEAD":"BEHIND",ahead?2:1);
        battleLabel(28,6,d,0);
        battleLabel(12,40,v,0);
        meter.changed=1;
    }
}
#define TOUR_PRECISION43 1
#include "rankings.h"
static void v3Begin(int slot,const char *name,int course,int personal,int modelBest){
#ifdef ORIGINAL_CAMERA39
    setDriverPlate(name, v3Tiles.glyph[0]);
#endif
    meter.available[0]=readSplits28(5,course,meter.targets[0],comparison28);
    meter.available[1]=readSplits28(slot,personal,meter.targets[1],comparison28+1);
    dma(v3Tiles.right,rightTimes,sizeof(rightTimes));
    for(int i=0;i<3;i++){
        int target=i==2?personal:i==1?modelBest:course;
        unsigned q=i==2?FRAME43:rankQ43(i?drivingModel20:-1,target);
        int split=i==2&&meter.available[1]==2;
        unsigned t=split?precise28(target,comparison28[1].lag[3]):elapsed43(target,q);
        records26.prior[i]=t;
        v3Time(rightTimes,20,10+i*6,split||q!=FRAME43?t/6:wholeMs28(target),target&&!stage);
    }
    if(BATTLE){
        for(int i=0;i<7*6*16;i++)rightTimes[i]=0x1111;
        for(int i=7*2*16;i<7*3*16;i++)rightTimes[i]=0x7777;
        if(mode19==QUICK)battleLabel(16,17,"RIVAL",0);
        battleLabel(4,29,hudName(),2);
        battleLabel(28,40,"KM/H",0);
    }
    for(int i=0;i<5&&name[i];i++)v3Char(rightTimes,12+i*4,60,name[i],0);
    // Six 4-pixel cells remain beside a full 5-letter driver tag.
    if(drivingModel20){
        const char *s=carsInfo20[drivingModel20].code;
        char model[6];int n=0;
        for(;*s && n<6;s++)if(*s!=' ')model[n++]=*s;
        for(int i=0;i<6;i++)v3Char(rightTimes,32+4*i,60,i<6-n?' ':model[i-6+n],2);
    }
}
static void v3Reset(void){
    meter.valid=0;meter.split=-1;
    crossing28=(Stamp28){{0}};sectionStart28=0;
    // A pause retry can execute during HBlank raster activity.
    const u16 *src=(const u16*)v3Tiles.left;
    for(unsigned i=0;i<42*16;i++)leftTimes[i]=src[i];
}
static void v3SetSplits(int count){
    if(!BATTLE)for(int i=0;i<2;i++){
        int known=count>0&&meter.available[i]&&meter.targets[i][count-1];
#if TOUR26_ARCADE_FINISH
        // The supplied Native owner publishes TOTAL only for imported tracks.
        if(timedMode==LIMIT_DRIVE&&!i)known=0;
#endif
        char digits[10]={' ','-',39,'-','-',34,'-','-','-',0};
        int ink=0;
        // Never give an artificial head start against an old frame-only record.
        if(known&&meter.available[i]==2)
            ink=differenceTicks28(digits,currentGate28(count-1),
                precise28(meter.targets[i][count-1],comparison28[i].lag[count-1]));
        else if(known)ink=difference26(digits,car.gate[count-1],meter.targets[i][count-1]);
        else digits[2]=digits[5]=' ';
        for(int k=0;k<9;k++)v3Char(rightTimes,20+4*k,38+i*6,digits[k],ink);
    }
    sectionStart28=0;
    for(int i=0;i<count;i++){
        unsigned stop=currentGate28(i);
        unsigned ms=BATTLE?wholeMs28(car.gate[i]-(i?car.gate[i-1]:0)):(stop-sectionStart28)/6u;
        v3Time(leftTimes,12,24+6*i,ms,1);
        sectionStart28=stop;
    }
    meter.split=count;meter.changed=1;
}
static void v3Block(int x,int y,int w,int h,int base){
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)map[32*(y+j)+x+i]=WHITE|(base+j*w+i);
}
#if defined(DUSK_LAYOUT) || defined(SUMMIT_TILES)
static int dialBudget;
static void v3Instruments(int count){
#else
static void v3Draw(void){
    int count=stage?0:sector;
#endif
    // A timed-out driver's pose keeps advancing while the peer races.
    // Use the stopped rules clock only for that driver's time fields.
    unsigned shownFrames=(unsigned)car.frames;
    if(vs29.active&&vs29.clocks[vs29.local].expired){
        shownFrames=vs29.clocks[vs29.local].elapsed/100u;
        while(count>0&&(unsigned)car.gate[count-1]>shownFrames)--count;
    }
    if(meter.split!=count)v3SetSplits(count);
    unsigned totalMs,partMs;
    if(!BATTLE&&!stage){
        // Original HUD divides the sampled 1/6000 clock by six after
        // subtracting the cumulative checkpoint. Reuse the same reading.
        unsigned now=clock28(shownFrames);
        totalMs=now/6u;
        partMs=count?(now-sectionStart28)/6u:totalMs;
    }else{
        totalMs=wholeMs28(shownFrames);
        partMs=count?wholeMs28(shownFrames-car.gate[count-1]):totalMs;
    }
    updateClock33(totalMs,partMs,24+6*(stage?stage-1:count));
    meter.second=BATTLE?(car.s<rival.s):clamp(gateClock.shown/6000,0,99);
    if(BATTLE)battlePanel();
    meter.speed=clamp(car.v>>8,0,255);
    // High-rev 4A-GE uses the 12000 RPM face. Face table 30 shares this scale.
    meter.rpm=dialIndex21(tuneOverride22(&tuning22,drivingModel20)?30:drivingModel20,car.rpm);
    meter.gear=gearIndex21(manual,0,car.gear); // Saved AT+ uses the AT tile.
    // The old hysteresis thresholds were measured for contiguous maps
    // and ROM DMA. EWRAM costs 2 extra cycles/word (8 words per tile),
    // plus about 5 ticks to walk the 25 map indices. Preserve raw telemetry.
    int tiles=(meter.speed!=meter.oldSpeed?10:0)+(meter.rpm!=meter.oldRpm?48:0)
             +(meter.gear!=meter.oldGear?6:0)+(meter.second!=meter.oldSecond?21:0);
    int navPage34=options34&OPT_CUP34?cup34.page:car.s>>16;
    dialBudget=((tiles+2)>>2)+(!(options34&OPT_HIDE34)&&navPage34!=navId?5:0);
    if(meter.valid!=1||meter.speed!=meter.oldSpeed)dialDecode(dialSpeed,v3Tiles.speed[meter.speed],10);
    if(meter.valid!=1||meter.gear!=meter.oldGear)dialDecode(dialGear,v3Tiles.gear[meter.gear],6);
    if(meter.valid!=1)dialDecode(dialTach,v3Tiles.tach[meter.rpm],48);
    else if(meter.rpm!=meter.oldRpm)dialNeedle35(dialTach,v3Tiles.tach[meter.rpm],v3Tiles.tach[meter.oldRpm]);
    if(!BATTLE&&(meter.valid!=1||meter.second!=meter.oldSecond))dialDecode(dialSeconds,v3Tiles.seconds[meter.second],21);
#if defined(DUSK_LAYOUT) || defined(SUMMIT_TILES)
}
static void v3Draw(void){
    int count=stage?0:sector;
    v3Instruments(count);
#endif
    v3Block(22,12,8,6,PLATE);
    v3Block(22,18,5,2,PLATE+48);
    v3Block(27,18,3,2,PLATE+58);
    if(!(options34&OPT_HIDE34))v3Block(0,15,5,5,V3_MAP);
    // Ease the timing groups in from the two edges on the first countdown.
    int shift=state==COUNT&&tick<16?clamp((16-tick)*(16-tick)/13,0,7):0;
    for(int j=0;j<9;j++)for(int i=0;i<7-shift;i++){
        if(!(options34&OPT_SIMPLE34)||j<5)map[32*j+i]=WHITE|(V3_LEFT+7*j+i+shift);
        if(j<7||state!=COUNT||tick>40)map[32*j+23+i+shift]=WHITE|(V3_RIGHT+7*j+i);
    }
    if(state==RUN&&gateClock.life){
        nextSignal=26;
        v3Block(8,6,14,2,FREE);
    }
}
static void v3Upload(void){
    // Called only after stopRaster(). No DMA3 HUD transfers in visible time.
    dialTicks=0;
    if(state==RESULT)return;
    if(state==PAUSE||(debug&&state==RUN)){
        if(meter.valid!=2){
            dma(letters+32,VR(0xd020),64*32);
            dma(letters+(NUMS-128)*32,VR(0xc000+NUMS*32),(NAV-NUMS)*32);
            dma((night?moonColors:gameColors)+448,(void*)0x050001c0,32);
            meter.valid=2;
        }
        return;
    }
    int reload=meter.valid!=1;
    // Reload transfers all 85 tiles and the map, even for unchanged dial values.
    dialTicks=reload?((21+48+10+6+2)>>2)+5:dialBudget;
    if(reload){
        dma(v3Tiles.palette,(void*)0x050001c0,32);
        if(night)*(volatile u16*)0x050001c8=8|(11<<5)|(10<<10);
        navId=-1;
    }
    if(reload||meter.oldSecond!=meter.second)
        dma(BATTLE?podium[meter.second]:dialSeconds,VR(0xc000+V3_LEFT*32),21*32);
    if(reload||meter.changed)
        dma(rightTimes,VR(0xc000+V3_RIGHT*32),sizeof(rightTimes));
    uploadClock33(reload);
    if(reload||meter.rpm!=meter.oldRpm)
        dma(dialTach,VR(0xd020),48*32);
    if(reload||meter.speed!=meter.oldSpeed)
        dma(dialSpeed,VR(0xd020+48*32),10*32);
    if(reload||meter.gear!=meter.oldGear)
        dma(dialGear,VR(0xd020+58*32),6*32);
    int index=car.s>>16;
#ifdef CUP_ART34
    if(options34&OPT_CUP34){
        int page=cup34.page;
        if(page!=navId)uploadCup34((volatile u32*)VR(0xc000+V3_MAP*32),page);
        navId=page;
    }else
#endif
    if(!(options34&OPT_NAV34)&&index!=navId){
#ifdef P28_NAV
        uploadNav28((volatile u32*)VR(0xc000+V3_MAP*32),(const u16*)nav,index);
#else
        static const u16 colors[]={0x11,0x14,0x13,0x1f,0x41,0x44,0x43,0x4f,0x31,0x34,0x33,0x3f,0xf1,0xf4,0xf3,0xff};
        volatile u16 *dst=VR(0xc000+V3_MAP*32);
        const u16 *ids=(const u16*)nav+index*25;
        for(int i=0;i<25;i++){
            const u8 *src=navDict[ids[i]];
            for(int j=0;j<16;j++){
                unsigned a=src[j];*dst++=colors[a&15]|(colors[a>>4]<<8);
            }
        }
#endif
        navId=index;
    }
    if(nextSignal==26&&shownSignal!=26){
        dma(v3Tiles.extension,VR(0xc000+FREE*32),28*32);shownSignal=26;
    }
    meter.valid=1;meter.changed=0;meter.oldSecond=meter.second;
    meter.oldRpm=meter.rpm;meter.oldSpeed=meter.speed;meter.oldGear=meter.gear;
}
