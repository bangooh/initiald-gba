#ifndef INITIALD_RADIO83_H
#define INITIALD_RADIO83_H
#include "air83.h"
extern int rfProbe83(void);
extern void rfStop83(void);
extern int rfAuto84(unsigned seed);
extern int rfSend83(const u16 *words);
extern int rfRecv83(u16 *words);

static Air83 air83;
static int wireless83,paired83;
static unsigned silent83;
static int found84,muted84,seat84,solo84,intrusion84,reserved84;
static unsigned wait84,seed84,choice84,retry84;
static u16 clock84;
static inline void raster53(void);
static void age84(void){
    u16 now=TICK;
    unsigned delta=(u16)(now-clock84);
    if(wait84<=0xfffeffffu)wait84+=delta;
    clock84=now;
}
static unsigned counter83;
static u16 finalDrive83[8];

static void leave83(int aborting){
    if(!wireless83)return;
    if(paired83&&aborting){
        u16 bye[8]={0};
        airSeal83(&air83,AIR_BYE83,bye);
        rfSend83(bye);
    }
    rfStop83();
    paired83=wireless83=0;
}
static void detect84(void){
    if(wireless83||muted84||retry84)return;
    wireless83=found84=rfProbe83();
    clock84=TICK;
    if(wireless83)seed84=TICK+ ++counter83*911u;
}
static int seek84(void){
    if(paired83||muted84)return 0;
    age84();
    if(retry84){
        if(!--retry84)detect84();
        return 0;
    }
    if(!wireless83)return 0;
    int role=rfAuto84(seed84);
    if(role<0){leave83(0);retry84=40;return -1;}
    if(!role)return 0;
    paired83=1;silent83=0;
    airReset83(&air83,role-1,(u16)(TICK+ ++counter83*911u));
    return 1;
}
// Do not immediately pair the same two machines again after refusal.
static void decline84(void){
    if(paired83){
        u16 bye[8]={0};
        airSeal83(&air83,AIR_BYE83,bye);
        for(int i=0;i<5;++i){audioPump(3);videoBlank();rfSend83(bye);}
    }
    leave83(0);muted84=1;wait84=0;
}
static int idle83(void){
    if(!paired83)return 1;
    u16 in[8];
    rfSend83(air83.last);
    int k=rfRecv83(in)==1?airKind83(&air83,in):0;
    if(!k)return ++silent83<240;
    silent83=0;
    return k!=AIR_BYE83;
}
static int cancelled83(unsigned phase){
    unsigned keys=(~REG(0x130))&1023;
    if(phase==AIR_FINISH83)return 0;
    if(phase==AIR_GO83)return (keys&(START|SELECT))==(START|SELECT);
    unsigned hit=keys&~prev;
    prev=keys;
    return !!(hit&B);
}
/* All stages are bounded. A receiver cannot move the simulation by
 * repeating a packet. Keep the last complete window until both finish. */
static __attribute__((noinline)) int sync83(unsigned phase,const u16 *tx,u16 *rx,
                                            unsigned words,unsigned timeout){
    // Exactly one synchronous exchange at a time. Keep the exchange
    // buffers in EWRAM, off the small stack shared with the mixer.
    static u16 data[5],peer[5],out[8],in[8];
    for(unsigned j=words;j<5;++j)data[j]=0;
    // A peer may still be three inputs behind us. Let the same repair
    // policy handle the DRIVE -> FINISH boundary as every other stage.
    if(phase==AIR_FINISH83)airCopy83(air83.last,finalDrive83,8);
    airCopy83(data,tx,words);
    for(unsigned i=0;i<timeout;i++){
        // Never mix into the live sprite work area during an interruption.
        audioPump(solo84?3:phase==AIR_GO83 || phase==AIR_FINISH83 ? 2 : 1);
        videoBlank();
        if(solo84&&phase<AIR_READY83){stopRaster();raster53();}
        if(cancelled83(phase))return -2;
        u16 sent=air83.phase==phase ? air83.sent : 0;
        airCtrlTx83(&air83,phase,data,out);
        if(!rfSend83(out))air83.sent=sent;
        int got=rfRecv83(in);
        int r=airCtrlRx83(&air83,phase,got==1?in:0,peer);
        if(r<0)return -1;
        if(phase==AIR_READY83){
            if(got==1&&airKind83(&air83,in))silent83=0;
            else if(++silent83>=240)return -1;
        }
        if(r){
            silent83=0;
            airSave83(&air83,phase,data);
            airCopy83(rx,peer,words);
            return 1;
        }
    }
    return -1;
}
static __attribute__((noinline)) int meet83(const u16 *tx,u16 *rx,int words,int phase){
    int r;
    if(!phase){
        if(words!=12||!paired83)return -1;
        u16 hello[5]={air83.nonce,0x8302,(u16)wait84,(u16)(wait84>>16),(u16)solo84},other[5];
        r=sync83(AIR_HELLO83,hello,other,5,240);
        if(r!=1)return r;
        if(other[1]!=hello[1]||other[4]>1)return -1;
        // Measure elapsed time again at the same handshake milestone.
        // A host may notice the physical connection several frames later.
        age84();
        unsigned age=0;
        for(int j=0;j<3;j++){
            u16 local[5],remote[5];
            airCopy83(local,tx+4*j,4);
            local[4]=j<2?(u16)(wait84>>(16*j)):0;
            r=sync83(2+j,local,remote,5,240);
            if(r!=1)return r;
            airCopy83(rx+4*j,remote,4);
            if(j<2)age|=(unsigned)remote[4]<<(16*j);
        }
        // Port numbering stays fixed for ACKs and packet checks.
        // Keep the live driver's course, otherwise prefer the older entrant.
        unsigned gap=age>wait84?age-wait84:wait84-age;
        seat84=solo84!=other[4]?!solo84:gap<4389?air83.port:wait84<age;
        intrusion84=solo84||other[4];
    }else{
        if(!paired83 || words!=(phase==1?4:5))return -1;
        r=sync83(phase==1?AIR_READY83:AIR_RETURN83,tx,rx,words,phase==1?3600:879);
        if(r!=1)return r;
        if(phase==2)for(int j=0;j<8;++j){blank();idle83();}
    }
    return seat84;
}
static __attribute__((noinline)) int collect83(void){
    if(vs29.outcome!=VS_WAIT29)return 0;
    u16 out[8],in[8];
    u16 keys=(~REG(0x130))&1023;
    airDriveTx83(&air83,vs29.serial,vs29.sig,keys,out);
    if((out[0]&15)==AIR_DRIVE83)airCopy83(finalDrive83,out,8);
    rfSend83(out);
    int got=rfRecv83(in);
    int r=airDriveRx83(&air83,vs29.serial,got==1?in:0,vs29.buttons,&vs29.pending);
    if(r<0){
        vs29.outcome=got==1 && airKind83(&air83,in)==AIR_BYE83?LINK_LOST29:LINK_MISMATCH29;
        return 0;
    }
    if(!r){
        ++vs29.pairs;
        if(++vs29.wait>=120)vs29.outcome=LINK_LOST29;
        return 0;
    }
    if(vs29.local!=air83.port){
        u16 tmp=vs29.buttons[0];vs29.buttons[0]=vs29.buttons[1];vs29.buttons[1]=tmp;
    }
    if((vs29.buttons[0]&12)==12||(vs29.buttons[1]&12)==12){
        vs29.outcome=LINK_END29;return 0;
    }
    vs29.wait=0;
    ++vs29.serial;
    return 1;
}
#endif

