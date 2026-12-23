#ifndef TOUR_LINK29_H
#define TOUR_LINK29_H

/* Two cartridges, GBA SIO MULTI, 115200 bit/s. Timer 2 must already be
 * counting CPU/64 (Tour's TICK). Serial IF is polled with IE.SIO disabled.
 * No writes to IME, IE, timers, DMA or other IF bits. Call linkOpen29 once
 * on entry, linkFrame29 once per VBlank at lines 160..162 on both consoles
 * and linkClose29 when leaving. linkPort29 is 0 for master and 1 for peer,
 * reliable after negotiation. Both machines pass the same word count (1..6)
 * each tick. tx and rx can alias. Only result 1 commits a packet to rx.
 *
 * 0 = waiting / two HELLO ticks, 1 = exchanged, -1 = fault. On -1 stop
 * advancing the simulation and explicitly close/reopen for a fresh session.
 */
#define IO29(n) (*(volatile unsigned short *)(0x04000000u+(n)))
#define CLK29 IO29(0x108)
#define CNT29 IO29(0x128)
#define SEND29 IO29(0x12a)
#define IF29 IO29(0x202)
static struct {
    int state, port;
    unsigned seq;
} wire29;

static void linkClose29(void) {
    IO29(0x134)=0x8000;
    CNT29=0;
    IF29=0x80;
    wire29.state=-1;
}
static void linkOpen29(void) {
    linkClose29();
    IO29(0x134)=0;
    CNT29=0x6003;
    SEND29=0xffff;
    wire29.state=0;
    wire29.seq=0;
}
static int linkPort29(void) {
    return wire29.state==2 ? wire29.port : (CNT29>>2)&1;
}

/* CRC-16/CCITT over payload words, high byte first. The packet header is
 * the seed, so opposite directions and consecutive ticks use distinct CRCs. */
static inline unsigned crcByte29(unsigned crc,unsigned data) {
    unsigned x=(crc>>8)^data;
    x^=x>>4;
    return (unsigned short)((crc<<8)^(x<<12)^(x<<5)^x);
}
static inline unsigned crcWord29(unsigned crc,unsigned data) {
    return crcByte29(crcByte29(crc,data>>8),data&255);
}
static int fault29(void) {
    SEND29=0xffff;
    wire29.state=-1;
    return -1;
}
/* First slot has a longer master guard to cover a two-line entry skew.
 * Subsequent words share the previous serial completion as the timebase.
 * Bounds also prevent a hang if the caller stops Timer 2 mid-transaction. */
static __attribute__((noinline)) int linkWord29(int port,unsigned value,unsigned guard) {
    unsigned short start=CLK29;
    IF29=0x80;
    SEND29=(unsigned short)value;
    if (!port) {
        unsigned spins=2048;
        while ((unsigned short)(CLK29-start)<guard) if (!--spins) return -1;
        if ((CNT29&0xcc)!=8) return -1;
        CNT29=0x6083;
    }
    // In asynchronous mode only the master waits for its own VBlank.
    // P1 keeps the first slot open through a full peer display period.
#ifdef TOUR_ASYNC30
    unsigned listen=port && guard>=64;
    unsigned limit=listen ? 4920 : guard+225;
    unsigned spins=listen ? 32768 : 2048;
#else
    unsigned limit=guard+225;
    unsigned spins=2048;
#endif
    while (!(IF29&0x80)) {
        if ((unsigned short)(CLK29-start)>limit || !--spins) return -1;
    }
    unsigned lo=IO29(0x120), hi=IO29(0x122);
    unsigned flags=CNT29;
    IF29=0x80;
    if ((flags&0xfc)!=(port?0x1c:8) || (port?hi:lo)!=value ||
            IO29(0x124)!=0xffff || IO29(0x126)!=0xffff) return -1;
    return (int)(port?lo:hi);
}
static int linkFrame29(const unsigned short *tx,unsigned short *rx,int words) {
    if (wire29.state<0 || words<1 || words>6 || !tx || !rx ||
            (IO29(0x10a)&0x87)!=0x81) return fault29();
    int port=linkPort29();
    if ((CNT29&0xc8)!=8) {
        if (wire29.state==2) return fault29();
        if (CNT29&0xc0) linkOpen29();
        wire29.state=0;
        return 0;
    }
    if (wire29.state<2) {
        unsigned hello=0xd7a0u|(port<<3)|words;
        int other=linkWord29(port,hello|(wire29.state<<4),125);
        SEND29=0xffff;
        if (other<0 || ((unsigned)other&0xffe8)!=((hello^8)&0xffe8)) {
            if (other<0) linkOpen29();
            wire29.state=0;
            return 0;
        }
        if ((other&7)!=words) return fault29();
        wire29.port=port;
        wire29.state=wire29.state==1 && (other&16) ? 2 : 1;
        return 0;
    }
    unsigned header=0xa000u|(port<<11)|(words<<8)|wire29.seq;
    if (linkWord29(port,header,70)!=(int)(header^0x800)) return fault29();
    unsigned sent=header, received=header^0x800;
    unsigned short tmp[6];
    for (int i=0;i<words;i++) {
        unsigned data=tx[i];
        int other=linkWord29(port,data,12);
        if (other<0) return fault29();
        tmp[i]=(unsigned short)other;
        sent=crcWord29(sent,data);
        received=crcWord29(received,(unsigned)other);
    }
    // Bind the peer's data into the outgoing check too. A bad payload
    // on just one receiver now invalidates both packets in this tick.
    unsigned trailer=crcWord29(crcWord29(0xffff,sent),received);
    if (linkWord29(port,trailer,12)!=(int)crcWord29(crcWord29(0xffff,received),sent)) return fault29();
    SEND29=0xffff;
    wire29.seq=(wire29.seq+1)&255;
    for (int i=0;i<words;i++) rx[i]=tmp[i];
    return 1;
}
#undef IO29
#undef CLK29
#undef CNT29
#undef SEND29
#undef IF29
#endif
