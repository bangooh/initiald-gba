// R43. Only route zero owns the global profile. Every other route's
// 32-byte records keep the original version, commit, PB, sequence and hash.
// Their redundant metadata carries 10 bytes, readable by the old validator.
// No record on route zero, no rank, no split, no garage bank is repurposed.
#ifndef TOUR_ROWS43
#define TOUR_ROWS43
static int carrier43(const u8 *p){
    return p[1]==2 && p[3]==1 && p[24]==2 && p[25]<4 && p[26]<64 && p[27]==1 && p[23];
}
static void readBody43(const volatile u8 *src,u8 *p){
    for(int i=0;i<32;i++)p[i]=src[i];
}
static __attribute__((noinline)) int readRow43(int slot,int row,u8 *data){
    u8 p[32];
    readBody43(DRIVER_SRAM+(row/2+1)*0x700+0x100+(slot*2+(row&1))*32,p);
    // Reading a payload is independent of its PB transaction. The enclosing
    // record validates it with its own checksum before using it.
    if(!carrier43(p))return 0;
    for(int i=0;i<4;i++)data[i]=p[8+i];
    unsigned bits=0,n=0,j=4;
    for(int i=0;i<8;i++){
        int c=p[16+i],d=c>='A'&&c<='Z'?c-'A':c>='0'&&c<='5'?c-'0'+26:32;
        if(d==32)return 0;
        bits|=(unsigned)d<<n;n+=5;
        if(n>=8){data[j++]=(u8)bits;bits>>=8;n-=8;}
    }
    data[9]=p[25]|p[26]<<2;
    return 1;
}
#ifndef WRITE43
#define WRITE43(address,value) (*(address)=(value))
#endif
static void publish43(volatile u8 *dest,const u8 *p){
    WRITE43(dest,0);
    for(int j=1;j<32;j++)WRITE43(dest+j,p[j]);
    WRITE43(dest,DRIVER_COMMIT);
    TOUCH72();
}
static void putBody43(u8 *p,const u8 *data){
    for(int i=0;i<4;i++)p[i+8]=data[i];
    unsigned bits=0,n=0,j=4;
    for(int i=0;i<8;i++){
        if(n<5){bits|=(unsigned)data[j++]<<n;n+=8;}
        int v=bits&31;
        p[16+i]=v<26?'A'+v:'0'+v-26;
        bits>>=5;n-=5;
    }
    p[24]=2;p[25]=data[9]&3;p[26]=data[9]>>2;p[27]=1;
}
static __attribute__((noinline)) void putRow43(int slot,int row,const u8 *data){
    int id=courseId,side=row&1;
    courseId=1+row/2;
    u8 pair[2][32];
    int n=driverLatest(slot,pair);
    unsigned pb=n<0?0:driverWord(pair[n]+12);
    unsigned serial=n<0?0:driverWord(pair[n]+4);
    // Always retain the latest PB on the opposite side before taking
    // this side offline. Preserve the other side's payload as well.
    if(n<0 || (n==side&&(!driverValid(pair[n^1],slot)||driverWord(pair[n^1]+12)!=pb))){
        u8 *q=pair[side^1];
        if(!carrier43(q)||!driverValid(q,slot)){
            for(int i=0;i<32;i++)q[i]=0;
            q[16]='A';
        }
        q[0]=DRIVER_COMMIT;q[1]=2;q[2]=slot;q[3]=1;
        driverPutWord(q+4,++serial);driverPutWord(q+12,pb);
        driverPutWord(q+28,driverChecksum(q));
        publish43(driverAddress(slot,side^1),q);
    }
    u8 *p=pair[side];
    p[0]=DRIVER_COMMIT;p[1]=2;p[2]=slot;p[3]=1;
    driverPutWord(p+4,serial+1);driverPutWord(p+12,pb);
    putBody43(p,data);driverPutWord(p+28,driverChecksum(p));
    publish43(driverAddress(slot,side),p);
    courseId=id;
}
static unsigned hashRows43(const u8 *p,int n){
    unsigned h=0x34475254;
    while(n--)h=(h^*p++)*16777619u;
    return h^(h>>16);
}
#endif
