// The first 18 * 0x700 bytes belong to R16–18. 0x7e00..0x7f3f is common
// to all routes. Each driver owns two snapshots with byte-wide commit.
#include "tapoints.h"
#include "../arcade27/rank27.h"
#include "../card22/storage.h"
#include "../loop27/storage.h"
static volatile u8 *progressAddress(int slot,int copy){
    return DRIVER_SRAM+18*0x700+64*slot+32*copy;
}
// The paired 16-byte extension holds two loss counters per byte.
// A single commit protects both sections. V1 is accepted with zero counters.
static volatile u8 *extra19(int slot,int copy){return DRIVER_SRAM+0x7f40+slot*32+copy*16;}
static unsigned check19(const u8 *p,volatile u8 *extra,int slot,int copy){
    unsigned h=driverChecksum(p);
    if(p[1]>=2)for(int i=0;i<16;i++)h=(h^extra[i])*16777619u;
    if(p[1]==3){
        volatile u8 *ext=active22(slot,copy);
        for(int i=0;i<32;i++)h=(h^ext[i])*16777619u;
    }
    return h;
}
static int latest19(int slot,u8 *out){
    int latest=-1;
    for(int k=0;k<2;k++){
        volatile u8 *src=progressAddress(slot,k);
        u8 p[32];for(int i=0;i<32;i++)p[i]=src[i];
        if(p[0]!=0xa9||(p[1]<1||p[1]>3)||p[2]!=slot||driverWord(p+28)!=check19(p,extra19(slot,k),slot,k))continue;
        if(!validLoop27(p,slot,k))continue;
        if(driverWord(p+8)>999999999u || driverWord(p+12)>>31 ||
           (driverWord(p+16)&~driverWord(p+12)))continue;
        if(latest>=0 && (int)(driverWord(p+4)-driverWord(out+4))<=0)continue;
        latest=k;for(int i=0;i<32;i++)out[i]=p[i];
    }
    return latest;
}
#ifdef TOUR_CARD43
#include "../card43/bank.h"
#endif
static void load19(int slot){
#ifdef TOUR_CARD43
    uses43=51;
#endif
    recoverParking23();
    u8 p[32];
    complete19=cleared19=twice19=stars19=points19=lastAward=0;
    rank27=rankNotice27=0;
    for(int i=0;i<16;i++)attempts19[i]=0;
    clearTune22();clearLoop27();
    if(!drivers[slot].used)return;
    activeModel22=drivers[slot].model;
    int k=latest19(slot,p);
    if(k<0)return;
    if(p[1]==3)readActive22(slot,k,drivers[slot].model);
    loadLoop27(p,slot,k);
    if(p[1]>=2){
        complete19=p[24];
        for(int i=0;i<16;i++)attempts19[i]=extra19(slot,k)[i];
    }
    points19=driverWord(p+8);cleared19=driverWord(p+12);
    twice19=driverWord(p+16);stars19=driverWord(p+20);
    rank27=readRank27(p[1],p[26],driverRank27(cleared19,loss19(30),loop27,stars19,FRESH_VS27));
#ifdef TOUR_CARD43
    readUses43(p);
    if(p[1]==3&&active22(slot,k)[16]!=activeModel22){
        if(restoreProgress43(slot,activeModel22,1)<0){fresh43();notice43=3;}
    }
#endif
}
static void erase19(int slot){
    forgetTune22(slot);clearLoop27();
    TOUCH72();
    for(int k=0;k<2;k++)progressAddress(slot,k)[0]=0;
    complete19=cleared19=twice19=stars19=points19=lastAward=0;
    rank27=rankNotice27=0;
    for(int i=0;i<16;i++)attempts19[i]=0;
}
static void save19(int slot){
    u8 p[32]={0};
    int k=latest19(slot,p);
    p[0]=0xa9;p[1]=3;p[2]=slot;p[3]=0;
    driverPutWord(p+4,driverWord(p+4)+1);
    driverPutWord(p+8,points19);driverPutWord(p+12,cleared19);
    driverPutWord(p+16,twice19);driverPutWord(p+20,stars19);
    driverPutWord(p+24,complete19);
    p[26]=storedRank27(rank27);
    volatile u8 *dst=progressAddress(slot,k==0);
    dst[0]=0;
    volatile u8 *extra=extra19(slot,k==0);
    for(int i=0;i<16;i++)extra[i]=attempts19[i];
    putActive22(slot,k==0);
    saveLoop27(p,slot,k==0);
#ifdef TOUR_CARD43
    setUses43(p,slot,k==0);
#endif
    driverPutWord(p+28,check19(p,extra,slot,k==0));
    for(int i=1;i<32;i++)dst[i]=p[i];
    dst[0]=p[0];
    TOUCH72();
}
#include "../loop27/action.h"
// Keep the original untruncated award for the visible results counter.
static int resultDelta27;
static void settle19(void){
    resultDelta27=0;
    grant22=tuneNone22();grantRows22=0;
    lastAward=0;rankNotice27=0;
    if(stage||mode19==QUICK||timedMode==FREE_DRIVE)return;
    int award;
    if(mode19==STREET){
        unsigned flag=1u<<enemy19;
        int count=1+!!(cleared19&flag)+!!(twice19&flag);
        award=legendAwardQ12(enemy19,count,rival.win>0,rival.goalGap);
        if(rival.win>0){twice19|=cleared19&flag;cleared19|=flag;}
        else if(loss19(enemy19)<15)attempts19[enemy19>>1]+=1u<<(4*(enemy19&1));
    }else if(mode19==CHALLENGE){
        award=buntaDelta(slot19,level19,rival.win>0,rival.goalGap);
        if(rival.win>0){
            if(level19<15)stars19+=1u<<(slot19*4);
            else complete19|=1u<<slot19;
        }
    }else{
#ifdef TOUR_PRECISION43
        award=taPoints(!timeUp,currentGate28(3),records26.prior[0],records26.prior[1],records26.prior[2]);
#else
        unsigned courseBest=rankCount?rankings[0].frames:0;
        award=taPoints(!timeUp,car.frames,courseBest,modelBest20(draft.model),drivers[driverIndex].best);
#endif
    }
    int previous=points19;
    points19=clamp(previous+award,0,999999999);
    lastAward=points19-previous;
    resultDelta27=award<0?lastAward:award;
    // The source checks the new counters once. Independent of the
    // points balance, equipment, result-page navigation and time attack.
    if(mode19==STREET||mode19==CHALLENGE){
        unsigned next=driverRank27(cleared19,loss19(30),loop27,stars19,FRESH_VS27);
        int starUp=mode19==CHALLENGE&&rival.win>0&&level19<15;
        rankNotice27=ranked27(&rank27,next,starUp);
    }
    prepareGrant22();
    save19(driverIndex);
}
