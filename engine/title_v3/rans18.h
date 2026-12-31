// Storage wrapper for unchanged R17 DPCM and 8-bit effect bytes.
// A table entry packs {symbol, intra-symbol index, frequency}. This is
// indexed directly in ROM. A stream begins with one aligned 32-bit state.
extern const u32 audioBank[];
enum { RANS_BITS=11, RANS_M=1<<RANS_BITS, RANS_INDEX=7*RANS_M };
typedef struct {
    const u8 *next;
    unsigned state,prev;
} ByteStream;
static ByteStream songStream;
static inline __attribute__((always_inline)) void ransBegin(ByteStream *s,unsigned key){
    const u32 *p=audioBank+(audioBank[RANS_INDEX+key]>>2);
    s->state=p[0];s->next=(const u8*)(p+1);s->prev=0;
}
static inline __attribute__((always_inline)) unsigned ransRead(ByteStream *s,unsigned table){
    u32 x=s->state;
    u32 entry=audioBank[table*RANS_M+(x&(RANS_M-1))];
    x=(entry&4095)*(x>>RANS_BITS)+((entry>>12)&4095);
    while(x<(1<<23))x=(x<<8)|*s->next++;
    s->state=x;
    return entry>>24;
}
#ifdef S31_AUDIO
static FAST void readPackets31(u8 *dst,unsigned index,int count,unsigned seedTable31){
#else
static FAST void readPackets(u8 *dst,unsigned index,int count){
    enum {seedTable31=4};
#endif
    ByteStream s=songStream;
    if(index!=~0u)ransBegin(&s,index);
    do{
        *dst++=ransRead(&s,seedTable31);
        s.prev=(s.prev+ransRead(&s,5))&255;
        *dst++=s.prev;
        unsigned last=0;
#pragma clang loop unroll(disable)
        for(int j=2;j<24;j++){
            last=ransRead(&s,last>>6);
            *dst++=last;
        }
    }while(--count);
    songStream=s;
}
#ifdef S31_AUDIO
// R24 and newer supplemental scores still carry absolute R18 seeds.
static inline void readPackets(u8 *dst,unsigned index,int count){
    readPackets31(dst,index,count,4);
}
#endif
// Two sequential voices. Decode as many bytes as needed, carrying state
// only across the contiguous in-block runs. Each clip and each 256-byte
// boundary has its own index. The engine requires variable-rate sampling.
typedef struct {
    ByteStream stream;
    unsigned nextSample,key;
} FxStream;
static FxStream channels[2];
static FAST unsigned mixSamples(i16 *out,int slot,unsigned id,unsigned pos,unsigned count){
    unsigned first=56+audioBank[RANS_INDEX+32+id];
    unsigned end=samples[id].length;
    FxStream a=channels[slot];
    do{
        unsigned key=first+(pos>>8);
        if(key!=a.key || pos!=a.nextSample){
            ransBegin(&a.stream,key);
            a.key=key;
            // Jump back to 0 (new effect/loop) or resume at a block start.
        }
        unsigned n=256-(pos&255);
        if(n>end-pos)n=end-pos;
        if(n>count)n=count;
        count-=n;pos+=n;
        a.nextSample=pos;
        if(pos==end)pos=0;
#if defined(__arm__) && !defined(__thumb__)
        // The index mask and table base are invariant across each run.
        // A normalized state >=2^23 divided by 2^11 and multiplied by
        // freq>=1 needs at most two renormalization bytes.
        unsigned x=a.stream.state,prev=a.stream.prev;
        const u8 *next=a.stream.next;
        __asm__ volatile(
            "1: and r4,%0,%6,lsr #1\n"
            "ldr r4,[%5,r4,lsl #2]\n"
            "mov %0,%0,lsr #11\n"
            "and r5,r4,%6\n"
            "and r6,%6,r4,lsr #12\n"
            "mla %0,r5,%0,r6\n"
            "cmp %0,#8388608\n"
            "ldrblo r5,[%1],#1\n"
            "orrlo %0,r5,%0,lsl #8\n"
            "cmplo %0,#8388608\n"
            "ldrblo r5,[%1],#1\n"
            "orrlo %0,r5,%0,lsl #8\n"
            "add %2,%2,r4,lsr #24\n"
            "ldrh r5,[%3]\n"
            "mov r4,%2,lsl #24\n"
            "add r5,r5,r4,asr #24\n"
            "strh r5,[%3],#2\n"
            "subs %4,%4,#1\n bne 1b"
            : "+&r"(x),"+&r"(next),"+&r"(prev),"+&r"(out),"+&r"(n)
            : "r"(audioBank+6*RANS_M),"r"(4095)
            : "r4","r5","r6","cc","memory");
        a.stream.state=x;a.stream.prev=prev;a.stream.next=next;
#else
#pragma clang loop unroll(disable)
        do{
            a.stream.prev+=ransRead(&a.stream,6);
            *out++ += (pcm8)a.stream.prev;
        }while(--n);
#endif
    }while(count);
    channels[slot]=a;
    return pos;
}
