// Nonblocking MULTI discovery. The two roles are independent of cable port.
// Only the console clocking MULTI starts a word. Never wait for a peer in RUN.
// A matching pair must first see its counterpart, then both must echo the
// same course/weather word. No keys, save data or mutable positions cross here.
static int probe53,phase53,idle53,pending53;
static unsigned offer53;
static void release53(void){
    if(probe53)linkClose29();
    probe53=phase53=idle53=0;
}
static __attribute__((noinline)) int discover53(int guest){
    if(!probe53){
        linkOpen29();probe53=1;phase53=idle53=0;
        offer53=guest?0:linkOptions32(courseId|(night?0:DAYLIGHT29)|
                        (ROAD_WET?32:0)|SPEEDUP29|BODY29);
    }
    if(++idle53>12){phase53=0;idle53=0;}
    if(REG(0x128)&128)return 0;
    // A full idle video interval between master words ensures that an
    // asynchronous slave polling in the transfer window can read the latch.
    int received=REG(0x202)&128;
    if(received){
        unsigned a=REG(0x120),b=REG(0x122),flags=REG(0x128);
        REG(0x202)=128;
        int port=(flags>>2)&1;
        unsigned host=(port^guest)?b:a,join=(port^guest)?a:b;
        unsigned opts=host&511;
        int valid=(flags&252)==(port?28:8)&&REG(0x124)==65535&&REG(0x126)==65535
            &&((host&0xfe00)==0xa600||(host&0xfe00)==0xac00)
            &&(opts&31)<18&&(opts&384)==384&&opts==linkOptions32(opts)
            &&(guest||opts==offer53)&&(join==0x5347||join==(0x5800|opts));
        if(valid){
            idle53=0;
            if(phase53&&opts==offer53&&host==(0xac00|opts)&&join==(0x5800|opts))
                return 1;
            offer53=opts;phase53=1;
        }else phase53=0;
    }
    REG(0x12a)=guest?(phase53?0x5800|offer53:0x5347):((phase53?0xac00:0xa600)|offer53);
    if(!received&&(REG(0x128)&0xcc)==8)REG(0x128)=0x6083;
    return 0;
}
static int btn53(void){
    int k=~REG(0x130)&1023,hit=k&~prev;prev=k;return hit;
}
// Do not alter SRAM or the ordinary mode selection timers.
static void entry53(void){
    int accept=allow53,draw=1;
    for(int t=899;t>=0;t--){
        if(draw||t%60==59){
            vsBox29("LINK BATTLE","BATTLE ENTRY");
            centerText(120,29,"DURING SOLO PLAY",NORMAL,ICE);
            for(int j=0;j<2;j++){
                int on=accept==!j,y=43+26*j;
                fillBox(11,y,218,23,on?SEA:NAVY);fillBox(11,y,3,23,on?GOLD:SHADE);
                centerText(120,y+8,j?"REFUSE CHALLENGERS":"ACCEPT CHALLENGERS",HEAVY,on?GOLD:ICE);
            }
            centerText(120,102,"A CHALLENGE ENDS YOUR SOLO RUN",NORMAL,TEXT);
            centerText(120,117,"NO WIN OR LOSS WILL BE RECORDED",SMALL,MUTED);
            char sec[]="00";twoDigits(sec,t/60+1);rightText(228,129,sec,HEAVY,GOLD);
            keyPrompt(8,146,"D-PAD","SELECT",SEA);keyPrompt(96,146,"A","OK",RED);
            keyPrompt(161,146,"B","REFUSE",EDGE);
            vsFlush29(218);draw=0;
        }else blank();
        int hit=btn53();
        if(hit&B){accept=0;break;}
        if(hit&A)break;
        if(hit&(LEFT|RIGHT|UP|DOWN|START)){
            int choice=hit&START?!accept:!!(hit&(RIGHT|UP));
            if(choice!=accept){accept=choice;draw=1;soundChime(1870,3);}
        }
    }
    allow53=accept;
    soundChime(1936,3);
    fillBox(10,42,220,95,INK);
    fillBox(10,61,220,29,SEA);
    centerText(120,72,allow53?"ACCEPT CHALLENGERS":"REFUSE CHALLENGERS",HEAVY,GOLD);
    centerText(120,110,"RETURNING TO MODE SELECT",SMALL,ICE);
    fillBox(0,143,240,17,INK);
    vsFlush29(218);
    for(int i=0;i<31;i++){
        blank();btn53();
        if(i>=23){REG(0x50)=0xff;REG(0x54)=(i-22)*2;}
    }
    REG(0x50)=REG(0x54)=0;
}
#include "banner.h"
// Host keeps its last Mode 1 world and road transforms. During the interruption
// the HUD bank can hold the entire title. The other console is in Mode 3,
// so use three 64x32 OBJ at tile 512 and above, leaving its canvas intact.
static void palette53(int host,int frame53){
    volatile u16 *pal=(volatile u16*)(host?0x050001c0:0x05000200);
    int t=frame53-40,w=clamp(t<=7?t*32:(24-t)*16,0,255);
    for(int i=1;i<16;i++){
        unsigned a=bannerPal53[i],b=bannerFlash53[i];
        unsigned pair=(((a&0x7c1f)*(256-w)+(b&0x7c1f)*w)>>8)&0x7c1f;
        pal[i]=pair|((((a&992)*(256-w)+(b&992)*w)>>8)&992);
    }
}
// A cable break during Notice cancels it. Both ends latch the same final
// pair while black before discarding a live solo race. Keep the previous
// simulation, CPU-side HUD map and music position untouched until then.
static int pulse53(int host,int f){
    if(++idle53>=12)return -1;
    if(REG(0x128)&128)return 0;
    unsigned value=offer53|(host?512:0);
    // A full idle video interval between master words ensures that an
    // asynchronous slave polling in the transfer window can read the latch.
    int received=REG(0x202)&128;
    if(received){
        unsigned a=REG(0x120),b=REG(0x122),flags=REG(0x128);
        REG(0x202)=128;
        int port=(flags>>2)&1;
        unsigned local=port?b:a,other=port?a:b;
        if((flags&252)==(port?28:8)&&REG(0x124)==65535&&REG(0x126)==65535&&
            (local&0xfbff)==(0xe000|value)&&(other&0xfbff)==(0xe000|(value^512))){
            idle53=0;
            if((local&other)&1024)return 1;
        }
    }
    REG(0x12a)=0xe000|value|(f>=201?1024:0);
    if(!received&&(REG(0x128)&0xcc)==8)REG(0x128)=0x6083;
    return 0;
}
static __attribute__((noinline)) int notice53(int host){
    music.paused=1;startChime53();
    idle53=0;
    int result=0;
    if(!host){
        fillBox(0,20,240,140,INK);
        centerText(120,32,"SOLO DRIVER FOUND",HEAVY,GOLD);
        centerText(120,108,tour[offer53&31].caption,HEAVY,TEXT);
        centerText(120,124,climate29(offer53),NORMAL,ICE);
    }
    volatile u16 *layer=VR(0xf800);
    for(int f=0;f<225;f++){
        videoBlank();stopRaster();
        if(f==0){
            if(host){
                dma(bannerTiles53,VR(0xd020),sizeof(bannerTiles53));
                for(int i=0;i<640;i++)layer[i]=128;
            }else{
                dma(screen,VR(0),sizeof(screen));
                volatile Obj *p=(volatile Obj*)0x07000000;
                for(int i=0;i<128;i++)p[i].a=512;
                for(int i=0;i<3;i++)for(int y=0;y<4;y++)
                    dma(bannerTiles53+(24*y+i*8)*8,VR(0x14000+i*1024+y*256),256);
            }
        }
        int x=24+(f<40?bannerX53[f]:0);
        palette53(host,f);
        if(host){
            if(f<=40){
                int off=(-x)&7,col=(x+off)>>3;
                REG(16)=off;
                for(int y=0;y<4;y++)for(int c=0;c<32;c++){
                    int u=c-col;
                    layer[(y+7)*32+c]=(unsigned)u<24?(129+24*y+u)|0xe000:128;
                }

            }
            raster53();
            // Keep window masks from suppressing the fade on night courses.
            stopLightIRQ();
            DISPLAY=0x1741;
        }else{
            volatile Obj *p=(volatile Obj*)0x07000000;
            for(int i=0;i<3;i++){
                int px=x+64*i;
                p[i].a=px<=-64||px>=240?512:0x4000|56;
                p[i].b=0xc000|(px&511);p[i].c=512+32*i;
            }
            DISPLAY=0x1443;
        }
        REG(0x50)=host?0xfe:0xef; // dim scenery behind the message
        REG(0x54)=clamp(f>>2,0,4);
        if(f>=182){REG(0x50)=0xff;REG(0x54)=clamp(4+(f-181)*12/15,4,16);}
        report[0]=f;report[1]=MENU;report[2]=219;report[36]=offer53;
        report[37]=host;report[55]=music.underruns;
        int pressed=btn53();
        if(wireless83){
            // A disconnected challenger must not reach the proposal.
            if((pressed&B)||!idle83()||silent83>=60)result=-1;
            else result=f>=201&&silent83<=4;
        }
        else result=pulse53(host,f);
        audioPump(host?(wireless83?3:2):1);
        if(result)break;
    }
    videoBlank();stopRaster();DISPLAY=0;REG(16)=0;
    release53();chimeLeft53=0;music.paused=0;
    if(wireless83&&result!=1&&host)decline84();
    if(result!=1&&host){
        REG(0x50)=REG(0x54)=0;meter.valid=0;shownSignal=-1;
        v3Upload();if(nextSignal!=26)uploadSignal();
        dma(map,VR(0xf800),1280);raster53();DISPLAY=night?NIGHT_DISPLAY:0x1741;
        state=RUN;data();return 0;
    }
    setBitmap();
    if(wireless83){music.paused=host;return result==1;}
    music.effect=-1;menuAudio(M_SELECT);
    if(result!=1)return 0;
    allow53=0;vs29.mode=offer53;return 1;
}
static int challenge53(void){
    vsBox29("LINK BATTLE","CHALLENGER");
    centerText(120,29,"SEARCHING FOR A SOLO DRIVER",NORMAL,ICE);
    fillBox(10,101,220,32,NAVY);
    centerText(120,108,"THE OTHER DRIVER MUST ACCEPT",NORMAL,TEXT);
    centerText(120,120,"CHALLENGERS AND BE RACING",NORMAL,TEXT);
    keyPrompt(93,146,"B","CANCEL",EDGE);vsFlush29(217);
    for(int i=0;i<3600;i++){
        blank();
        if(discover53(1))return notice53(0);
        if(btn53()&B)break;
    }
    release53();return 0;
}
static int listen84(void);
static int listen53(void){
    if(allow53==2){
        int changed=listen84();
        if(!found84||muted84)allow53=0;
        return changed;
    }
    if(state!=RUN||vs29.active||!allow53){release53();return 0;}
    if(!discover53(0))return 0;
    if(!notice53(1))return 1;
    // Like returnToCourseSelection(true): discard the unfinished event.
    // Do not pass through RESULT, retire, profile settlement or a rank update.
    pending53=rematch32=1;taContinue=0;played=0;
    state=MENU;mode19=STREET;timedMode=FREE_DRIVE;tick=0;return 0;
}

// Keep both consoles accepting keys only once the proposal is visible.
static int promote53(unsigned opts){
    int r=exchange29(opts);
    if(r==1){
        REG(0x50)=0xff;REG(0x54)=16;
        proposal29();
        for(int f=1;f<=15;f++){blank();btn53();REG(0x54)=16-f;}
        REG(0x50)=REG(0x54)=0;
    }
    return r==-2?0:r;
}
