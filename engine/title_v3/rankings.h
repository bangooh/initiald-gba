#ifndef TITLE_V3_RANKINGS_H
#define TITLE_V3_RANKINGS_H
#include "profiles.h"

// Separate tables by route and weather. Time of day and transmission
// describe a run, not a separate table. Keep names even after a slot is erased.
typedef struct {
    char name[6];
    u8 night, gearbox, paint, model, q43; // q43 reuses one padding byte
    unsigned frames;
} RankEntry;
enum {
    RANK_LIMIT=10, RANK_COMMIT=0xa7, RANK_HEADER=8, RANK_ROW=10,
    RANK_HASH=RANK_HEADER+RANK_LIMIT*RANK_ROW, RANK_BYTES=RANK_HASH+4
};
static RankEntry rankings[RANK_LIMIT];
static int rankCount;
#include "../garage/records.h"

// v1 used a full LE32 time and two paint bits, implying model 0. All valid
// times fit LE24. v2 uses the fourth byte for model, bit 5 for paint bit 2.
// Existing v1 rows therefore have a valid v2 encoding without modification.
static unsigned rankFrames20(const u8 *row){return driverWord(row)&0xffffffu;}
static unsigned rankPaint20(unsigned flags){return ((flags>>2)&3)|((flags>>3)&4);}

// Byte-wide SRAM snapshots at 0x300 and 0x400. Header: commit, version,
// count, reserved, sequence (LE32). Each row holds frames + model, five
// zero-padded glyphs, and a packed byte for gearbox, paint and time of day.
static volatile u8 *rankAddress(int copy){
    _Static_assert(RANK_BYTES<=0x70,"Dry and wet tables overlap");
    return DRIVER_SRAM+courseId*0x700+0x300+copy*0x100+(rainMode?0x70:0);
}
static unsigned rankChecksum(const u8 *r){
    unsigned hash=2166136261u;
    for(int i=1;i<RANK_HASH;i++)hash=(hash^r[i])*16777619u;
    return hash;
}
static int rankValid(const u8 *r){
    if(r[0]!=RANK_COMMIT||(r[1]!=1&&r[1]!=2)||r[2]<1||r[2]>RANK_LIMIT||r[3]||
       driverWord(r+RANK_HASH)!=rankChecksum(r))return 0;
    unsigned previous=3000;
    for(int i=0;i<r[2];i++){
        const u8 *row=r+RANK_HEADER+i*RANK_ROW;
        unsigned time=rankFrames20(row),flags=row[9],model=row[3];
        if(time<previous||time>=357900||!row[4]||(flags&3)>2||flags>=64)return 0;
        if(r[1]==1&&(model||flags>=32))return 0;
        if(model>=COUNT20||rankPaint20(flags)>=(unsigned)carsInfo20[model].colors)return 0;
        previous=time;
        int j=4;
        while(j<9&&driverLetter(row[j]))j++;
        while(j<9)if(row[j++])return 0;
    }
    return 1;
}
static int rankLatest(u8 records[2][RANK_BYTES]){
    int latest=-1;
    for(int copy=0;copy<2;copy++){
        volatile u8 *src=rankAddress(copy);
        u8 *r=records[copy];
        for(int i=0;i<RANK_BYTES;i++)r[i]=src[i];
        if(!rankValid(r))continue;
        if(latest<0)latest=copy;
        else{
            unsigned delta=driverWord(r+4)-driverWord(records[latest]+4);
            if(delta&&delta<0x80000000u)latest=copy;
        }
    }
    return latest;
}
static void decodeRankings(const u8 *r){
    rankCount=r?r[2]:0;
    for(int i=0;i<RANK_LIMIT;i++){
        RankEntry *e=&rankings[i];
        e->q43=27;
        if(i>=rankCount){
            e->frames=e->gearbox=e->paint=e->night=e->model=0;
            for(int j=0;j<6;j++)e->name[j]=0;
            continue;
        }
        const u8 *row=r+RANK_HEADER+i*RANK_ROW;
        e->frames=rankFrames20(row);e->model=row[3];
        for(int j=0;j<5;j++)e->name[j]=(char)row[4+j];
        e->name[5]=0;
        e->gearbox=row[9]&3;e->paint=rankPaint20(row[9]);e->night=(row[9]>>4)&1;
    }
}
#ifdef TOUR_PRECISION43
#include "../precision43/board.h"
#else
static void loadRankings(void){
    u8 records[2][RANK_BYTES];
    int latest=rankLatest(records);
    decodeRankings(latest<0?0:records[latest]);
}
static int addRanking(const Driver *driver,unsigned frames){
    if(!driver||driver->used!=1||driver->section||frames<3000||frames>=357900||
       (unsigned)driver->gearbox>2||(unsigned)driver->model>=COUNT20||
       (unsigned)driver->paint>=(unsigned)carsInfo20[driver->model].colors||
       (unsigned)driver->night>1||!driver->name[0])return 0;
    for(int i=0;i<5&&driver->name[i];i++)if(!driverLetter(driver->name[i]))return 0;
    u8 records[2][RANK_BYTES];
    int latest=rankLatest(records);
    int target=latest<0?0:latest^1;
    u8 *r=records[latest<0?0:latest];
    if(latest<0){
        for(int i=0;i<RANK_BYTES;i++)r[i]=0;
        r[0]=RANK_COMMIT;
    }
    // Migrate the legacy champion before it can be displaced. Model bests
    // also survive finishes outside the top ten, including a tenth-place tie.
    if(r[1]==1)storeBest20(0,rankFrames20(r+RANK_HEADER));
    storeBest20(driver->model,frames);
    r[1]=2;
    // Insert after existing ties. If tied with tenth, leave both copies intact.
    int place=0;
    while(place<r[2]&&rankFrames20(r+RANK_HEADER+place*RANK_ROW)<=frames)place++;
    if(place==RANK_LIMIT)return 0;
    if(r[2]<RANK_LIMIT)r[2]++;
    for(int i=r[2]-1;i>place;i--){
        u8 *dst=r+RANK_HEADER+i*RANK_ROW;
        for(int j=0;j<RANK_ROW;j++)dst[j]=dst[j-RANK_ROW];
    }
    u8 *row=r+RANK_HEADER+place*RANK_ROW;
    driverPutWord(row,frames|((unsigned)driver->model<<24));
    int j=0;
    for(;j<5&&driver->name[j];j++)row[4+j]=(u8)driver->name[j];
    for(;j<5;j++)row[4+j]=0;
    row[9]=(u8)(driver->gearbox|((driver->paint&3)<<2)|(driver->night<<4)|((driver->paint&4)<<3));
    driverPutWord(r+4,driverWord(r+4)+1u);
    driverPutWord(r+RANK_HASH,rankChecksum(r));
    if(!rankValid(r))return 0;
    volatile u8 *p=rankAddress(target);
    p[0]=0;
    for(int i=1;i<RANK_BYTES;i++)p[i]=r[i];
    p[0]=RANK_COMMIT;
    decodeRankings(r);
    return place+1;
}
#endif
#endif
