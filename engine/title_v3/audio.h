// GBA Direct Sound B. Timer 0 clocks 264 samples per frame, timer 1
// counts consumed samples. Timers 2/3 and the VBlank raster path stay independent.
typedef signed char pcm8;
typedef struct { unsigned offset, length, param; } Clip;
#include "../build/title_v3/audio/bank.h"

enum { AUDIO_N=264, UNIT=16384, PCM_WRAP=16384, MIRROR=4096 };
static pcm8 streamRing[PCM_WRAP+MIRROR] __attribute__((aligned(4)));
static struct {
    int enabled,score,paused,pick,previous,track;
    unsigned packet,looped,write,clock,wrap,underruns;
    int effect,fxPos,engine,skid,impact;
    unsigned enginePos,skidPos,rate;
} music;
#include "../audio21/driver.h"
#include "../cues24/data.h"
#ifdef TOUR22
#include "../boost23/driver.h"
#include "../cues24/driver.h"
#ifdef GUTTER35_SIDE_H
#include "../contact36/contact.h"
#endif
#endif

// Keep DMA2 paired with FIFO B on cores that bind DMA requests by channel.
// DMA1 is reserved for the scanline renderer.
static void directDma(unsigned start){
    volatile u32 *d=(volatile u32*)0x040000c8;
    REG(0xd2)=0;
    d[0]=(u32)(streamRing+start);d[1]=0x040000a4;d[2]=0xb6400004;
}
static void soundInit(void){
    if(music.enabled)return;
    REG(0x84)=0x80;REG(0x80)=0;REG(0x82)=0xb008;
    music.enabled=1;music.score=music.effect=music.engine=music.skid=-1;
    // Initial DMA reads the zeroed BSS while profiles and the first page load.
    // Reserve five blocks (1320 samples). Live race queue depth is unchanged.
    music.write=5*AUDIO_N;
    directDma(0);
    REG(0x104)=0;REG(0x106)=0x84;
    REG(0x100)=(u16)(-1064);REG(0x102)=0x80;
}
static void playScore(int id){
    if(id==music.score)return;
    music.score=id;music.packet=0;music.looped=0;
}
static void effect(int n){
    music.effect=n;music.fxPos=0;
}
static void soundChime(int rate,int level){
    (void)level;
    effect(rate==1780?S_BACK:rate==1936?S_CONFIRM:S_CHANGE);
}
static void chooseRaceTrack(unsigned seed){
    int id=music.pick;
#ifdef ENABLE_PREFS34
    if((options34&OPT_MUTE34)||id==13){music.track=-1;return;}
    if(id==0&&(options34&OPT_REPEAT34)&&music.previous)id=music.previous;
#else
    if(id==13){music.track=-1;return;}
#endif
    if(!id){
        // Native excludes the previous AUTO choice before drawing.
        // A manual selection leaves that history unchanged.
        unsigned count=music.previous?11u:12u;
        id=1+(int)(((seed>>16)*count)>>16);
        if(music.previous && id>=music.previous)++id;
        music.previous=id;
    }
    music.track=M_TRACK02+id-1;
}
static void menuAudio(int score){
    music.paused=0;music.engine=music.skid=-1;
    playScore(score);
}
#include "../music25/driver.h"
#include "../music28/score.h"
#if defined(DUSK_TA) && defined(TOUR22)
static int soloStart30(void);
#endif
static void soundFrame(int speed,int throttle,int slide,int state,int tick,int event,int mute){
    (void)mute;
    int restarting=music.paused&&state==COUNT&&event==1;
    music.paused=state==PAUSE;
    if(music.paused)return;
    if(state==RESULT){
        music.engine=music.skid=-1;
#ifdef TOUR22
        if(event==7){music.effect=-1;playScore(timeUp?M_TIMEUP24:M_LOSE24);}
#else
        if(event==7){music.effect=-1;playScore(M_RESULT);}
#endif
        if(event==5){music.effect=-1;playScore(M_WIN);}
        return;
    }
    if(state!=COUNT&&state!=RUN)return;
    if(restarting || (state==COUNT&&event==1&&tick==0)){
        if(restarting)playScore(-1);
        music.impact=0;
        playScore(music.track);
    }
    if(event==1)effect(S_COUNT);
    if(event==2)effect(S_GO);
#ifdef CONTACT_CUES36
    if(state==RUN){
        // The link path publishes the local seat to car before soundFrame.
        int side=inside35(car.velocityYaw);
        int gutter=((unsigned)courseId-6u<2u)&&inGutter35(car.surface[side],car.surface[side+2]);
        int cue=contactCue36(&music.impact,(unsigned)car.frames,(unsigned)car.impacts,event==3,gutter,car.seed);
        // Keep the GBA single-effect priority. A denied entry is not replayed.
        if(cue==S_IMPACT||cue==S_IMPACT_BODY)effect(cue);
        else if(gateClock.refillCue && event!=3)effect(S_REFILL);
        else if(cue>=0 && event!=2)effect(cue);
    }
#else
    if(event==3 && !music.impact){
        effect(S_IMPACT);
        music.impact=13;
    }
    if(music.impact)--music.impact;
    if(gateClock.refillCue && event!=3)effect(S_REFILL);
#endif
    int load=state==RUN&&throttle&&!car.shift;
#if defined(DUSK_TA) && defined(TOUR22)
    if(state==COUNT&&soloStart30())load=throttle;
#endif
    chooseEngine21(drivingModel20,car.rpm,load);
#ifdef TOUR22
    unsigned mode=state==RUN?boostMode23[engineRow22(drivingModel20)]:0;
    if(state==RUN){
        if(event==2)startCues24(drivingModel20,tuneSoundLevel22(&tuning22),tuning22.package,
                                 tuning22.parts[6],tuning22.special,mode);
        int request=engineCue24(car.gear+1,car.rpm,throttle,autoBrake,car.seed,mode,boost23.level);
        // Retain the original GBA effect slot. GO, impact and timer cues win.
        if(request>=0 && (music.effect<0 || music.effect>=S_RELEASE24))effect(request);
    }
    boostTick23(mode,car.gear+1,car.rpm,throttle,car.seed);
#endif
    int sk=state==RUN && speed>=25 && slide ? (mag(car.slip)>11*256?S_SKID_ALT:S_SKID):-1;
    if(sk!=music.skid){music.skid=sk;music.skidPos=0;}
}

