#ifndef GARAGE_JOURNAL23_H
#define GARAGE_JOURNAL23_H
// Redo one parked vehicle write. No existing offsets change. Byte 0 is
// committed after the intent checksum and cleared after the car's stamp.
// Reapplying a valid intent is safe at every step, including during repair.
enum { GARAGE_DATA23=5*35*9, JOURNAL_SIZE23=16, PENDING23=0xD3 };
_Static_assert(GARAGE_DATA23+JOURNAL_SIZE23<=224+2*720,"journal overflow");
static inline volatile u8 *journalByte23(int n){
    return garageByte22(GARAGE_DATA23+n);
}
#ifndef WRITE_GARAGE23
#define WRITE_GARAGE23(addr,value) (*(addr)=(u8)(value))
#endif
static unsigned intentHash23(const u8 *p){
    unsigned h=2166136261u;
    for(int i=1;i<12;i++)h=(h^p[i])*16777619u;
    return h;
}
static void finishParking23(const u8 *r){
    int offset=r[1]*9;
    WRITE_GARAGE23(garageByte22(offset+8),0);
    for(int i=0;i<8;i++)WRITE_GARAGE23(garageByte22(offset+i),r[3+i]);
    WRITE_GARAGE23(garageByte22(offset+8),r[11]);
    WRITE_GARAGE23(journalByte23(0),0);
    TOUCH72();
}
static void recoverParking23(void){
    if(*journalByte23(0)!=PENDING23)return;
    u8 r[JOURNAL_SIZE23];
    for(int i=1;i<JOURNAL_SIZE23;i++)r[i]=*journalByte23(i);
    if(r[1]>=175 || (r[1]^r[2])!=255 || (r[10]&240)!=0xb0 ||
       driverWord(r+12)!=intentHash23(r) ||
       stamp22(r+3,r[1]/35,r[1]%35)!=r[11])return;
    finishParking23(r);
}
static void commitParking23(int slot,int model,const u8 *bytes){
    u8 r[JOURNAL_SIZE23];
    r[1]=(u8)(slot*35+model);
    r[2]=(u8)~r[1];
    for(int i=0;i<8;i++)r[3+i]=bytes[i];
    r[11]=stamp22(bytes,slot,model);
    driverPutWord(r+12,intentHash23(r));
    WRITE_GARAGE23(journalByte23(0),0);
    TOUCH72();
    for(int i=1;i<JOURNAL_SIZE23;i++)WRITE_GARAGE23(journalByte23(i),r[i]);
    WRITE_GARAGE23(journalByte23(0),PENDING23);
    finishParking23(r);
}
#endif
