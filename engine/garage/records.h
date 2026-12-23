#ifndef TOUR_GARAGE_RECORDS_H
#define TOUR_GARAGE_RECORDS_H

// Global car records, one 112-byte bank per route/weather, spread across the
// four unused R19 SRAM ranges. Keep the existing rank, driver and split slots.
// 0..104: 35 x [19-bit frame count, 5 check bits]. 105..107: bank signature.
// 108..110: pending replacement. 111: commit byte with its model number.
enum { COUNT20=35, BANK20=112, MASK20=0x7ffff, TAG20=105, PENDING20=108 };
static volatile u8 *recordAddress20(int byte){
    int p=byte+(rainMode?BANK20:0);
    int off=p<32?0xe0+p:p<64?0x3e0+(p-32):p<96?0x4e0+(p-64):0x680+(p-96);
    return DRIVER_SRAM+courseId*0x700+off;
}
static unsigned packedTime20(int model,unsigned frames){
    // Fold all frame bits, the physical condition and the model into parity.
    unsigned x=frames^(frames>>5)^(frames>>10)^(frames>>15);
    x^=model^(model>>5)^(courseId*7)^(rainMode?0x15:0);
    return frames|((x&31)<<19);
}
static unsigned readTime20(int model,int pos){
    unsigned value=0;
    for(int j=0;j<3;j++)value|=(unsigned)*recordAddress20(pos+j)<<(8*j);
    unsigned frames=value&MASK20;
    return frames>=3000&&frames<357900&&packedTime20(model,frames)==value?frames:0;
}
static void writeTime20(int pos,unsigned packed){
    TOUCH72();
    for(int j=0;j<3;j++)*recordAddress20(pos+j)=(u8)(packed>>(8*j));
}
static int recordsPresent20(void){
    volatile u8 *tag=recordAddress20(TAG20);
    return tag[0]==0xca && tag[1]==0x20 && tag[2]==(u8)(0x40+2*courseId+rainMode);
}
static unsigned recordedBest20(int model){
    if(!recordsPresent20())return 0;
    if(*recordAddress20(111)==(0xc0|model)){
        unsigned pending=readTime20(model,PENDING20);
        if(pending)return pending;
    }
    return readTime20(model,model*3);
}
static unsigned modelBest20(int model){
    if((unsigned)model>=COUNT20)return 0;
    unsigned bestTime=recordedBest20(model);
    // An old v1 snapshot (all AE86) has no side table yet. The current top
    // ten can also recover a model entry if its individual check fails.
    for(int i=0;i<rankCount;i++)if(rankings[i].model==model){
        unsigned fromRank=rankings[i].frames;
        if(!bestTime||fromRank<bestTime)bestTime=fromRank;
        break;
    }
    return bestTime;
}
static void storeBest20(int model,unsigned frames){
    if((unsigned)model>=COUNT20||frames<3000||frames>=357900)return;
    volatile u8 *tag=recordAddress20(TAG20);
    volatile u8 *commit=recordAddress20(111);
    if(!recordsPresent20()){
        tag[0]=0;
        for(int i=0;i<TAG20;i++)*recordAddress20(i)=0;
        *commit=0;
        tag[1]=0x20;tag[2]=(u8)(0x40+2*courseId+rainMode);tag[0]=0xca;
    }else{
        // Finish an interrupted copy before reusing the pending slot.
        int previous=(int)*commit-0xc0;
        if((unsigned)previous<COUNT20){
            unsigned pending=readTime20(previous,PENDING20);
            if(pending)writeTime20(previous*3,packedTime20(previous,pending));
            *commit=0;
        }
    }
    unsigned oldTime=readTime20(model,model*3);
    if(oldTime&&oldTime<=frames)return;
    unsigned packed=packedTime20(model,frames);
    *commit=0;
    writeTime20(PENDING20,packed);
    *commit=(u8)(0xc0|model);
    writeTime20(model*3,packed);
    *commit=0;
}
#endif