#include "rans18.h"
// Six 24-byte packets per LCD frame. Each has an independently coded seed.
// Decode with one multiply per residual. No file I/O, allocation or IRQ mixing.
#ifdef S31_AUDIO
// 256 selects absolute seeds. Otherwise add the low byte of the previous
// decoded sample, before any effects or gains, then sign-extend as before.
static FAST unsigned unpackScore31(i16 *out,const u32 *src,int packets,unsigned seed31){
    unsigned carry31=seed31&255;
#else
static FAST void unpackScore(i16 *out,const u32 *src,int packets){
    enum {carry31=0};
#endif
    do{
        u32 bits=*src++;
        int pred=(pcm8)(bits+carry31)*16,step=(bits>>8)&255;
        bits>>=16;
        int n=4;
#ifdef DUSK_ANCHOR
        // Keep the outer packet loop compact to share IWRAM with the
        // billboard sampler. The bitstream and sample arithmetic are unchanged.
#pragma clang loop unroll(disable)
#endif
#pragma clang loop unroll(disable)
        for(int part=0;part<6;part++){
            do{
                int q=(int)(bits<<28)>>28;
                pred=pred-(pred>>3)+q*step;
                *out++=(i16)((pred+8)>>4);
                bits>>=4;
            }while(--n);
            if(part!=5)bits=*src++;
            n=8;
        }
#ifdef S31_AUDIO
        if(seed31<256u)carry31=(u8)out[-1];
#endif
    }while(--packets);
#ifdef S31_AUDIO
    return carry31;
}
static inline void unpackScore(i16 *out,const u32 *src,int packets){
    (void)unpackScore31(out,src,packets,256);
}
static unsigned lastSeed31;
static inline void readScore31(i16 *mix,u32 *bytes,unsigned index,int count){
    unsigned initial=index==~0u?lastSeed31:0;
    readPackets31((u8*)bytes,index,count,8);
    lastSeed31=unpackScore31(mix,bytes,count,initial);
#endif
}
#include "../clear25/mix.h"
#if defined(__arm__) && !defined(__thumb__)
// Four Q14 sample steps per branch. The same wrap and Q8 rounding
// apply separately to each sample, including steps across the loop seam.
_Static_assert(AUDIO_N==264,"T3 sample loop length");
static FAST __attribute__((naked)) unsigned addLoop(i16 *out,const pcm8 *src,unsigned end,unsigned pos,unsigned step,int gain){
    __asm__ volatile(
       "push {r4-r9}\n"
       "ldr r4,[sp,#24]\n"
       "ldr r5,[sp,#28]\n"
       "add r6,r0,#528\n"
       "mov r9,#128\n"
       "1:\n"
       ".rept 4\n"
       "add r7,r1,r3,lsr #14\n"
       "ldrsb r7,[r7]\n"
       "ldrh r8,[r0]\n"
       "mla r12,r5,r7,r9\n"
       "add r3,r3,r4\n"
       "cmp r3,r2\n"
       "subhs r3,r3,r2\n"
       "add r8,r8,r12,asr #8\n"
       "strh r8,[r0],#2\n"
       ".endr\n"
       "cmp r0,r6\n"
       "bne 1b\n"
       "mov r0,r3\n"
       "pop {r4-r9}\n"
       "bx lr\n");
}
#else
static FAST unsigned addLoop(i16 *out,const pcm8 *src,unsigned end,unsigned pos,unsigned step,int gain){
    for(int i=0;i<AUDIO_N;i++){
        out[i]+=(src[pos>>14]*gain+128)>>8;
        pos+=step;
        if(pos>=end)pos-=end;
    }
    return pos;
}
#endif
#ifdef TOUR22
#include "../boost23/mix.h"
#endif
static FAST void addEffect(i16 *out,const pcm8 *src,int n){
    for(int i=0;i<n;i++)out[i]+=src[i];
}
// Only link battles own the unused tail of road staging after VRAM DMA.
// One independent SFX packet per countdown refresh, with a complete
// fallback when staging is unavailable. No score packets are touched.
enum { SFX7W5=22,SFX8W5=13,SKIDW5=30,ALTW5=47,SFXNW5=SFX7W5+SFX8W5+SKIDW5+ALTW5 };
static pcm8 *cacheW5;
static unsigned packetsW5;
static __attribute__((noinline)) void unpackW5(pcm8 *base){
    unsigned k=packetsW5,b=k;
    if(k>=SFXNW5)return;
    unsigned id;
    if(b<SFX7W5)id=S_IMPACT;
    else if((b-=SFX7W5)<SFX8W5)id=S_IMPACT_BODY;
    else if((b-=SFX8W5)<SKIDW5)id=S_SKID;
    else {b-=SKIDW5;id=S_SKID_ALT;}
    unsigned count=samples[id].length;
    if((b<<8)<count){
        count-=b<<8;
        if(count>256)count=256;
        // Reuse the IWRAM decoder without advancing either live voice.
        // No additional stack buffer during linked loading.
        static i16 scratchW5[256] __attribute__((aligned(4)));
        FxStream saved=channels[1];
        channels[1].key=~0u;
        for(unsigned j=0;j<256;++j)scratchW5[j]=0;
        mixSamples(scratchW5,1,id,b<<8,count);
        channels[1]=saved;
        pcm8 *dst=base+256*k;
        for(unsigned j=0;j<count;++j)dst[j]=(pcm8)scratchW5[j];
    }
    ++packetsW5;
    cacheW5=base;
}
static __attribute__((noinline)) unsigned skidW5(i16 *out,unsigned id,unsigned pos){
    unsigned count=AUDIO_N;
    if(cacheW5 && (id==S_SKID || id==S_SKID_ALT)){
        unsigned n=256*(id==S_SKID?SKIDW5:ALTW5);
        unsigned first=SFX7W5+SFX8W5+(id==S_SKID?0:SKIDW5);
        unsigned ready=packetsW5>first?(packetsW5-first)*256:0;
        if(n>ready)n=ready;
        if(n>samples[id].length)n=samples[id].length;
        if(pos<n){
            unsigned take=n-pos<count?n-pos:count;
            addEffect(out,cacheW5+256*(SFX7W5+SFX8W5+(id==S_SKID?0:SKIDW5))+pos,take);
            pos+=take;count-=take;out+=take;
            if(pos==samples[id].length)pos=0;
        }
    }
    return count?mixSamples(out,0,id,pos,count):pos;
}
#include "../audio27/mix.h"
#if defined(__arm__) && !defined(__thumb__)
// A signed byte survives sign extension exactly when it fits.
// Otherwise use 127 XOR the high sign bits, giving -128 or 127.
static FAST __attribute__((naked)) void exportBlock(pcm8 *dst,const i16 *src){
    __asm__ volatile(
        "add r2,r0,#264\n"
        "1:\n"
        ".rept 4\n"
        "ldrsh r3,[r1],#2\n"
        "mov r12,r3,lsl #24\n"
        "cmp r3,r12,asr #24\n"
        "movne r3,r3,asr #31\n"
        "eorne r3,r3,#127\n"
        "strb r3,[r0],#1\n"
        ".endr\n"
        "cmp r0,r2\n"
        "bne 1b\n"
        "bx lr\n");
}
#else
static FAST void exportBlock(pcm8 *dst,const i16 *src){
    for(int i=0;i<AUDIO_N;i++)dst[i]=(pcm8)clamp(src[i],-128,127);
}
#endif
static __attribute__((noinline)) void clearBlock(i16 *data){
#if defined(__arm__) && !defined(__thumb__)
    // ARM7TDMI. The live stack block and both menu buffers are word aligned.
    _Static_assert(AUDIO_N==264,"update six-word clear");
    __asm__ volatile(
        "mov r1,#0\n mov r2,#0\n mov r3,#0\n mov r4,#0\n mov r5,#0\n mov r6,#0\n"
        ".rept 22\n stmia %0!,{r1-r6}\n .endr"
        : "+&r"(data) :: "r1","r2","r3","r4","r5","r6","memory","cc");
#else
    for(int i=0;i<AUDIO_N;i++)data[i]=0;
#endif
}
static __attribute__((noinline)) void copyMirror(pcm8 *dst,const pcm8 *src,int n){
    typedef u32 Word __attribute__((may_alias));
    for(int i=0;i<n/4;i++)((Word*)dst)[i]=((const Word*)src)[i];
}
#include "../chime53/play.h"
static __attribute__((noinline)) void mixTo24(i16 *mix){
    if(chimeLeft53){mixChime53(mix);goto send53;}
    int id=music.score;
    if(music.paused||id<0)clearBlock(mix);
    else{
        const Clip *s=afterPlaying28()?afterSongs28+(id-M_AFTER34):id==M_CLEAR25?&clearTrack25:id>=M_LOSE24?scores24+(id-M_LOSE24):scores+id;
        int done=0;
        while(done<6){
            unsigned count=6-done;
            if(count>s->length-music.packet)count=s->length-music.packet;
            // Split at both the loop entry and the end of each track.
            unsigned cursor=music.packet;
            if(cursor<s->param && count>s->param-cursor)count=s->param-cursor;
            if(count){
                u32 bytes[36];
                unsigned index=!cursor?(unsigned)id*2:cursor==s->param?(unsigned)id*2+1:~0u;
                if(id==M_CLEAR25){
                    unpackScore(mix+44*done,clearScore25+6*cursor,count);
                }else{
#ifdef X31_AUDIO
                    int delta31=(unsigned)id<16u;
#endif
                    if(afterPlaying28()){
#ifdef X31_AUDIO
                        // Never carry a predictor across a cue or loop boundary.
                        delta31=afterDelta31[id-M_AFTER34]&(cursor<s->param?1:2);
                        if(!cursor||cursor==s->param)lastSeed31=0;
#endif
                        if(!cursor||cursor==s->param){
                            const u32 *stream=afterBank28+(cursor?afterLoops28[id-M_AFTER34]:(s->offset>>2));
                            songStream=(ByteStream){(const u8*)(stream+1),*stream,0};
                        }
                        index=~0u;
                    }else if(id>=M_LOSE24 && !cursor){
                        const u32 *stream=cues24Bank+(s->offset>>2);
                        songStream=(ByteStream){(const u8*)(stream+1),*stream,0};
                        index=~0u;
                    }
#ifdef S31_AUDIO
#ifdef X31_AUDIO
                    if(delta31)readScore31(mix+44*done,bytes,index,count);
#else
                    if((unsigned)id<16u)readScore31(mix+44*done,bytes,index,count);
#endif
                    else
#endif
                    {
                        readPackets((u8*)bytes,index,count);
                        unpackScore(mix+44*done,bytes,count);
                    }
                }
            }
            done+=count;music.packet+=count;
            if(music.packet==s->length){
                if(s->param==s->length || (music.looped&ENDING_ONCE25)){
                    for(int i=44*done;i<AUDIO_N;i++)mix[i]=0;
                    endingGain25(mix);
                    playScore(-1);break;
                }
                music.packet=s->param;
                if(afterPlaying28())music.looped=(music.looped&0xffff0000u)|((music.looped+1)&65535);
                else music.looped++;
            }
        }
    }
    endingGain25(mix);
    if(!music.paused){
        if(afterPlaying28()&&(music.looped&AFTER_CLOSING_28))afterFade28(mix);
        if(music.score==M_CLEAR25)clearSounds25(mix);
        if(music.engine>=0){
            int a=music.engine,b=layer21.secondary;
            music.enginePos=addLoop(mix,engineSamples21+loops21[a].offset,
                loops21[a].length*UNIT,music.enginePos,music.rate,layer21.mainGain);
            if(layer21.secondaryGain)
                layer21.pos=addLoop(mix,engineSamples21+loops21[b].offset,
                    loops21[b].length*UNIT,layer21.pos,layer21.step,layer21.secondaryGain);
#ifdef TOUR22
            boostMix23(mix);
#endif
        }
        if(music.skid>=0){
            music.skidPos=skidW5(mix,music.skid,music.skidPos>>14)<<14;
        }
        if(music.effect>=0){
            const Clip *s=music.effect>=S_RELEASE24?samples24+(music.effect-S_RELEASE24):samples+music.effect;
            int left=s->length-music.fxPos;
            int n=left>AUDIO_N?AUDIO_N:left;
            if(music.effect>=S_RELEASE24)
                addEffect(mix,(const pcm8*)cues24Bank+s->offset+music.fxPos,n);
            else if(music.effect==S_CONFIRM)
                addEffect(mix,(const pcm8*)audioBank+audioBank[RANS_INDEX+54]+music.fxPos,n);
            else if(cacheW5 && packetsW5>=SFX7W5+SFX8W5 && ((music.effect==S_IMPACT && s->length<=256*SFX7W5) ||
                                 (music.effect==S_IMPACT_BODY && s->length<=256*SFX8W5)))
                addEffect(mix,cacheW5+(music.effect==S_IMPACT?0:256*SFX7W5)+music.fxPos,n);
            else mixSamples(mix,1,music.effect,music.fxPos,n);
            music.fxPos+=n;
            if(n==left)music.effect=-1;
        }
    }
    if(panelFx27.active)mixPanel27(mix);
send53: ;
    unsigned p=music.write&(PCM_WRAP-1);
    exportBlock(streamRing+p,mix);
    // DMA is linear. Mirror the start so that rearming it can wait for a
    // safe point between two FIFO refill requests after each 16 KiB wrap.
    // Write lengths and ring positions are multiples of eight. Copy the
    // wrap mirror a word at a time even when DMA3 is reserved for WIN0.
    if(p<MIRROR)copyMirror(streamRing+PCM_WRAP+p,streamRing+p,clamp(MIRROR-p,0,AUDIO_N));
    else if(p+AUDIO_N>PCM_WRAP)copyMirror(streamRing,streamRing+PCM_WRAP,p+AUDIO_N-PCM_WRAP);
    music.write+=AUDIO_N;
}
// audioPump(1) only runs in the bitmap menus. The gameplay car canvas
// (0x03000000..0x030027ff) is dead at that point. runR16 invalidates the
// pose cache after openDriverMenu and prepareCar clears it before use.
// Keep the short queue in audioPump(0) on the shallow race stack.
#if defined(__arm__) && defined(TOUR22)
#define menuMix24 ((i16*)0x03000000u)
_Static_assert(2*AUDIO_N<=10240, "menu block exceeds idle car canvas");
#else
static i16 menuMix24[AUDIO_N] __attribute__((aligned(4)));
#endif
static __attribute__((noinline)) void mixBlock(void){
    i16 block[AUDIO_N] __attribute__((aligned(4)));
    mixTo24(block);
}
static void audioPump(int menu){
    // 0 live, 1 bitmap menu, 2 link negotiation with a live car canvas.
    if(!music.enabled)return;
    unsigned now=REG(0x104);
    // Keep the 16-bit sample clock for queue arithmetic. Only the DMA
    // source wraps every 16 KiB. The mixer rate and latency are unchanged.
    if((now&(PCM_WRAP-1))<(music.clock&(PCM_WRAP-1)))music.wrap=1;
    if(music.wrap){
        // A fixed LCD cadence can alternate outside [4,13] indefinitely.
        // Poll only after one quarter of the wrap mirror has been used.
        // Timer 1 advances every 1064 cycles. The longest unsafe run is
        // six samples (14,15,0,1,2,3); cap the loop if the timer is stopped.
        if((now&(PCM_WRAP-1))>=MIRROR/4){
            for(unsigned budget=2048;(now&15u)-4u>9u && budget;--budget)
                now=REG(0x104);
        }
        if((now&15u)-4u<=9u){
            directDma((now&(PCM_WRAP-16u))+32);music.wrap=0;
        }
    }
    int prior=(i16)(music.write-music.clock);
    music.clock=now;
    int ahead=(i16)(music.write-now);
    if(ahead<32){
        music.underruns++;
        do{music.write+=AUDIO_N;ahead+=AUDIO_N;}while(ahead<32);
    }
    // The menu has no loose-surface flag. Report starvation there for QA.
    if(menu==1)report[31]=music.underruns;
    // Modal drawing can span several video frames. While racing the callback
    // runs just after each upload, so retain a shorter queue for low latency.
    // One LCD interval consumes exactly AUDIO_N samples. The upload
    // moves within VBlank, so measure elapsed blocks relative to the
    // previous service point, leaving half a block of jitter margin.
    // Reacquire after menu, startup or long stalls.
    int target=menu?4*AUDIO_N-90:((unsigned)(prior-560)<360u?prior-AUDIO_N/2:608);
    while(ahead<target){
        if(menu&1){
            static i16 live84[AUDIO_N] __attribute__((aligned(4)));
            mixTo24(menu==1?menuMix24:live84);
        }
        else mixBlock();
        ahead+=AUDIO_N;
    }
}
