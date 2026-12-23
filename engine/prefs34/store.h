#ifndef TOUR_PREFS34_STORE
#define TOUR_PREFS34_STORE
// Original frontend preferences use a host file for the race track and
// driver-card bytes 1184,1186,1188,1189 for the four cabinet settings.
// Keep the five cards and one global song in two 7-byte snapshots.
// 0x7df3..0x7dff follow the ten loop27 histories (a snow-only rain bank).
// 0x7ffe follows the ten loop27 tails. No 16/32-bit SRAM transactions.
_Static_assert(LOOP_TAIL27+6*LOOP_COPIES27==1651,"card settings overlap");
_Static_assert(0x7fe0+3*LOOP_COPIES27==0x7ffe,"tail overlap");
enum { GLOBAL_SONG34=5 };
typedef struct {unsigned flags,song,seq;} Save34;
static volatile u8 *addr34(int copy,int i){
    int pos=copy*7+i;
    return DRIVER_SRAM+(pos==13?0x7ffe:0x7df3+pos);
}
#ifndef SET_BYTE34
#define SET_BYTE34(dst,x) (*(dst)=(u8)(x))
#endif
static unsigned sum34(const u8 *p){
    unsigned v=0xad;
    for(int i=1;i<=5;i++){
        v^=p[i];
        for(int b=0;b<8;b++)v=(v<<1)^((v&128)?0x07:0);
    }
    return v&255;
}
static int current34(Save34 *s){
    int active=-1;*s=(Save34){0};
    for(int copy=0;copy<2;copy++){
        if(*addr34(copy,0)!=0x63)continue;
        u8 p[7];
        for(int i=1;i<=6;i++)p[i]=*addr34(copy,i);
        if(sum34(p)!=p[6])continue;
        unsigned word=(unsigned)p[1]|(unsigned)p[2]<<8|(unsigned)p[3]<<16|(unsigned)p[4]<<24;
        unsigned slot=word&0x3fffffffu,track=(word>>30)|((p[5]&3u)<<2),seq=p[5]>>2;
        if(track>=14)continue;
        int valid=1;
        for(int i=0;i<5;i++){
            unsigned v=slot>>(6*i);
            if((v&3)==3||(v&12)==12)valid=0;
        }
        if(!valid)continue;
        if(active>=0&&((seq-s->seq-1u)&63u)>=31u)continue;
        active=copy;*s=(Save34){slot,track,seq};
    }
    return active;
}
static unsigned getPref34(int slot){
    Save34 s;current34(&s);
    return slot==GLOBAL_SONG34?s.song:(s.flags>>(slot*6))&63;
}
static void putPref34(int slot,unsigned value){
    if((unsigned)slot>5u || (slot==GLOBAL_SONG34 ? value>13 : (value>63 || (value&3)==3 || (value&12)==12)))return;
    Save34 s;
    int copy=current34(&s)==0;
    if(slot==GLOBAL_SONG34){
        if(value==s.song)return;
        s.song=value;
    }else{
        int shift=slot*6;
        if(((s.flags>>shift)&63)==value)return;
        s.flags=(s.flags&~(63u<<shift))|(value<<shift);
    }
    u8 p[7]={0};
    unsigned word=s.flags|(s.song<<30);
    for(int i=0;i<4;i++)p[1+i]=(u8)(word>>(8*i));
    p[5]=(u8)((s.song>>2)|((s.seq+1)<<2));
    p[6]=(u8)sum34(p);
    SET_BYTE34(addr34(copy,0),0);
    for(int i=1;i<=6;i++)SET_BYTE34(addr34(copy,i),p[i]);
    SET_BYTE34(addr34(copy,0),0x63);
#ifdef TOUR_RED72
    TOUCH72();
#endif
}
#endif
