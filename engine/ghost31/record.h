#ifndef TOUR_GHOST31_RECORD_H
#define TOUR_GHOST31_RECORD_H
// Session-only personal Time Attack ghost. No title, SRAM, rendering or
// physics dependencies. Include after precision28/gate28.h (clock28).
// 1-based RUN ticks, Q12 unwrapped station/lateral, Q8 road-relative degrees.
enum { GHOST31_RING=817, GHOST31_BYTES=5*(GHOST31_RING+1),
       GHOST31_BLOCKS=(GHOST31_RING+15)/16 };
typedef struct {
    int s,x,body,lock;
    unsigned char brake,model,paint;
} GhostPose31;
typedef struct {
    unsigned char data[GHOST31_BYTES];
    unsigned finish6000,frames,seen,next;
    int s,x,body;
    unsigned short interval,step,write,factor,count;
    unsigned char saved,model,paint,key,newModel,newPaint,brake;
    signed char lock;
    unsigned char variable,origins[GHOST31_BLOCKS];
} GhostState31;
_Static_assert(sizeof(GhostState31)<=4200,"ghost EWRAM budget");
static GhostState31 ghost31;
typedef struct {
    int s,x,body,lock,brake;
} GhostCandidate31;
typedef struct __attribute__((__may_alias__)) {
    unsigned char knots[(GHOST31_BYTES+3)&~3u];
    GhostCandidate31 history[128];
    int score;
    unsigned best,index,failed,prior;
    unsigned char origins[GHOST31_BLOCKS];
} GhostWindow31;
enum { GHOST31_BUFFER=(GHOST31_BYTES+3)&~3u,
       GHOST31_SCRATCH=GHOST31_BUFFER+sizeof(GhostWindow31) };
_Static_assert(GHOST31_SCRATCH<=12000,"ghost scratch budget");


static void ghost31Forget(unsigned driver){
    GhostState31 *g=&ghost31;
    if(g->saved && (g->saved-1u)/36==driver)g->saved=0;
    if(g->key && (g->key-1u)/36==driver)g->key=0;
}
static int ghost31Available(void){
    return ghost31.key && ghost31.key==ghost31.saved;
}
// Call at EVERY reset, including other modes (enabled=0). The scratch
// region still holds menu art here and is not touched until RUN tick 1.
static void ghost31Begin(int enabled,unsigned driver,unsigned course,unsigned wet,
                         unsigned model,unsigned paint,unsigned budgetSeconds){
    GhostState31 *g=&ghost31;
    g->key=0;
    if(!enabled||driver>=5||course>=18||wet>1||model>=35||paint>=8||
       !budgetSeconds||budgetSeconds>1800)return;
    g->key=1+driver*36+course*2+wet;
    g->newModel=model;g->newPaint=paint;
    g->seen=g->write=0;g->factor=1;g->next=1;
    g->step=(budgetSeconds*60+GHOST31_RING-1)/GHOST31_RING;
}

// Exactly 40 bits per knot. Station Q4 (18), signed lateral Q4 (8),
// 1/256 revolution (8), lock + 8 (5), brake (1). No C bitfields or
// unaligned loads. Matching knots survive copying without requantization.
static void ghost31Pack(unsigned char *p,int s,int x,int body,int lock,int brake){
    unsigned a=((unsigned)(s+128)>>8) |
        (((unsigned)(x+128)&0xff00u)<<10);
    unsigned yaw=(unsigned)((body+720*256+180)/360)&255u;
    a|=yaw<<26;
    p[0]=a;p[1]=a>>8;p[2]=a>>16;p[3]=a>>24;
    p[4]=(yaw>>6)|((lock+8)<<2)|(brake<<7);
}

