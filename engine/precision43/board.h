#ifndef TOUR_BOARD43_H
#define TOUR_BOARD43_H
// Two ordinary v2 snapshots of the same sorted board. Each stores half of
// the fractional timestamps in the low 25 bits of its generation. Moves
// are +16 then +32 in the high seven bits, including after wrap. A legacy
// increment by one, a cut between commits, or a bad checksum disables the
// extension. Both snapshots remain usable in the original v2 viewer.
#include "../precision28/gate28.h"
enum { FRAME43=27, SHIFT43=25, MASK43=(1u<<SHIFT43)-1u };
_Static_assert(RANK_LIMIT==10 && RANK_BYTES==112 && sizeof(RankEntry)==16,"v2 layout");
static unsigned elapsed43(unsigned frames,unsigned q){
    if(!frames)return 0;
    // Missing residue: don't claim a record over an earlier entry with
    // the same frame count. Only measured times may be displayed as GATE.
    if(q==FRAME43)return precise28(frames-1,0);
    return ((clock28(frames)>>2)-q)<<2;
}
static unsigned row43(int i){
    return elapsed43(rankings[i].frames,rankings[i].q43);
}
static unsigned bound43(unsigned frames){
    return (clock28(frames)>>2)-(clock28(frames-1)>>2);
}
static unsigned rankQ43(int model,unsigned frames){
    for(int i=0;i<rankCount;i++)
        if((model<0||rankings[i].model==model)&&rankings[i].frames==frames)
            return rankings[i].q43;
    return FRAME43;
}
static void decodeBoard43(u8 pair[2][RANK_BYTES],int last){
    const u8 *r=last<0?0:pair[last];
    decodeRankings(r);
    if(!rankCount)return;
    const u8 *p=pair[last^1];
    unsigned a=driverWord(p+4),b=driverWord(r+4);
    if(r[1]!=2 || p[1]!=2 ||
       ((b&~MASK43)-(a&~MASK43))!=0x40000000u || !rankValid(p)||p[2]!=rankCount)return;
    for(int k=RANK_HEADER;k<RANK_HASH;k++)if(r[k]!=p[k])return;
    unsigned longer=0,prev=0;
    for(int i=0;i<rankCount;i++){
        unsigned code=((i<5?a:b)>>(5*(i<5?i:i-5)))&31u;
        if(code>=28){
            longer|=1u<<i;
            code=code==28?0:code-4;
        }
        if(code!=FRAME43&&code>bound43(rankings[i].frames))goto invalid;
        rankings[i].q43=(u8)code;
        unsigned t=row43(i);
        if(t<prev)goto invalid;
        prev=t;
    }
    // A later frame at its very start can tie the preceding frame's end.
    // Restore native arrival order within each such tie, even though v2
    // requires nondecreasing frame counts on disk.
    for(int i=0;i<rankCount;i++)if((longer&(1u<<i))&&!rankings[i].q43){
        int j=i+1;
        while(j<rankCount&&rankings[j].frames==rankings[i].frames)j++;
        if(j>=rankCount||row43(j)!=row43(i))goto invalid;
        RankEntry keep=rankings[j];
        for(;j>i;j--)rankings[j]=rankings[j-1];
        rankings[i]=keep;
    }
    return;
invalid:
    decodeRankings(r);
}
static void loadRankings(void){
    u8 records[2][RANK_BYTES];
    int latest=rankLatest(records);
    decodeBoard43(records,latest);
}
static void writeBoard43(u8 *r,int target,unsigned seq){
    TOUCH72();
    driverPutWord(r+4,seq);
    driverPutWord(r+RANK_HASH,rankChecksum(r));
    volatile u8 *p=rankAddress(target);
    p[0]=0;
    for(int i=1;i<RANK_BYTES;i++)p[i]=r[i];
    p[0]=RANK_COMMIT;
}
static __attribute__((noinline)) int addRanking43(const Driver *driver,unsigned frames,unsigned lag){
    if(!driver||driver->used!=1||driver->section||frames<3000||frames>=357900||
       (unsigned)driver->gearbox>2||(unsigned)driver->model>=COUNT20||
       (unsigned)driver->paint>=(unsigned)carsInfo20[driver->model].colors||
       (unsigned)driver->night>1||!driver->name[0]||
       lag>clock28(frames)-clock28(frames-1))return 0;
    for(int i=0;i<5&&driver->name[i];i++)if(!driverLetter(driver->name[i]))return 0;
    u8 pair[2][RANK_BYTES];
    int last=rankLatest(pair);
    decodeBoard43(pair,last);
    if(last>=0&&pair[last][1]==1)storeBest20(0,rankings[0].frames);
    storeBest20(driver->model,frames);
    unsigned now=precise28(frames,lag);
    int place=0;
    while(place<rankCount&&row43(place)<=now)place++;
    if(place==RANK_LIMIT)return 0;
    if(rankCount<RANK_LIMIT)rankCount++;
    for(int i=rankCount-1;i>place;i--)rankings[i]=rankings[i-1];
    RankEntry *e=&rankings[place];
    e->frames=frames;e->model=driver->model;e->night=driver->night;
    e->paint=driver->paint;e->gearbox=driver->gearbox;
    e->q43=(u8)((clock28(frames)>>2)-(now>>2));
    int k=0;
    for(;k<5&&driver->name[k];k++)e->name[k]=driver->name[k];
    for(;k<6;k++)e->name[k]=0;
    u8 order[RANK_LIMIT];
    for(int i=0;i<rankCount;i++){
        int j=i;
        while(j&&rankings[order[j-1]].frames>rankings[i].frames){
            order[j]=order[j-1];--j;
        }
        order[j]=(u8)i;
    }
    int target=last<0?0:last^1;
    u8 *r=pair[target];
    for(int j=0;j<RANK_BYTES;j++)r[j]=0;
    r[0]=RANK_COMMIT;r[1]=2;r[2]=(u8)rankCount;
    unsigned seq=(last<0?0:driverWord(pair[last]+4))&~MASK43;
    unsigned stamps[2]={seq+0x20000000u,seq+0x60000000u};
    for(int i=0;i<rankCount;i++){
        const RankEntry *v=&rankings[order[i]];
        u8 *row=r+RANK_HEADER+i*RANK_ROW;
        driverPutWord(row,v->frames|((unsigned)v->model<<24));
        for(int j=0;j<5;j++)row[4+j]=(u8)v->name[j];
        row[9]=(u8)(v->gearbox|((v->paint&3)<<2)|(v->night<<4)|((v->paint&4)<<3));
        unsigned q=v->q43,dest=rankings[i].q43;
        // On a shared boundary q is 0, 25, 26 or FRAME. Four aliases
        // signal that a longer frame belongs at this output position.
        if(dest==FRAME43||dest==bound43(rankings[i].frames))q=q?q+4:28;
        stamps[i>=5]|=q<<(5*(i<5?i:i-5));
    }
    writeBoard43(r,target,stamps[0]);
    writeBoard43(r,target^1,stamps[1]);
    return place+1;
}
#endif
