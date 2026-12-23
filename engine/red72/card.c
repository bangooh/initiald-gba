// Tour R72. Store the entire live driver card as one DRED06-style generation.
// No hardware SRAM writes. The polling code is borrowed IWRAM during synchronous IO.
#include "de.h"
#define INIT 2166136261u
#define MAGIC 0x32375254u
#define VERSION 1u
#define LENGTH 32768u
#define PREFIX 32u
#define LAST_SECTOR ((PREFIX+LENGTH-1)/4096)
#define ALL_END (PREFIX+LENGTH)
#define T0CTL IO(0x102)
#define T2 IO(0x108)
#define T2CTL IO(0x10a)
typedef struct {Header h[2];U mask;int bank;} View;
B mirror72[LENGTH] __attribute__((aligned(4)));
volatile U status72,device72,gen72,pages72,attempts72;
volatile int bank72;
volatile B dirty72,offline72;
static Header mounted;
static Page page;
static Kernel backup;
static Saved io;
static View left,right;
static void read_bank(U b){select_bank(b);(void)ONE(BUS);}
static U seed(const Header *h){return FNV((const B*)h+4,12,INIT);}
static int inspect(U b,Header *h){
    read_bank(b);
    COPY(BUS,(B*)h,sizeof *h);
    return h->magic==MAGIC&&h->version==VERSION&&h->len==LENGTH&&
        FNV(BUS+PREFIX,LENGTH,seed(h))==h->hash;
}
static void scan(View *v){
    int a=inspect(0,&v->h[0]),b=inspect(1,&v->h[1]);
    v->mask=a|(b<<1);
    U diff=v->h[1].gen-v->h[0].gen;
    v->bank=!a?(b?1:-1):(b&&diff&&diff<0x80000000u);
}
static NOC int stable(void){
    View *p=&left,*q=&right;
    scan(p);U valid=p->mask;
    for(int n=1;n<5;n++){
        scan(q);valid|=q->mask;
        STATUS=910;
        if(p->mask==valid&&q->mask==valid&&q->bank==p->bank){
            if(!COMPARE((V*)p->h,(const B*)q->h,sizeof p->h)){
                if(q!=&right)COPY((V*)q,(B*)&right,sizeof right);
                return 1;
            }
            STATUS=911;
        }
        View *t=p;p=q;q=t;
    }
    return 0;
}
static void remember(int b,const Header *h){
    COPY((V*)h,(B*)&mounted,sizeof mounted);
    bank72=b;gen72=h->gen;dirty72=0;STATUS=4;
}
static NOC int mount(void){
    if(!stable())return 0;
    int b=right.bank;
    if(b<0){
        // An interrupted very first record with a recognizable header is
        // distinguishable from an empty cartridge. Never erase on load.
        if(right.h[0].magic==MAGIC||right.h[1].magic==MAGIC){STATUS=912;return 0;}
        B empty=(right.h[0].magic==0&&right.h[1].magic==0)?0:255;
        for(U i=0;i<LENGTH;i++)mirror72[i]=empty;
        bank72=-1;gen72=0;dirty72=0;STATUS=1;return 1;
    }
    Header *h=right.h+b;
    for(int attempt=0;attempt<3;attempt++){
        read_bank(b);COPY(BUS+PREFIX,mirror72,LENGTH);
        if(FNV(mirror72,LENGTH,seed(h))==h->hash){
            remember(b,h);return 1;
        }
    }
    STATUS=913;return 0;
}
static U whole(U b){read_bank(b);return FNV(BUS,65536,INIT);}
static int same_page(U bank,U base,const B *src,U n){
    for(int i=0;i<2;i++){
        read_bank(bank);
        if(COMPARE(BUS+base,src,n))return 0;
    }
    return 1;
}
static int is_current(const Header *h){return !COMPARE((V*)&mounted,(const B*)h,sizeof mounted);}
static NOC int commit(void){
    if(!stable())return 0;
    int old=right.bank;
    // A previous failed acknowledgement may already have published this image.
    // Only accept the exact new generation with the intended bytes.
    if(old>=0&&old!=bank72&&right.h[old].gen==gen72+1&&
       (bank72<0||((right.mask&(1u<<bank72))&&is_current(right.h+bank72)))&&
       same_page(old,PREFIX,mirror72,LENGTH)){
        remember(old,right.h+old);return 1;
    }
    if(old!=bank72 || (old>=0&&!is_current(right.h+old))){STATUS=912;return 0;}
    U target=old==0,peer=whole(target^1);
    Header h={MAGIC,VERSION,LENGTH,gen72+1,0};
    h.hash=FNV(mirror72,LENGTH,seed(&h));
    U first=FNV(mirror72,4096-PREFIX,seed(&h));
    for(U sec=1;sec<=LAST_SECTOR;sec++){
        U base=sec*4096,n=ALL_END-base;
        if(n>4096)n=4096;
        B *src=mirror72+base-PREFIX;
        if(same_page(target,base,src,n))continue;
        if(n<4096){
            COPY(src,page.b,n);
            for(U i=n;i<4096;i++)page.b[i]=255;
            src=page.b;
        }
        if(!store_sector(target*16+sec,src))return 0;
        pages72++;
    }
    // A transient read error never triggers a rewrite of a verified body.
    U good=0;
    for(int attempt=0;attempt<5;attempt++){
        read_bank(target);(void)ONE(BUS+4095);
        if(FNV(BUS+4096,ALL_END-4096,first)==h.hash){if(++good==2)break;}
        else good=0;
    }
    if(good!=2){STATUS=good?925:922;return 0;}
    if(whole(target^1)!=peer){STATUS=923;return 0;}
    COPY((V*)&h,page.b,sizeof h);
    page.words[5]=page.words[6]=page.words[7]=~0u;
    COPY(mirror72,page.b+PREFIX,4096-PREFIX);
    if(FNV(page.b+PREFIX,4096-PREFIX,seed(&page.h))!=first){STATUS=914;return 0;}
    if(!store_sector(target*16,page.b))return 0;
    pages72++;
    for(int i=0;i<3;i++){
        Header check;
        if(!inspect(target,&check)||check.gen!=h.gen||check.hash!=h.hash){
            if(i){STATUS=915;return 0;}
        }else if(!i)break;
    }
    if(whole(target^1)!=peer){STATUS=924;return 0;}
    remember(target,&h);return 1;
}
// Raster DMA is stopped by the caller. Hold the sound sample clock and
// release Timer 2 for DRED06. Never run the mixer with its canvas borrowed.
int red72io(int writing){
    H sound=T0CTL;T0CTL=0;
    H timer=T2CTL;T2CTL=0;
    H count=T2;
    for(U i=0;i<KSIZE/4;i++){
        backup.u[i]=((volatile Kernel*)ACTIVE)->u[i];
        ((volatile Kernel*)ACTIVE)->u[i]=kimage[i];
    }
    STATUS=903;pages72=0;attempts72++;
    int ok=0;
    if(!writing){read_bank(1);read_bank(0);} // Establish both banks before the ID probe.
    if(start_io(&io)){
        ok=writing?commit():mount();
        select_bank(0);end_io(&io);
    }
    for(U i=0;i<KSIZE/4;i++)((volatile Kernel*)ACTIVE)->u[i]=backup.u[i];
    T2=count;T2CTL=timer;T2=0;
    T0CTL=sound;
    return ok;
}
