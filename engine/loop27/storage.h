#ifndef LEGEND_LOOP_STORAGE_27
#define LEGEND_LOOP_STORAGE_27
// An eligible run has already beaten rivals 0..29. Recover those 30 bits
// exactly, store rival 30 in bit 31 of the repeated-wins word, then keep
// all 16 bytes of loss counters. The previous run occupies 20 bytes.
// Bytes 21..31 of the existing active copy have room for the first 11.
// Each slot and copy owns 9 other bytes. The old V3 checksum still covers
// the full active copy, loop tag and a CRC of those nine external bytes.
enum { LOOP_TAIL27=GARAGE_DATA23+JOURNAL_SIZE23, LOOP_COPIES27=10 };
_Static_assert(LOOP_TAIL27+6*LOOP_COPIES27<=224+2*720,"history overlaps garage");
_Static_assert(0x7f40+32*5==0x7fe0 && 0x7fe0+3*LOOP_COPIES27<=32768,"history outside SRAM");
static u8 history27[20];
static unsigned archive27; // zero: no undo. Otherwise prior loop + 1 (1..8).
static int panel27,choice27;
static volatile u8 *historyByte27(int slot,int copy,int i){
    int key=2*slot+copy;
    if(i<6)return garageByte22(LOOP_TAIL27+key*6+i);
    return DRIVER_SRAM+0x7fe0+key*3+(i-6);
}
static unsigned historyCRC27(int slot,int copy){
    unsigned h=0xffff;
    for(int j=0;j<9;j++){
        h^=(unsigned)*historyByte27(slot,copy,j)<<8;
        for(int k=0;k<8;k++)h=((h<<1)^((h&32768)?0x1021:0))&65535;
    }
    return h;
}
static int hasLoop27(const u8 *p){
    return p[1]==3 && (p[3]&0xe0)==0x40 && (p[3]&7);
}
static int validLoop27(const u8 *p,int slot,int copy){
    if(!hasLoop27(p)||!(p[3]&8))return 1;
    return ((unsigned)p[25]|(unsigned)p[27]<<8)==historyCRC27(slot,copy);
}
static void clearLoop27(void){
    loop27=archive27=0;
    panel27=choice27=0;
}
static void loadLoop27(const u8 *p,int slot,int copy){
    if(!hasLoop27(p))return;
    loop27=p[3]&7;
    if(!(p[3]&8))return;
    archive27=(p[3]&16)?8:loop27;
    volatile const u8 *v=active22(slot,copy);
    for(int i=0;i<11;i++)history27[i]=v[21+i];
    for(int i=0;i<9;i++)history27[11+i]=*historyByte27(slot,copy,i);
}
static void saveLoop27(u8 *p,int slot,int copy){
    if(!loop27)return;
    p[3]=(u8)(0x40|loop27|(archive27?8:0)|(archive27==8?16:0));
    if(!archive27)return;
    volatile u8 *v=active22(slot,copy);
    for(int i=0;i<11;i++)v[21+i]=history27[i];
    for(int i=0;i<9;i++)*historyByte27(slot,copy,i)=history27[11+i];
    unsigned crc=historyCRC27(slot,copy);
    p[25]=(u8)crc;p[27]=(u8)(crc>>8); // p[26] belongs to driver rank.
}
// Original refreshOriginalLegendCardProgress tests all 30 wins, including
// the two extra Tsuchisaka opponents, but ANY battle with rival 30.
static int readyLoop27(void){
    return (cleared19&0x3fffffffu)==0x3fffffffu &&
           ((cleared19&(1u<<30)) || loss19(30));
}
static int undoLoop27(void){
    if(!archive27||cleared19)return 0;
    for(int i=0;i<15;i++)if(attempts19[i])return 0;
    return !loss19(30);
}
static int loopEntry27(void){return loop27||readyLoop27();}
#endif
