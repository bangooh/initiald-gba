#ifndef COURSE_CLEAR_CARD_25
#define COURSE_CLEAR_CARD_25
#include "graphics.h"
// Mode 3 plus 4bpp, 1D 64x32 objects. Pictures and words share the
// same 4-bit RLE. There are two words, each drawn in four positions.
typedef struct {const u8 *src; unsigned n; int left,value;} ClearReader25;
static inline unsigned clearNibble25(ClearReader25 *r){
    unsigned x=r->n++;
    return (r->src[x>>1]>>((x&1)*4))&15;
}
static inline unsigned clearRead25(ClearReader25 *r){
    if(r->left){r->left--;return r->value;}
    unsigned x=clearNibble25(r);
    if(x!=15)return x;
    r->value=clearNibble25(r);r->left=clearNibble25(r)+3;
    return r->value;
}
static void clearPhoto25(int c){
    ClearReader25 r={clearImages25+clearPhotos25[c].offset,0,0,0};
    const u16 *pal=clearPhotos25[c].pal;
    for(int y=0;y<160;y++){
        u16 *p=screen+240*y;
        for(int i=0;i<13;i++)p[i]=p[227+i]=0;
        for(int i=13;i<227;i++)p[i]=pal[clearRead25(&r)];
        if((y&7)==7)audioPump(1);
    }
}
#ifndef CLEAR_HOST_25
#define CLEAR_OAM_25 ((volatile u16*)0x07000000u)
#define CLEAR_PAL_25 ((volatile u16*)0x05000200u)
// Offsets 0..1055 are used by menuMix24 and clearAux25. Preserve
// the old OAM (1 KiB), OBJ palettes 0..7 and OBJ tiles 512..703.
#define CLEAR_BACKUP_25 ((u16*)0x03000420u)
#endif
_Static_assert(1056+1024+256+6144<=10240,"idle menu canvas size");
static const WordClear25 *clearWord25(int c,int n){
    return clearWords25+((n!=clearFirst25[c])?c+1:0);
}
static void clearLoad25(int c){
    u16 *stash=CLEAR_BACKUP_25;
    blank();
    dma((const void*)CLEAR_OAM_25,stash,1024);
    for(int i=0;i<128;i++)CLEAR_OAM_25[4*i]=0x200;
    dma((const void*)CLEAR_PAL_25,stash+512,256);
    dma((const void*)VR(0x14000),stash+640,6144);
    volatile u16 *target=(volatile u16*)VR(0x14000);
    for(int n=0;n<2;n++){
        const WordClear25 *word=clearWord25(c,n);
        ClearReader25 r={clearImages25+word->offset,0,0,0};
        dma(word->pal,CLEAR_PAL_25+n*64,128);
        for(int i=0;i<word->count*512;i++){
            unsigned bits=0;
#pragma clang loop unroll(disable)
            for(int j=0;j<4;j++)bits|=clearRead25(&r)<<(j*4);
            *target++=(u16)bits;
            if((i&255)==255)audioPump(1);
        }
    }
}
static int clearShift25(int c,int k,int tick){
    int age=tick-(k&3)*5-(((k<4)!=clearFirst25[c])?30:0);
    if(age<=0)return 1024;
    if(age>30)return 0;
    int x=clearOffsets25[c==4][age-1];
    return k<4?-x:x;
}
static void clearLetters25(int c,int tick){
    volatile u16 *obj=CLEAR_OAM_25;
    int tile=512;
    for(int n=0;n<2;n++){
        const WordClear25 *word=clearWord25(c,n);
        for(int k=4*n;k<4*n+4;k++){
            int x=word->x+clearShift25(c,k,tick);
            for(int j=0;j<word->count;j++,obj+=4,x+=64){
                if(x<=-64||x>=240){obj[0]=0x200;continue;}
                obj[0]=0x4000|word->y;
                obj[1]=0xc000|(x&511);
                obj[2]=(k<<12)|(tile+32*j);
            }
        }
        tile+=32*word->count;
    }
}
static int clearFade25(int t){
    if(t<=237)return 0;
    if(t>=297)return 16;
    return (((t-237)*255/60)*16+127)/255;
}
static __attribute__((noinline)) void clearedCard23(void){
    int c=courseId/2;
    int prior=resumeScore28();
    unsigned previousPage=report[2];
    clearPhoto25(c);
    clearLoad25(c);
    blank();
    REG(0x50)=0xff;REG(0x54)=16;
    dma(screen,VR(0),sizeof(screen));
    blank();
    DISPLAY=0x1443;
    report[1]=state;report[2]=197;
    startClearMusic25(clearFirst25[c]);
    for(int tick=0;tick<302;tick++){
        taButtons(); // Native phase 211 consumes every tick even on START.
        endingMusicTick25();
        if(tick==149)endingMusic25(2);
        if(tick<=76)clearLetters25(c,tick);
        REG(0x54)=clearFade25(tick);
        if(tick==301){endingMusic25(3);music.fxPos=0;}
        blank();
    }
    DISPLAY=0x0403;
    u16 *stash=CLEAR_BACKUP_25;
    dma(stash,CLEAR_OAM_25,1024);
    dma(stash+512,CLEAR_PAL_25,256);
    dma(stash+640,VR(0x14000),6144);
    report[2]=previousPage;
    menuAudio(prior);
    // Leave a black canvas until the next dialog or choice is ready.
    for(int y=0;y<160;y+=16){
        fillBox(0,y,240,16,0);audioPump(1);
    }
    dma(screen,VR(0),sizeof(screen));
    REG(0x50)=REG(0x54)=0;
}
#endif
