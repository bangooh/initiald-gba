// Two independent, alternating ten-byte entries. Recreate the exact symbols
// using the committed route, car, transmission, clock and immutable name.
static int entries43(int slot,u8 data[2][10]){
    int n=-1;
    for(int i=0;i<2;i++){
        u8 *b=data[i];
        if(!readRow43(slot,24+i,b)||b[7]!=0x43||b[4]>=72||b[5]>=70||
           (hashRows43(b,8)&65535)!=(unsigned)(b[8]|b[9]<<8)){
            b[7]=0;continue;
        }
        if(n<0||(signed char)(b[6]-data[n][6])>0)n=i;
    }
    return n;
}
static __attribute__((noinline)) void remember43(void){
    u8 pair[2][10];
    int n=entries43(driverIndex,pair);
    int dst=n==0;
    u8 *b=pair[dst];
    driverPutWord(b,currentGate28(3));
    b[4]=courseId*4+2*rainMode+night;b[5]=2*draft.model+!!car.manual;
    b[6]=n<0?1:pair[n][6]+1;b[7]=0x43;
    unsigned crc=hashRows43(b,8);b[8]=crc;b[9]=crc>>8;
    putRow43(driverIndex,24+dst,b);
}
static __attribute__((noinline)) void codes43(void){
    int slot=driverIndex;
    u8 pair[2][10];
    int n=entries43(slot,pair);
    fillBox(0,0,240,160,NAVY);ribbon(0,0,236,22,SEA);
    textRun(7,5,"RECORD CODES",DISPLAY_FACE,TEXT);
    rightText(230,9,drivers[slot].name,NORMAL,ICE);
    if(n<0)centerText(120,74,"NO OFFLINE RECORD",HEAVY,GOLD);
    else{
        unpack34(9,objectImage);unpack34(10,objectImage+SYMBOL_BYTES34/2);
        for(int j=0;j<2;j++){
            const u8 *b=pair[n^j];u8 code[14];
            unsigned ticks=driverWord(b),id=b[4]>>2,model=b[5]>>1;
            if(!b[7]||!record34(code,id,(b[4]>>1)&1,b[4]&1,ticks,model,b[5]&1,drivers[slot].name))continue;
            int y=29+55*j;
            char time[12];taMillis28(time,ticks/6);
            textRun(10,y,tour[id].name,HEAVY,GOLD);
            rightText(229,y,time,HEAVY,TEXT);
            textRun(10,y+12,tour[id].direction,SMALL,ICE);
            centerText(120,y+12,id>=16?"SNOW":b[4]&2?"RAIN":"DRY",SMALL,ICE);
            rightText(229,y+12,carsInfo20[model].code,SMALL,ICE);
            fillBox(9,y+22,222,19,0);
            for(int i=0;i<14;i++){
                const u8 *src=objectImage+code[i]*9*8*14+i;
                for(int line=0;line<9;line++)for(int x=0;x<8;x++){
                    screen[(y+27+line)*240+slot34[i]+x]=palette34[*src];src+=14;
                }
            }
        }
    }
    keyPrompt(10,146,"B","RECORDS",EDGE);
}
