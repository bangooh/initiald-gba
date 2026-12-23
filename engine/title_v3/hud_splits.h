#ifndef TITLE_V3_HUD_SPLITS_H
#define TITLE_V3_HUD_SPLITS_H
#include "profiles.h"

// SRAM [0x500,0x680). Five personal records at 0x500..0x63f and the
// course leader at 0x640..0x67f. Each has two 32-byte snapshots.
enum {
    HUD_SPLIT_BASE=0x500, HUD_SPLIT_SLOTS=6, HUD_SPLIT_BYTES=32,
    HUD_SPLIT_COMMIT=0x6d, HUD_SPLIT_TAG=0x33545053u /* SPT3 */
};
static volatile u8 *hudSplitAddress(int slot,int copy){
    // Rain splits fit the two unallocated 192-byte regions of each route.
    // The validated total doubles as the rain personal record.
    if(rainMode)return DRIVER_SRAM+courseId*0x700+(slot<3?0x20:0x240)+(2*(slot%3)+copy)*HUD_SPLIT_BYTES;
    return DRIVER_SRAM+courseId*0x700+HUD_SPLIT_BASE+(2*slot+copy)*HUD_SPLIT_BYTES;
}
static int hudSplitTimes(unsigned total,unsigned a,unsigned b,unsigned c){
    return total>=3000 && total<357900 && a && a<b && (ACTIVE.sections==3?b<total&&c==total:b<c&&c<total);
}
// Bytes 0..3 are commit, version, slot and copy. The remaining words
// are sequence, total, three cumulative gates, tag and FNV-1a (bytes 1..27).
static int hudSplitLatest(int slot,u8 records[2][HUD_SPLIT_BYTES]){
    int latest=-1;
    for(int copy=0;copy<2;copy++){
        volatile u8 *src=hudSplitAddress(slot,copy);
        u8 *r=records[copy];
        for(int j=0;j<HUD_SPLIT_BYTES;j++)r[j]=src[j];
        if(r[0]!=HUD_SPLIT_COMMIT || r[1]!=1 || r[2]!=slot || r[3]!=copy ||
           driverWord(r+24)!=HUD_SPLIT_TAG || driverWord(r+28)!=driverChecksum(r) ||
           !hudSplitTimes(driverWord(r+8),driverWord(r+12),driverWord(r+16),driverWord(r+20)))continue;
        if(latest<0)latest=copy;
        else{
            unsigned delta=driverWord(r+4)-driverWord(records[latest]+4);
            if(delta && delta<0x80000000u)latest=copy;
        }
    }
    return latest;
}
static int hudReadSplits(int slot,unsigned expectedTotal,unsigned *out){
    if((unsigned)slot>=HUD_SPLIT_SLOTS || !out || expectedTotal<3000 || expectedTotal>=357900)return 0;
    u8 records[2][HUD_SPLIT_BYTES];
    int latest=hudSplitLatest(slot,records);
    // The profile/leaderboard owns the time. Never search an older generation
    // for a matching total after a new snapshot has been published.
    if(latest<0 || driverWord(records[latest]+8)!=expectedTotal)return 0;
    for(int i=0;i<3;i++)out[i]=driverWord(records[latest]+12+4*i);
    return 1;
}
// The caller validated the input and selected the latest copy. No other
// writer can change this pair before the marker-last commit below.
static void hudCommitSplits38(int slot,unsigned total,const int *gates,
                              int latest,u8 records[2][HUD_SPLIT_BYTES]){
    if(latest>=0 && total>=driverWord(records[latest]+8))return;
    int target=latest<0?0:latest^1;
    u8 *r=records[target];
    r[1]=1;r[2]=(u8)slot;r[3]=(u8)target;
    driverPutWord(r+4,latest<0?1u:driverWord(records[latest]+4)+1u);
    driverPutWord(r+8,total);
    for(int i=0;i<3;i++)driverPutWord(r+12+4*i,(unsigned)gates[i]);
    driverPutWord(r+24,HUD_SPLIT_TAG);
    driverPutWord(r+28,driverChecksum(r));
    volatile u8 *p=hudSplitAddress(slot,target);
    p[0]=0;
    for(int i=1;i<HUD_SPLIT_BYTES;i++)p[i]=r[i];
    p[0]=HUD_SPLIT_COMMIT;
    TOUCH72();
}
static inline __attribute__((unused)) void hudWriteSplits(int slot,unsigned total,const int *gates){
    if((unsigned)slot>=HUD_SPLIT_SLOTS || !gates ||
       !hudSplitTimes(total,gates[0],gates[1],gates[2]))return;
    u8 records[2][HUD_SPLIT_BYTES];
    int latest=hudSplitLatest(slot,records);
    hudCommitSplits38(slot,total,gates,latest,records);
}
static void hudForgetSplits(int slot){
    if((unsigned)slot>=HUD_SPLIT_SLOTS)return;
    // Retire the backup first, so a reset between stores cannot resurrect it.
    // Clear both markers before deleting the profile or reusing its slot.
    u8 records[2][HUD_SPLIT_BYTES];
    int latest=hudSplitLatest(slot,records);
    int last=latest<0?0:latest;
    hudSplitAddress(slot,last^1)[0]=0;
    hudSplitAddress(slot,last)[0]=0;
    TOUCH72();
}
#endif
