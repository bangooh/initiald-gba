#ifndef CARD_22_STORAGE_H
#define CARD_22_STORAGE_H
// The 32 bytes before every route except route zero are vacant. Zero's
// original best-time area stays intact. Progress V3 commits one of these
// records with its same-index progress+loss-counter copies as a single unit.
static volatile u8 *active22(int slot,int copy){
    return DRIVER_SRAM+(1+slot*2+copy)*0x700;
}
static unsigned tuneSeed22;
static int activeModel22;
static Offer22 grant22;
static int grantRows22,packagePick22,editCourse22;
static void clearTune22(void){
    Tune22 blankTune={0};
    tuning22=blankTune;
    grant22=tuneNone22();
    grantRows22=editCourse22=packagePick22=0;
    activeModel22=-1;
    tuneSeed22=1;
}
static void putActive22(int slot,int copy){
    volatile u8 *v=active22(slot,copy);
    const u8 *bytes=(const u8*)&tuning22;
    for(int i=0;i<16;i++)v[i]=bytes[i];
    v[16]=(u8)activeModel22;
    for(int j=0;j<4;j++)v[17+j]=(u8)(tuneSeed22>>(j*8));
    for(int j=21;j<32;j++)v[j]=0;
}
// Backups for cars parked on each driver card. Slots 11..17 have 224
// free prefix bytes. Akina Snow never has a separate rain variant. Its
// rain split, ranking and model-best ranges give 720 free bytes per route.
// Nothing here touches dry data or the global best, points or rival records.
static volatile u8 *garageByte22(int n){
    if(n<224)return DRIVER_SRAM+(11+(n>>5))*0x700+(n&31);
    n-=224;
    unsigned base=16*0x700;
    if(n>=720){base+=0x700;n-=720;}
    int off=n<192?0x20+n:n<384?0x240+n-192:n<496?0x370+n-384:
            n<608?0x470+n-496:0x690+n-608;
    return DRIVER_SRAM+base+off;
}
_Static_assert(5*35*9<=224+2*720,"tuning cache overflow");
_Static_assert(sizeof(Tune22)==16,"unexpected tuning ABI");
static u8 stamp22(const u8 *r,unsigned slot,unsigned model){
    unsigned h=0xa5u^(slot*35+model);
    for(int i=0;i<8;i++){
        h^=r[i];
        for(int k=0;k<8;k++)h=(h<<1)^((h&128)?7u:0u);
    }
    // Reserved nonzero commit value. Empty/erased records fail the magic too.
    return (u8)h?(u8)h:1;
}
#include "../card23/journal.h"
static void park22(int slot,int model){
    if((unsigned)slot>=5||!tuneValid22(&tuning22,model))return;
    const Tune22 *t=&tuning22;
    unsigned parts=0;
    for(int j=0;j<8;j++)parts|=(unsigned)t->parts[j]<<(3*j);
    u8 b[8]={(u8)(parts),(u8)(parts>>8),(u8)(parts>>16),
             (u8)(t->step|(t->flags<<6)),(u8)(t->optional|(t->cooldown<<6)),
             (u8)(t->level|(t->special<<7)),t->mask,
             (u8)(0xb0|t->package|((t->special&2)<<2))};
    recoverParking23();
    commitParking23(slot,model,b);
}
static Tune22 parked22(int slot,int model){
    Tune22 empty={0};
    if((unsigned)model>=35||(unsigned)slot>=5)return empty;
    u8 b[8];int start=(slot*35+model)*9;
    for(int j=0;j<8;j++)b[j]=*garageByte22(start+j);
    if((b[7]&240)!=0xb0||*garageByte22(start+8)!=stamp22(b,slot,model))return empty;
    Tune22 t={0};
    unsigned packed=b[0]|((unsigned)b[1]<<8)|((unsigned)b[2]<<16);
    for(int j=0;j<8;j++)t.parts[j]=(packed>>(3*j))&7;
    t.step=b[3]&63;t.flags=b[3]>>6;t.optional=b[4]&63;t.cooldown=b[4]>>6;
    t.level=b[5]&127;t.mask=b[6];t.package=b[7]&7;
    t.special=(b[5]>>7)|((b[7]>>2)&2);
    return tuneValid22(&t,model)?t:empty;
}
static void forgetTune22(int slot){
    recoverParking23();
    for(int j=0;j<35;j++)*garageByte22(9*(35*slot+j)+8)=0;
    clearTune22();
}
static void readActive22(int slot,int copy,int model){
    volatile const u8 *v=active22(slot,copy);
    u8 *bytes=(u8*)&tuning22;
    activeModel22=model;
    if(v[16]!=model){tuning22=parked22(slot,model);return;}
    for(int j=0;j<16;j++)bytes[j]=v[j];
    if(!tuneValid22(&tuning22,model)){tuning22=parked22(slot,model);return;}
    tuneSeed22=0;
    for(int j=0;j<4;j++)tuneSeed22|=(unsigned)v[17+j]<<(8*j);
}
static void prepareGrant22(void){
    unsigned balance=(unsigned)points19;
    grant22=tunePrepare22(&tuning22,activeModel22,balance,&tuneSeed22);
    grantRows22=0;
    if(grant22.kind==1||grant22.kind==2)
        grantRows22=tuneApply22(&tuning22,activeModel22,grant22.kind,&balance);
    points19=(int)balance;
}
#endif