// Each 16-knot block has a 128 m reference bin. Retain 14 station
// bits modulo 1024 m and put a signed -6..+6 tick correction in the
// remaining four. The uniform stream survives a range or clock overrun.
// Use a 4-byte-aligned scratch area of GHOST31_SCRATCH bytes.
// During the interval after knot j, test one alternative per tick for
// knot j-1. Prefer points off the straight line between the previous
// selected and next regular pose. Penalize midpoint errors on both new
// spans and shifts far from the regular clock. The integer weights are
// a GBA recording heuristic. First/last, and incomplete windows, stay put.
static inline int ghost31Abs(int x){return x<0?-x:x;}
static void ghost31Adapt(GhostWindow31 *w,GhostState31 *g,unsigned frame){
    if(w->failed)return;
    GhostCandidate31 z={g->s,g->x,g->body,g->lock,g->brake};
    w->history[frame&127]=z;
    if(!w->index)return;
    unsigned i=w->index-1, d=g->step, end=1+(i+1)*d;
    int offset=(int)(frame-end)-6;
    if(offset>6)return;
    if(!i){w->prior=end-d;return;}
    unsigned candidate=(unsigned)((int)(end-d)+offset);
    const GhostCandidate31 *a=w->history+(w->prior&127),
        *b=w->history+(candidate&127), *c=w->history+(end&127);
    unsigned m=w->prior+candidate,n=candidate+end;
    const GhostCandidate31 *l=&w->history[(m>>1)&127],*ll=&w->history[((m+1)>>1)&127];
    const GhostCandidate31 *r=&w->history[(n>>1)&127],*rr=&w->history[((n+1)>>1)&127];
    int length=end-w->prior, t=candidate-w->prior;
    #define GS31_MID(k) (ghost31Abs(a->k+b->k-l->k-ll->k)+ghost31Abs(b->k+c->k-r->k-rr->k))
    #define GS31_LINE(k) ghost31Abs(length*(b->k-a->k)-t*(c->k-a->k))
    int score=GS31_LINE(body)+2*GS31_LINE(x)
             -16*(GS31_MID(body)+2*GS31_MID(x)+50*GS31_MID(lock)+2000*GS31_MID(brake))
             -32*30*offset*offset;
    #undef GS31_LINE
    #undef GS31_MID
    if(offset==-6||score>w->score){w->score=score;w->best=candidate;}
    if(offset!=6)return;
    w->prior=w->best;
    const GhostCandidate31 *v=&w->history[w->best&127];
    unsigned char *p=w->knots+i*5;
    unsigned origin=w->origins[i>>4]*2048;
    if(ghost31Abs(((v->s+128)>>8)-(int)origin)>=8192){w->failed=1;return;}
    ghost31Pack(p,v->s,v->x,v->body,v->lock,v->brake);
    unsigned bias=w->best-1-i*g->step;
    p[1]=(p[1]&63)|(bias<<6);
    p[2]=(p[2]&252)|((bias>>2)&3);
}

// Pass exactly one post-physics observation per RUN tick, including GOAL.
// Older PB data cannot be damaged by a restart, timeout or discontinuity.
static __attribute__((noinline)) void ghost31Record(unsigned char *scratch,
        unsigned frame,int s,int x,int body,int lock,int brake){
    GhostState31 *g=&ghost31;
    if(!g->key || !g->next)return;
    if(frame!=g->seen+1 || frame>108000 || (unsigned)s>=10240u*4096 ||
       (unsigned)x+32768u>=65408u || (unsigned)body+360*256u>720*256u ||
       (unsigned)lock+8u>16u){
        g->next=0;return; // invalidate capture without hiding a valid old PB
    }
    g->seen=frame;g->s=s;g->x=x;g->body=body;g->lock=lock;g->brake=!!brake;
    GhostWindow31 *w=(GhostWindow31 *)(scratch+GHOST31_BUFFER);
    if(frame==1)w->failed=g->step<14||g->step>20;
    if(frame!=g->next){
        if(g->factor==1)ghost31Adapt(w,g,frame);
        return;
    }
    if(frame-1==GHOST31_RING*(unsigned)g->step){
        // At most one coarse sample replaces a discarded one per tick.
        // An odd ring size makes *2 a permutation mod RING. At the first
        // overflow retained even indices are 0,2,...,816. The next kept
        // index is 818 (slot 1), then 820 (slot 3), etc. Repeating with
        // doubled stride is safe for unusually long untimed runs too.
        g->next+=g->step;g->step*=2;
        g->write=g->factor;g->factor*=2;
        return;
    }
    unsigned char *p=scratch+5*g->write;
    ghost31Pack(p,g->s,g->x,g->body,g->lock,g->brake);
    if(g->factor==1){
        w->index=g->write;
        unsigned char *q=w->knots+5*g->write;
        for(unsigned j=0;j<5;j++)q[j]=p[j];
        if(!w->failed){
            if(!(g->write&15))w->origins[g->write>>4]=(s+262144)>>19;
            unsigned origin=w->origins[g->write>>4]*2048;
            if(ghost31Abs(((s+128)>>8)-(int)origin)>=8192)w->failed=1;
            q[1]&=63;q[2]&=252;
        }
        ghost31Adapt(w,g,frame);
    }
    unsigned next=g->write+g->factor;
    g->write=next<GHOST31_RING?next:next-GHOST31_RING;
    g->next+=g->step;
}

