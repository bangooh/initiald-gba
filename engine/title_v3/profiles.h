#ifndef TITLE_V3_PROFILES_H
#define TITLE_V3_PROFILES_H
#ifndef TOUCH72
#define TOUCH72() ((void)0)
#endif

typedef struct {
    char name[9];
    unsigned ticks, best;
    int used, gearbox, section, night, front, paint, model;
} Driver;
static Driver drivers[5];

// 0x100..0x23f in each route of the logical driver card.
// Each driver has two 32-byte records. An empty record is a versioned deletion.
#ifndef DRIVER_SRAM
#define DRIVER_SRAM ((volatile u8 *)0x0e000000u)
#endif
enum { DRIVER_COMMIT=0xd3, DRIVER_RECORD_BYTES=32 };

static unsigned driverWord(const u8 *p){
    return (unsigned)p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24;
}
static void driverPutWord(u8 *p,unsigned value){
    for(unsigned i=0;i<4;i++)p[i]=(u8)(value>>(8*i));
}
static unsigned driverChecksum(const u8 *r){
    unsigned hash=2166136261u;
    for(int i=1;i<28;i++)hash=(hash^r[i])*16777619u;
    return hash;
}
static int driverLetter(int c){
    return (c>='A' && c<='Z') || (c>='0' && c<='9') || c==' ' || c=='-' || c=='.';
}
static int driverValid(const u8 *r,int index){
    if(r[0]!=DRIVER_COMMIT || (r[1]!=1 && r[1]!=2) || r[2]!=index || driverWord(r+28)!=driverChecksum(r))return 0;
    // Byte 3 is the present flag. Bytes 4..15 hold sequence, play ticks and best.
    // The name is padded to 8 bytes. Byte 24 is paint:gearbox in two nibbles.
    // Old records have a zero high nibble, which selects the white finish.
    if(!r[3]){
        for(int i=8;i<28;i++)if(r[i])return 0;
        return 1;
    }
    unsigned time=driverWord(r+12);
    // V1 was always a Trueno. V2 stores the model in unused byte 26 bits.
    unsigned model=r[26]>>1;
    if(r[3]!=1 || !r[16] || (r[24]&15)>2 || r[25]>4 || r[27]>1)return 0;
    if((r[1]==1&&model) || model>=35 || (r[24]>>4)>=carsInfo20[model].colors)return 0;
    if(time && (time<3000 || time>=357900))return 0;
    int i=16;
    while(i<24 && driverLetter(r[i]))i++;
    while(i<24)if(r[i++])return 0;
    return 1;
}
static volatile u8 *driverAddress(int index,int copy){
    return DRIVER_SRAM+courseId*0x700+0x100+(2*index+copy)*DRIVER_RECORD_BYTES;
}
static int driverLatest(int index,u8 records[2][DRIVER_RECORD_BYTES]){
    int latest=-1;
    for(int copy=0;copy<2;copy++){
        volatile u8 *p=driverAddress(index,copy);
        u8 *r=records[copy];
        for(int i=0;i<DRIVER_RECORD_BYTES;i++)r[i]=p[i];
        if(!driverValid(r,index))continue;
        if(latest<0)latest=copy;
        else{
            unsigned delta=driverWord(r+4)-driverWord(records[latest]+4);
            if(delta && delta<0x80000000u)latest=copy;
        }
    }
    return latest;
}
#ifdef TOUR_CARD43
#include "../card43/rows.h"
#endif
static void resetDriverFields(Driver *d){
    for(int i=0;i<9;i++)d->name[i]=0;
    d->ticks=d->best=0;
    d->used=d->gearbox=d->section=d->night=d->front=d->paint=d->model=0;
}
static void loadDrivers(void){
    u8 records[2][DRIVER_RECORD_BYTES];
    for(int index=0;index<5;index++){
        Driver *d=&drivers[index];
        resetDriverFields(d);
        int latest=driverLatest(index,records);
        if(latest<0 || !records[latest][3])continue;
        const u8 *r=records[latest];
        d->used=1;
        d->ticks=driverWord(r+8);
        d->best=driverWord(r+12);
        for(int i=0;i<8;i++)d->name[i]=(char)r[16+i];
        d->gearbox=r[24]&15;d->paint=r[24]>>4;
        d->section=r[25];d->night=r[26]&1;d->model=r[26]>>1;d->front=r[27];
    }
}
static void storeDriver(int index){
    if((unsigned)index>=5)return;
    u8 records[2][DRIVER_RECORD_BYTES];
    int latest=driverLatest(index,records);
    int target=latest<0?0:latest^1;
    const Driver *d=&drivers[index];
    u8 *r=records[target];
    r[0]=DRIVER_COMMIT;r[1]=2;r[2]=(u8)index;r[3]=d->used?1:0;
    driverPutWord(r+4,latest<0?1:driverWord(records[latest]+4)+1u);
    for(int i=8;i<28;i++)r[i]=0;
    if(d->used){
        if((unsigned)d->gearbox>2 || (unsigned)d->model>=35 || (unsigned)d->paint>=carsInfo20[d->model].colors || (unsigned)d->section>4 ||
           (unsigned)d->night>1 || (unsigned)d->front>1)return;
        driverPutWord(r+8,d->ticks);
        driverPutWord(r+12,d->best);
        for(int i=0;i<8 && d->name[i];i++)r[16+i]=(u8)d->name[i];
        r[24]=(u8)((d->paint<<4)|d->gearbox);
        r[25]=(u8)d->section;r[26]=(u8)(d->night|(d->model<<1));r[27]=(u8)d->front;
    }
#ifdef TOUR_CARD43
    if(courseId&&d->used){
        u8 data[10];
        if(readRow43(index,2*(courseId-1)+target,data))putBody43(r,data);
    }
#endif
    driverPutWord(r+28,driverChecksum(r));
    if(!driverValid(r,index))return;
    // Keep the latest valid copy intact until the final single-byte commit.
    volatile u8 *p=driverAddress(index,target);
    p[0]=0;
    for(int i=1;i<DRIVER_RECORD_BYTES;i++)p[i]=r[i];
    p[0]=DRIVER_COMMIT;
    TOUCH72();
}
static void clearDriver(int index){
    if((unsigned)index>=5)return;
    resetDriverFields(&drivers[index]);
    storeDriver(index);
#ifdef TOUR_CARD43
    // Wipe both copies even on route zero, which contains the global name.
    // Never leave a stale identity behind the new tombstone on this card.
    storeDriver(index);
#endif
}
#endif
