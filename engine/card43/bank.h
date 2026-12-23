// 4 x 60 bytes (24 rows). Includes the full reversible loop state.
// A parked record is written only for the active model, while its complete
// live state still exists in the two V3 copies. The next car stays parked
// until it too is active, so switching never requires an in-place swap.
static u8 uses43,accepted43,notice43,codePage43;
static void fresh43(void){
    points19=cleared19=twice19=stars19=complete19=lastAward=rank27=rankNotice27=0;
    for(int i=0;i<16;i++)attempts19[i]=0;
    clearLoop27();uses43=51;
}
static int locate43(int slot,int model,int *vacant){
    int empty=-1;
    for(int k=0;k<4;k++){
        u8 id[10];
        if(!readRow43(slot,6*k,id)||id[0]!=0xc3){if(empty<0)empty=k;continue;}
        if(id[1]==model)return k;
    }
    if(vacant)*vacant=empty;
    return -1;
}
static __attribute__((noinline)) int unfold43(int slot,int k,u8 b[60]){
    for(int i=0;i<6;i++)if(!readRow43(slot,k*6+i,b+10*i))return 0;
    return b[0]==0xc3 && b[1]<35 && b[2]<=51 && b[3]<=30 &&
           driverWord(b+4)<=999999999u && !(driverWord(b+8)>>31) &&
           !(driverWord(b+12)&~driverWord(b+8)) && (b[21]>>4)<=8 &&
           (b[21]&15)<8 && (hashRows43(b,58)&65535)==(unsigned)(b[58]|b[59]<<8);
}
static __attribute__((noinline)) int parkProgress43(int slot,int model){
    int empty=-1,k=locate43(slot,model,&empty);
    if(k<0)k=empty;
    if(k<0)return 0;
    u8 b[60]={0xc3,model,uses43,rank27};
    driverPutWord(b+4,points19);driverPutWord(b+8,cleared19);
    driverPutWord(b+12,twice19);driverPutWord(b+16,stars19);
    b[20]=complete19;b[21]=loop27|(archive27<<4);
    for(int j=0;j<16;j++)b[22+j]=attempts19[j];
    if(archive27)for(int j=0;j<20;j++)b[38+j]=history27[j];
    unsigned crc=hashRows43(b,58);b[58]=crc;b[59]=crc>>8;
    for(int i=5;i>=0;i--)putRow43(slot,k*6+i,b+10*i);
    return unfold43(slot,k,b)&&b[1]==model;
}
static __attribute__((noinline)) int restoreProgress43(int slot,int model,int apply){
    int k=locate43(slot,model,0);
    if(k<0){if(apply)fresh43();return 51;}
    u8 b[60];
    if(!unfold43(slot,k,b)||b[1]!=model)return -1;
    if(apply){
        fresh43();uses43=b[2];rank27=b[3];
        points19=driverWord(b+4);cleared19=driverWord(b+8);
        twice19=driverWord(b+12);stars19=driverWord(b+16);
        complete19=b[20];loop27=b[21]&15;archive27=b[21]>>4;
        for(int j=0;j<16;j++)attempts19[j]=b[22+j];
        if(archive27)for(int j=0;j<20;j++)history27[j]=b[38+j];
    }
    return b[2];
}
// No new V3 address. Keep all old validation constraints. Legacy copies
// have no tag, hence get a fresh local play allowance on first acceptance.
static void readUses43(const u8 *p){
    unsigned v=!loop27?p[3]:!archive27?p[25]:((history27[19]&240)|(attempts19[15]>>4));
    if(archive27)history27[19]&=15;
    attempts19[15]&=15;
    uses43=v>=128&&v<=179?v-128:51;
}
static void setUses43(u8 *p,int slot,int k){
    u8 v=128|uses43;
    if(!loop27)p[3]=v;
    else if(!archive27)p[25]=v;
    else {
        extra19(slot,k)[15]=(attempts19[15]&15)|(v<<4);
        *historyByte27(slot,k,8)=(history27[19]&15)|(v&240);
        unsigned h=historyCRC27(slot,k);
        p[25]=h;p[27]=h>>8;
    }
}