// Only once, before lending the scratch back to the menu. completed must
// exclude retirement, time-up, truncated/partial runs and non-TA sessions.
// A private PB clock is independent of whether SRAM has an older, faster
// time without any trajectory. One different key evicts on valid finish.
static __attribute__((noinline)) int ghost31Finish(const unsigned char *scratch,
        unsigned frames,int goalQ12,unsigned finish6000,int completed){
    GhostState31 *g=&ghost31;
    unsigned key=g->key;g->key=0;
    if(!key||!g->next||!completed||frames!=g->seen||frames<2||goalQ12<=0||g->s!=goalQ12||
       !finish6000||finish6000>=10800000u||finish6000>clock28(frames)||
       finish6000+3u<clock28(frames-1)||
       (key==g->saved&&finish6000>=g->finish6000))return 0;
    unsigned n=1+(frames-2)/g->step; // regular knots strictly before GOAL
    if(n>GHOST31_RING)return 0;
    g->saved=0;
    const GhostWindow31 *w=(const GhostWindow31 *)(scratch+GHOST31_BUFFER);
    g->variable=g->factor==1&&!w->failed;
    if(g->variable){
        scratch=w->knots;
        for(unsigned i=0;i<=(n-1)/16;i++)g->origins[i]=w->origins[i];
    }
    g->count=n;
#ifdef GHOST31_COPY
    if(g->factor==1){
        // Optional aligned fast copy; the terminal pose replaces any pad.
        GHOST31_COPY(g->data,scratch,(n*5+3)&~3u);
    }else
#endif
    {
        unsigned slot=0;
        for(unsigned i=0;i<n;i++){
            for(unsigned j=0;j<5;j++)g->data[5*i+j]=scratch[5*slot+j];
            slot+=g->factor;
            if(slot>=GHOST31_RING)slot-=GHOST31_RING;
        }
    }
    ghost31Pack(g->data+5*n,g->s,g->x,g->body,g->lock,g->brake);
    g->model=g->newModel;g->paint=g->newPaint;
    g->finish6000=finish6000;g->frames=frames;g->interval=g->step;
    g->saved=key;
    return 1;
}
static inline unsigned ghost31Word(const unsigned char *p){
    return p[0]|(p[1]<<8)|(p[2]<<16)|((unsigned)p[3]<<24);
}
static inline unsigned ghost31Time(const GhostState31 *g,unsigned i){
    if(i==g->count)return (g->frames-1)*256;
    int offset=0;
    if(g->variable){
        const unsigned char *p=g->data+5*i;
        offset=(signed char)((p[1]>>2&48)|(p[2]<<6))>>4;
    }
    return (i*g->interval+offset)*256;
}
static inline int ghost31Station(const GhostState31 *g,unsigned i,unsigned word){
    if(!g->variable || i==g->count)return word&0x3ffff;
    unsigned base=g->origins[i>>4]*2048;
    return (int)base+(int)((word-base+8192u)&16383u)-8192;
}
// Q8 elapsed simulation ticks; callers gate visible phases. The origin and
// first tick share the first recorded pose (Native Replay::sample). At GOAL
// use the real shorter last interval and never extrapolate after the last
// observation. Pure clock queries remain stable on pause or repeated draws.
static __attribute__((noinline)) int ghost31At(unsigned tickQ8,GhostPose31 *out){
    const GhostState31 *g=&ghost31;
    if(!ghost31Available()||tickQ8>g->frames*256)return 0;
    unsigned t=tickQ8>256?tickQ8-256:0,last=(g->frames-1)*256;
    unsigned d=g->interval*256,i=(t==last?t-1:t)/d;
    // Every adaptive interval is at least 14 - 2*6 ticks long. The
    // nominal index can therefore be only one neighbor away.
    unsigned start=ghost31Time(g,i),end=ghost31Time(g,i+1);
    if(t<start){end=start;start=ghost31Time(g,--i);}
    else if(t>=end && t<last){start=end;++i;end=ghost31Time(g,i+1);}
    d=end-start;
    int q=(int)(((t-start)*4096+d/2)/d);
    const unsigned char *p=g->data+5*i;
    unsigned a=ghost31Word(p),b=ghost31Word(p+5);
    int sa=ghost31Station(g,i,a),sb=ghost31Station(g,i+1,b);
    int xa=(signed char)(a>>18),xb=(signed char)(b>>18);
    int ya=(signed char)((a>>26)|(p[4]<<6));
    int yb=(signed char)((b>>26)|(p[9]<<6));
    int la=((p[4]>>2)&31)-8,lb=((p[9]>>2)&31)-8;
    // GOAL and all course seam stations remain absolute, never lap-wrapped.
    out->s=sa*256+(((sb-sa)*q+8)>>4);
    out->x=xa*256+(((xb-xa)*q+8)>>4);
    int body=ya*360+(((signed char)(yb-ya)*360*q+2048)>>12);
    if(body>=46080)body-=92160;
    if(body< -46080)body+=92160;
    out->body=body;
    out->lock=la+(((lb-la)*q+2048)>>12);
    out->brake=p[q>=2048?9:4]>>7;
    out->model=g->model;out->paint=g->paint;
    return 1;
}
#endif
