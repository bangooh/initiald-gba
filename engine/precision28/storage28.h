#ifndef TOUR_STORAGE28_H
#define TOUR_STORAGE28_H
#include "gate28.h"
#include "../title_v3/hud_splits.h"

// No extra SRAM and no changes to the SPT3 header, time words, checksums
// or commit order. Legacy saves always advance the generation by one. The
// optional extension exists *only* in the distance between two valid copies.
// No absolute sequence, even a wrapped one, implies a precise timestamp.
enum { GATE_RADIX28=102, STATES28=102*102*102*102, BASE28=0x10000000 };
_Static_assert(BASE28+STATES28*16u<0x80000000u,"SPT3 generation must move forward");
static unsigned encode28(const Stamp28 *s){
    unsigned n=0;
    for(int i=3;i>=0;i--)n=n*GATE_RADIX28+s->lag[i];
    return n;
}
static int validate28(const Stamp28 *s,const u8 *r){
    unsigned before=0;
    for(int i=0;i<4;i++){
        unsigned f=driverWord(r+(i==3?8:12+4*i));
        unsigned now=clock28(f),lag=s->lag[i];
        if(!f||lag>now-clock28(f-1)||lag>=GATE_RADIX28)return 0;
        unsigned measured=(now-lag)&~3u;
        if(i==3&&ACTIVE.sections==3){
            if(measured!=before)return 0;
        }else if(measured<=before)return 0;
        before=measured;
    }
    return 1;
}
static unsigned stampDelta28(unsigned code,const u8 *base,const u8 *next){
    unsigned bits=driverWord(base+28)^driverWord(next+8)^driverWord(next+12)
        ^driverWord(next+16)^driverWord(next+20)^code;
    return BASE28+(code<<4)+((bits&7)<<1);
}
// Return 0 for ordinary whole-frame data or a missing/corrupted backup.
// A first precise save has an identical, earlier whole-frame baseline.
static int decode28(const u8 *base,const u8 *next,Stamp28 *stamp){
    if(base[0]!=HUD_SPLIT_COMMIT||base[1]!=1||base[2]!=next[2]||base[3]!=(next[3]^1)
      ||driverWord(base+24)!=HUD_SPLIT_TAG||driverWord(base+28)!=driverChecksum(base)
      ||!hudSplitTimes(driverWord(base+8),driverWord(base+12),driverWord(base+16),driverWord(base+20))
      ||driverWord(base+8)<driverWord(next+8))return 0;
    unsigned d=driverWord(next+4)-driverWord(base+4);
    unsigned code=(d-BASE28)>>4;
    // The odd marker identifies a strictly faster same-frame replacement.
    // Older readers still see the valid whole-frame snapshot.
    if(d&1u){
        if(driverWord(base+8)!=driverWord(next+8))return 0;
    }else if(driverWord(base+8)==driverWord(next+8)){
        if(base[3]||driverWord(base+4)!=1u)return 0;
        for(int i=12;i<24;i++)if(base[i]!=next[i])return 0;
    }
    if(code>=STATES28||(d&~1u)!=stampDelta28(code,base,next))return 0;
    Stamp28 s;
    for(int i=0;i<4;i++){
        s.lag[i]=(unsigned char)(code%GATE_RADIX28);
        code/=GATE_RADIX28;
    }
    if(!validate28(&s,next))return 0;
    *stamp=s;return 1;
}
static int readSplits28(int slot,unsigned total,unsigned *out,Stamp28 *stamp){
    if(!stamp)return hudReadSplits(slot,total,out);
    for(int i=0;i<4;i++)stamp->lag[i]=0;
    if((unsigned)slot>=HUD_SPLIT_SLOTS||!out||total<3000||total>=357900)return 0;
    // Match the legacy reader and only read the SRAM pair once on launch.
    u8 pair[2][HUD_SPLIT_BYTES];
    int latest=hudSplitLatest(slot,pair);
    if(latest<0||driverWord(pair[latest]+8)!=total)return 0;
    for(int i=0;i<3;i++)out[i]=driverWord(pair[latest]+12+4*i);
    if(decode28(pair[latest^1],pair[latest],stamp))return 2;
    return 1;
}
static void writeSplits28(int slot,unsigned total,const int *gates,const Stamp28 *stamp){
    TOUCH72();
    if((unsigned)slot>=HUD_SPLIT_SLOTS||!gates||!hudSplitTimes(total,gates[0],gates[1],gates[2]))return;
    u8 pair[2][HUD_SPLIT_BYTES];
    int latest=hudSplitLatest(slot,pair);
    int same43=0;
    if(latest<0){
        // Commit a complete legacy snapshot before doing any optional work.
        // Reuse the snapshot just read. Retain read-back validation after
        // the baseline commit and before updating the other copy.
        hudCommitSplits38(slot,total,gates,latest,pair);
        latest=hudSplitLatest(slot,pair);
        if(latest!=0||driverWord(pair[latest]+8)!=total)return;
    }else if(total>driverWord(pair[latest]+8))return;
    else if(total==driverWord(pair[latest]+8)){
        Stamp28 old;
        if(!stamp||!decode28(pair[latest^1],pair[latest],&old)||
           precise28(total,stamp->lag[3])>=precise28(total,old.lag[3]))return;
        same43=1;
    }
    int target=latest^1;
    u8 *r=pair[target];
    r[1]=1;r[2]=(u8)slot;r[3]=(u8)target;
    driverPutWord(r+8,total);
    for(int i=0;i<3;i++)driverPutWord(r+12+i*4,(unsigned)gates[i]);
    driverPutWord(r+24,HUD_SPLIT_TAG);
    unsigned delta=validate28(stamp,r)?stampDelta28(encode28(stamp),pair[latest],r):1u;
    if(same43&&delta==1u)return;
    driverPutWord(r+4,driverWord(pair[latest]+4)+(delta|same43));
    driverPutWord(r+28,driverChecksum(r));
    volatile u8 *p=hudSplitAddress(slot,target);
    p[0]=0;
    for(int i=1;i<HUD_SPLIT_BYTES;i++)p[i]=r[i];
    p[0]=HUD_SPLIT_COMMIT;
}
#endif
