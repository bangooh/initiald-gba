#include "radio83.h"
// A queued input lives through render time and VBlank.
// Keeping one full input ahead lets P1 acknowledge without a display clock
// shared with P0. The integrity tag is delayed by one simulation step.
typedef struct {
    unsigned valid,retry,replays;
    int early;
    u16 tx,keys,prevTx,prevRx,sig;
} Slot30;
static Slot30 q30;
// The solver uses A, B, Left, Right, R and L. A camera toggle is local.
// Cancellation replaces all controls, so the low byte cannot equal 0xff.
static u16 decode30(unsigned word){
    if(word&64)return START|SELECT;
    return (u16)((word&3)|((word&12)<<2)|((word&48)<<4));
}
static u16 encode30(unsigned keys,unsigned port){
    unsigned bits=(keys&3)|((keys>>2)&12)|((keys>>4)&48);
    if((keys&(START|SELECT))==(START|SELECT))bits=64;
    bits|=(vs29.serial&1)<<7;
    unsigned crc=crcByte29((u16)(q30.sig^vs29.serial^(port?0x6d29:0xd612)),bits);
    return (u16)(bits|(((crc^(crc>>8))&255)<<8));
}
static void prepare30(void){
    q30.keys=(~REG(0x130))&1023;
    q30.sig=vs29.sig;
    q30.tx=encode30(q30.keys,vs29.local);
    if(vs29.local)REG(0x12a)=q30.tx;
}
static void enterSlots30(void){
    q30.valid=q30.retry=q30.replays=0;
    REG(0x202)=0x80;
    prepare30();
}
static int harvest30(void);
static void armDrive29(void){
    if(wireless83)return;
    q30.early=0;
    if(vs29.local){
        // Check a completed word before DMA. Only one tick can commit per
        // local frame, even if another transfer lands while DMA runs.
        if((REG(0x202)&128) && !(REG(0x128)&128))q30.early=harvest30();
        return;
    }
    REG(0x202)=0x80;
    REG(0x12a)=q30.retry?q30.prevTx:q30.tx;
    if((REG(0x128)&0xcc)==8)REG(0x128)=0x6083;
}
static int collectDrive29(void){
    if(wireless83)return collect83();
    if(q30.early || vs29.outcome!=VS_WAIT29)return q30.early;
    if(!vs29.local || (REG(0x128)&128)){
        u16 start=TICK;
        while((!(REG(0x202)&0x80)||(REG(0x128)&128))&&(u16)(TICK-start)<130){}
    }
    if(harvest30())return 1;
    if(vs29.outcome==VS_WAIT29){
        ++vs29.pairs;
        if(++vs29.wait>=8)vs29.outcome=LINK_LOST29;
    }
    return 0;
}
static int harvest30(void){
    unsigned port=vs29.local;
    // For P1, the transfer may be in any phase at the time we sample.
    // Keep IF pending when hardware is busy. Do not overwrite SEND.
    if(!(REG(0x202)&128)||(REG(0x128)&128))return 0;
    unsigned ours=REG(0x120+2*port),peer=REG(0x122-2*port);
    unsigned flags=REG(0x128);
    if(flags&128)return 0;
    REG(0x202)=0x80;
    if(!(flags&8)||peer==0xffff||ours==0xffff)return 0;
    if((flags&0xfc)!=(port?0x1c:8)||REG(0x124)!=0xffff||REG(0x126)!=0xffff){
        vs29.outcome=LINK_MISMATCH29;return 0;
    }
    // P0 got the previous P1 word twice. Repeating the previous P0
    // word repairs an unread transfer overwritten by a later clock.
    // A retransmission never advances the simulation on P0.
    if(!port && q30.retry){
        q30.retry=0;
        ++q30.replays;
        return 0;
    }
    if(q30.valid && (peer==q30.prevRx || ours==q30.prevTx)){
        if(!port && peer==q30.prevRx)q30.retry=1;
        return 0;
    }
    if(port && ((peer>>7)&1)!=(vs29.serial&1))return 0;
    u16 remote=decode30(peer);
    if(ours!=q30.tx || peer!=encode30(remote,port^1)){
        vs29.outcome=LINK_MISMATCH29;return 0;
    }
    vs29.pending=q30.keys;
    vs29.buttons[port]=decode30(ours);
    vs29.buttons[port^1]=remote;
    if((remote&12)==12||(vs29.pending&12)==12){vs29.outcome=LINK_END29;return 0;}
    q30.prevTx=ours;q30.prevRx=peer;q30.valid=1;
    vs29.wait=0;
    ++vs29.serial;
    prepare30();
    return 1;
}

// Do all preflight work before the first race raster DMA, so a second
// console can have a completely different VCOUNT.
static __attribute__((noinline)) int beginStream30(void){
    u16 outgoing[2]={LINK_HELLO29+2,vs29.sig},incoming[2];
    vs29.init=1;
    if(wireless83){
        int r=sync83(AIR_GO83,outgoing,incoming,2,600);
        if(r!=1){vs29.outcome=r==-2?LINK_END29:LINK_LOST29;return 0;}
        if(incoming[0]!=outgoing[0] || incoming[1]!=outgoing[1]){
            vs29.outcome=LINK_MISMATCH29;return 0;
        }
        airRun83(&air83);
        vs29.ready=1;
        return 1;
    }
    linkOpen29();
    for(int wait=0;wait<600;wait++){
        audioPump(2);
        slotWait30();
        int ok=linkFrame29(outgoing,incoming,2);
        if(ok<0)break;
        if(!ok){
            if(((~REG(0x130))&(START|SELECT))==(START|SELECT)){
                vs29.outcome=LINK_END29;return 0;
            }
            continue;
        }
        if(linkPort29()!=(int)vs29.local || incoming[0]!=outgoing[0] ||
                incoming[1]!=outgoing[1]){
            vs29.outcome=LINK_MISMATCH29;return 0;
        }
        vs29.ready=1;
        enterSlots30();
        return 1;
    }
    vs29.outcome=LINK_LOST29;
    return 0;
}
