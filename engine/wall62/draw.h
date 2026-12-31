// R62. The two route pairs with surveyed mesh faces use the finished BG1
// silhouette as the footing. Neither the solid bank nor OBJ contacts move.
#include "../build/mesh62.h"
static u8 wireHeight62[32];
static int wireLive62;
static __attribute__((noinline)) void project62(void){
    wireLive62=0;
    const u16 *height;
    const u8 *present;
    switch(courseId){
        case 0:height=wire0_62;present=near0_62;break;
        case 1:height=wire1_62;present=near1_62;break;
        case 4:height=wire4_62;present=near4_62;break;
        case 5:height=wire5_62;present=near5_62;break;
        default:return;
    }
    int m=clamp(car.s>>12,0,ROAD_END);
    if(!present[m>>3])return;
    for(int i=0;i<32;i++)wireHeight62[i]=0;
    // Span intervals on the same lateral edge and camera rays as cutBanks.
    // Read the interior sample, so a gap never joins across the vanishing point.
    int last[2]={0,0},prev=40;
    for(int d=40;d>=0;d-=d>24?8:d>12?4:2){
        int r=depth[d*4+12][frontView?2:0];
        if(r<768)r=768;
        int j=horizon+1+(r>>8)-VERGE_TOP;
        if((unsigned)j>=159-VERGE_TOP)break;
        int sc=visualScale[j]+(((visualScale[j+1]-visualScale[j])*(r&255))>>8);
        int cx=visualX[j]+(((visualX[j+1]-visualX[j])*(r&255))>>8);
        int scale=frontView?sc:((sc*228+128)>>8);
        const Edge *e=edges+clamp(m+d,0,ROAD_END);
        unsigned ht=height[m+((prev+d)>>1)];
        for(int s=0;s<2;s++,ht>>=8){
            int offset=s?e->r+6144:-e->l-6144;
            int x=clamp((cx+((offset*sc)>>12)+(((samplePan&7)+4)<<8))>>11,0,31);
            int a=last[s];last[s]=x;
            if(d==40 || !(ht&255) || x==a)continue;
            int h=clamp((((ht&255)*scale>>4)*invSky+131072)>>18,1,12);
            int end=x>a?x:a;
            for(int k=x>a?a:x;k<end;k++){
                if(wireHeight62[k]<h)wireHeight62[k]=h;
            }
            wireLive62=1;
        }
        prev=d;
    }
}
// Hot scanline loop in IWRAM. Read two consecutive ROM words in one
// transfer and preserve the palette nibbles of every opening in the mesh.
#if defined(__arm__) && !defined(__thumb__)
static __attribute__((noinline)) __attribute__((naked,used)) void span62(u32 *dst,const u32 *pattern,int rows){
    __asm__ volatile(
        "push {lr}\n"
        "1: ldmia r1!,{r3,r12}\n"
        "ldr lr,[r0]\n"
        "bic lr,lr,r3\n"
        "orr lr,lr,r12\n"
        "str lr,[r0],#4\n"
        "subs r2,r2,#1\n"
        "bne 1b\n"
        "pop {pc}\n");
}
#else
static void span62(u32 *dst,const u32 *pattern,int rows){
    for(int k=0;k<rows;k++)dst[k]=(dst[k]&~pattern[2*k])|pattern[2*k+1];
}
#endif
static __attribute__((noinline)) void compose62(void){
    int akagi=courseId>=4;
    int next=changes;
    for(int i=0;i<31;i++){
        int h=wireHeight62[i];
        if(!h)continue;
        // W4. The roadside wire follows the top of the stone wall or
        // the shoulder when there is no wall. Do not use the distant bank.
        int a=wall58[i],b=wall58[i+1],slope=b-a;
        int end=a>b?a:b;
        int y=(a<b?a:b)-h;
        // Row zero repeats in the downhill sky scroll, so reserve it.
        if(y<1)y=1;
        int col=((samplePan>>3)+i)&63;
        int post=(col&(akagi?1:3))==0;
        const u32 *pat=meshInk62+(((akagi*2+post)*13+(slope+6))*12+h-1)*36;
        u16 *map=vistaMap[col>>5]+(col&31);
        for(int q=y&~7;q<end;q+=8){
            u16 *slot=map+4*q;
            int tile=*slot&1023;
            u32 *dst;
            if(tile>=384)dst=silhouette[tile-384];
            else{
                if(next==128)break;
                dst=silhouette[next];
                const u32 *src=(const u32*)skyImage+8*tile;
#if defined(__arm__) && !defined(__thumb__)
                u32 *to=dst;
                __asm__ volatile(
                    "ldmia %0!,{r0-r3}\n"
                    "stmia %1!,{r0-r3}\n"
                    "ldmia %0,{r0-r3}\n"
                    "stmia %1,{r0-r3}\n"
                    : "+&r"(src),"+&r"(to) : : "r0","r1","r2","r3","memory");
#else
                for(int k=0;k<8;k++)dst[k]=src[k];
#endif
                *slot=(*slot&0xfc00)|(384+next++);
            }
            int limit=end<q+8?end:q+8;
            const u32 *p=pat+2*(y+18-end);
            span62(dst+(y&7),p,limit-y);
            y=limit;
        }
    }
    changes=next;
}
