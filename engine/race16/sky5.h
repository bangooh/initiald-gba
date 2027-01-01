// P13. Only the road cut and stone meet the distant panorama.
typedef struct {u16 at; i16 side; u8 kind,tall; i16 riseQ6;} Landmark;
typedef struct {const u16 *first;const Landmark *list;const u8 *profile;} World;
#include "../build/world/world.h"
// Heights in 64-row BG space, taken from projected cross sections.
// Heights use the BG1 texture coordinate, including endpoints 0 and 64.
static u8 crest[32],stone[32],support[32],wall58[32];
static int pending,activePan,samplePan,ready;
static int freshLensT2;
static u16 vistaMap[2][256];
extern const u8 ridgeMap[];
static u8 ridgeTiles[512] __attribute__((aligned(4)));
// All three stores are populated before display enable, including skip paths.
#ifdef S30_POSES
#include "../space30/staging.h"
#else
static u8 roadImage[32768] __attribute__((aligned(4),section(".scratch")));
#endif
static u8 skyImage[12512] __attribute__((aligned(4),section(".scratch")));
static u8 objectImage[14848] __attribute__((aligned(4),section(".scratch")));
static void decodeChunk(const u8 *base,int idx,void *dest){
    register const void *src __asm__("r0")=base+((const u32*)base)[idx];
    register void *dst __asm__("r1")=dest;
    __asm__ volatile("swi 0x110000" : "+r"(src),"+r"(dst) :: "r2","r3","r12","cc","memory");
}
static void loadWorld(void){
    const u8 *b=skyImage;
    const u8 *o=objectImage;
    dma(b,VR(0x8000),12288);
    dma(ridgeMap+(courseId*2+night)*512,ridgeTiles,512);
    dma(b+12288,(void*)0x050000c0,224);
    dma(o,VR(0x14000),OBJBYTES);
    dma(o+OBJBYTES,(void*)0x05000260,416);
}
static u32 silhouette[128][8];
static int changes;
static u8 skyEdge[32];
static void landscape(int m){
    if(m<0){pending=-1;ready=0;return;}
    if(!ready)return;
    dma(vistaMap[0],VR(0xc000),512);
    dma(vistaMap[1],VR(0xc800),512);
    if(changes)dma(silhouette,VR(0xb000),changes*32);
}
// R59. Height and signed slope index the same masks in ARM and portable C.
// Each cut byte counts empty prefix and solid suffix rows in its two nibbles.
#if defined(__arm__) && !defined(__thumb__)
#include "../build/cuts59.h"
// Each tile contains eight aligned 32-bit scanlines. During a second
// overlay, dst == old. The source and mask never overlap the destination.
// r0 dst, r1 old, r2 ink, r3 mask index. This leaf preserves r4-r10.
static FAST __attribute__((naked,used)) void blend23(u32 *dst,const u32 *old,const u32 *ink,int maskIndex){
    __asm__ volatile(
        "ldr ip,=skyCut23\n"
        "ldrb ip,[ip,r3]\n"
        "push {r4-r10}\n"
        "ldr r4,=world_mask\n"
        "add r3,r4,r3,lsl #5\n"
        // Either nibble is eight for a single-source tile.
        "tst ip,#136\n"
        "bne 3f\n"
        "and r4,ip,#15\n"
        "add r2,r2,r4,lsl #2\n"
        "add r3,r3,r4,lsl #2\n"
        // Keep an existing prefix in place, otherwise copy 1/2/4 words.
        "cmp r0,r1\n"
        "addeq r0,r0,r4,lsl #2\n"
        "moveq r1,r0\n"
        "beq 4f\n"
        "tst ip, #1\n"
        "ldrne r4,[r1],#4\nstrne r4,[r0],#4\n"
        "tst ip, #2\n"
        "ldmne r1!,{r4-r5}\nstmne r0!,{r4-r5}\n"
        "tst ip, #4\n"
        "ldmne r1!,{r4-r7}\nstmne r0!,{r4-r7}\n"

        // Only the boundary needs masking. Consume the odd row first.
        "4:\n"
        "and r4,ip,#15\n"
        "add r4,r4,ip,lsr #4\n"
        "rsbs r4,r4,#8\n"
        "beq 2f\n"
        "tst r4,#1\n"
        "beq 5f\n"
        "ldr r5,[r1],#4\n"
        "ldr r6,[r2],#4\n"
        "ldr r7,[r3],#4\n"
        "bic r5,r5,r7\n"
        "and r6,r6,r7\n"
        "orr r5,r5,r6\n"
        "str r5,[r0],#4\n"
        "subs r4,r4,#1\n"
        "beq 2f\n"
        "5:\n"
        "ldm r1!,{r5,r6}\n"
        "ldm r2!,{r7,r8}\n"
        "ldm r3!,{r9,r10}\n"
        "bic r5,r5,r9\n"
        "bic r6,r6,r10\n"
        "and r7,r7,r9\n"
        "and r8,r8,r10\n"
        "orr r5,r5,r7\n"
        "orr r6,r6,r8\n"
        "stm r0!,{r5,r6}\n"
        "subs r4,r4,#2\n"
        "bne 5b\n"
        // The remaining opaque rows need only the new texture.
        "2:\n"
        "tst ip, #16\n"
        "ldrne r4,[r2],#4\nstrne r4,[r0],#4\n"
        "tst ip, #32\n"
        "ldmne r2!,{r4-r5}\nstmne r0!,{r4-r5}\n"
        "tst ip, #64\n"
        "ldmne r2!,{r4-r7}\nstmne r0!,{r4-r7}\n"

        "pop {r4-r10}\n"
        "bx lr\n"
        "3:\n"
        "tst ip,#128\n"
        "movne r1,r2\n"
        "ldm r1!,{r4-r7}\n"
        "stm r0!,{r4-r7}\n"
        "ldm r1!,{r4-r7}\n"
        "stm r0!,{r4-r7}\n"
        "pop {r4-r10}\n"
        "bx lr\n"
        ".pool\n"
    );
}
#else
static inline void blend23(u32 *dst,const u32 *old,const u32 *ink,int maskIndex){
    const u32 *mask=(const u32*)world_mask+8*maskIndex;
    for(int r=0;r<8;r++)dst[r]=(old[r]&~mask[r])|(ink[r]&mask[r]);
}
#endif
#if defined(__arm__) && !defined(__thumb__)
typedef struct {
    const u8 *limits,*ridge;
    u16 *map;
    const u32 *pixels;
    u32 *tiles;
    int angle;
} Vista27;
_Static_assert(sizeof(Vista27)==24,"vista record layout");
// One column at a time. r4 points to the record, r5 indexes the top
// samples, r6 is y*8, r7 points to the current map entry, r8 is the
// texture origin, r9 the layer number and r11 the allocated tile count.
// The portable tile loop below uses the same row and layer order.
static FAST __attribute__((naked)) int stamp27(const Vista27 *state,int i,int end,int changes){
    __asm__ volatile(
        "push {r4-r11,lr}\n"
        "sub sp,sp,#12\n"
        "mov r4,r0\n"
        "mov r5,r1\n"
        "str r2,[sp,#8]\n"
        "mov r11,r3\n"
        "1:\n"
        "ldr r0,[r4,#20]\n"
        "add r0,r0,r5\n"
        "and r0,r0,#63\n"
        "ldr r1,[r4,#4]\n"
        "add r1,r1,r0\n"
        "str r1,[sp]\n"
        "ldr r7,[r4,#8]\n"
        "and r2,r0,#31\n"
        "add r7,r7,r2,lsl #1\n"
        "tst r0,#32\n"
        "addne r7,r7,#512\n"
        "and r8,r0,#7\n"
        "add r8,r8,#256\n"
        "ldr r12,[r4]\n"
        "add r12,r12,r5,lsl #2\n"
        "str r12,[sp,#4]\n"

        // Build eight row predicates at once, one low bit per nibble.
        // A layer is visible at floor(min(a,b)/8), solid at ceil(max(a,b)/8).
        // A shift of 32 on ARM yields zero, so height 64 needs no sentinel.
        // Codes 1, 2, 3 denote panorama, bank, wall. No hidden forest
        // pass or rough mask at the joining edge.
        "ldr lr,=0x11111111\n"
        "ldrb r2,[r12,#1]\n"
        "ldrb r3,[r12,#5]\n"
        "cmp r2,r3\n"
        "movgt r10,r2\n"
        "movgt r2,r3\n"
        "movgt r3,r10\n"
        "and r2,r2,#120\n"
        "mov r2,r2,lsr #1\n"
        "mov r2,lr,lsl r2\n"
        "add r3,r3,#7\n"
        "and r3,r3,#120\n"
        "mov r3,r3,lsr #1\n"
        "mov r3,lr,lsl r3\n"
        "ldrb r6,[r12,#2]\n"
        "ldrb r9,[r12,#6]\n"
        "cmp r6,r9\n"
        "movgt r10,r6\n"
        "movgt r6,r9\n"
        "movgt r9,r10\n"
        "and r6,r6,#120\n"
        "mov r6,r6,lsr #1\n"
        "mov r6,lr,lsl r6\n"
        "add r9,r9,#7\n"
        "and r9,r9,#120\n"
        "mov r9,r9,lsr #1\n"
        "mov r9,lr,lsl r9\n"

        // Each boundary contributes 1 to the base when solid, 4 to
        // the end when visible. The bank is never below the stone.
        "add r10,lr,r3\n"
        "add r10,r10,r9\n"
        "add r0,lr,r2\n"
        "add r0,r0,r6\n"
        "orr r10,r10,r0,lsl #2\n"
        "mov r6,#0\n"

        "2:\n"
        "and r9,r10,#3\n"
        "cmp r9,#1\n"
        "ldreq r12,[sp]\n"
        "ldrbeq r0,[r12,r6,lsl #3]\n"
        "beq 3f\n"
        "add r0,r8,r6\n"
        "cmp r9,#3\n"
        "addeq r0,r0,#64\n"
        "cmp r9,#2\n"
        "andeq r1,r6,#8\n"
        "addeq r0,r8,r1\n"
        "3:\n"
        "and r1,r10,#12\n"
        "cmp r1,r9,lsl #2\n"
        "bls 5f\n"
        "cmp r11,#128\n"
        "bhs 5f\n"
        "ldr r1,[r4,#12]\n"
        "add r1,r1,r0,lsl #5\n"

        // Blend only the intervening layers. Reuse the R23 mask routine
        // and the same destination tile until all layers are complete.
        "4:\n"
        "add r12,r8,r6\n"
        "cmp r9,#2\n"
        "addeq r12,r12,#64\n"
        "cmp r9,#1\n"
        "andeq r2,r6,#8\n"
        "addeq r12,r8,r2\n"
        "ldr r2,[r4,#12]\n"
        "add r2,r2,r12,lsl #5\n"
        "ldr r3,[sp,#4]\n"
        "add r3,r3,r9\n"
        "ldrb r12,[r3]\n"
        "ldrb r3,[r3,#4]\n"
        // Signed slope b-a in [-7,7], origin relative to this tile.
        "sub r3,r3,r12\n"
        "add r3,r3,#7\n"
        "add r12,r12,#9\n"
        "subs r12,r12,r6\n"
        "movmi r12,#0\n"
        "cmp r12,#31\n"
        "movgt r12,#31\n"
        "add r3,r3,r12,lsl #4\n"
        "add r3,r3,#512\n"
        "ldr r0,[r4,#16]\n"
        "add r0,r0,r11,lsl #5\n"
        "bl blend23\n"
        "ldr r1,[r4,#16]\n"
        "add r1,r1,r11,lsl #5\n"
        "add r9,r9,#1\n"
        "and r2,r10,#12\n"
        "cmp r2,r9,lsl #2\n"
        "bhi 4b\n"
        "add r0,r11,#384\n"
        "add r11,r11,#1\n"

        // Each entry advances one tile row. The last two share palette 12.
        "5:\n"
        "add r0,r0,#24576\n"
        "add r0,r0,r6,lsl #9\n"
        "cmp r6,#56\n"
        "subeq r0,r0,#4096\n"
        "strh r0,[r7],#64\n"
        "mov r10,r10,lsr #4\n"
        "add r6,r6,#8\n"
        "cmp r6,#64\n"
        "blt 2b\n"
        "ldr r0,[sp,#8]\n"
        "add r5,r5,#1\n"
        "cmp r5,r0\n"
        "blt 1b\n"
        "mov r0,r11\n"
        "add sp,sp,#12\n"
        "pop {r4-r11,lr}\n"
        "bx lr\n"
        ".pool\n"
    );
}
#endif
// Parallel unsigned byte lanes for two surfaces and their inverses.
// Each value including the slope cap is below 128. The per-lane guard bit prevents borrow into a neighbour,
// and expands into 0xff precisely when cur <= cap.
static inline u32 minHeights27(u32 cur,u32 cap){
    u32 bits=((cap|0x80808080)-cur)&0x80808080;
    u32 keep=(bits<<1)-(bits>>7);
    return cap^((cur^cap)&keep);
}
#if !defined(__arm__) || defined(__thumb__)
static inline int edgeHeight27(u32 sample,int k){return (sample>>(k*8))&255;}
#endif
// In the upper pair, increasing the value moves the surface up.
// A bias of 66 also accommodates the virtual row 65 for an absent bank.
static inline u32 bidirectional13(u32 pair){
    return pair|((0x4242-pair)<<16);
}
static inline u32 slope13(u32 *p,u32 h,u32 rise){
    return *p=minHeights27(*p,h+rise);
}
static FAST void terrainMap(int station,int cam,int link){
    static u32 top[32];
    int stage=pending;
    const u32 *pixels=(const u32*)(skyImage);
    if(stage<=0){
    samplePan=pan;
    // P12. The original course panorama already contains the distant
    // ridge and tree line. Use that world-azimuth image all the way to
    // the cut. A second maxima field from successive 4 m stations used
    // to move the skyline independently during steering and on straights.
    (void)cam;
    (void)station;
    // P13. Limit spatial slopes in the current cross section first.
    // Filtering before this pass let an adjacent column pull an already
    // filtered seam back up on every other panorama.
    static u32 goal[32],history[32];
    static u16 oldest[32];
    const u32 slope=0x0503;
    u32 h=0x4040;
    for(int i=0;i<32;i++){
        u32 raw=(64-crest[i])|((64-stone[i])<<8);
        raw+=(raw&0x4040)>>6;
        goal[i]=h=minHeights27(raw,h+slope);
    }
    int shift=((32+(samplePan>>3)-(activePan>>3))&63)-32;
    int follow=stage==0 && !freshLensT2 && (unsigned)(shift+4)<=8;
    freshLensT2=0;
    changes=0;
    for(int i=30;i>=0;i--)h=slope13(goal+i,h,slope);
    // Track the last three displayed advances per world bearing.
    // The previous three heights are monotone by induction. A movement
    // in the opposite direction must wait for a stable edge. History
    // advances once per whole panorama, never at a partial upload.
    const u32 second=(courseId&~5u)==0 ? 0x100c100c : 0x080a0c0a;
    int dir=shift<0?-1:1;
    if(follow){
        for(int i=dir<0?31:0;(unsigned)i<32;i+=dir){
            int ix=clamp(i+shift,0,31);
            u32 last=top[ix]>>8,prior=history[ix];
            u32 past=bidirectional13(oldest[ix]);
            oldest[i]=prior&65535;
            history[i]=(last<<16)|(prior>>16);
            top[i]=last<<8;
            u32 now=bidirectional13(last);
            u32 target=bidirectional13(goal[i]);
            u32 ok=((now|0x80808080)-past)&0x80808080;
            u32 diff=(target|0x80808080)-now;
            u32 step=(((diff-0x02020202)&ok)>>7)+(((diff-second)&ok)>>7);
            u32 pair=now+step;
            // The bank may descend only as far as the stone.
            unsigned g=pair&255,w=(pair>>8)&255;
            if(g>w)pair-=g-w;
            goal[i]=pair;
        }
        // Bound both directions separately. The previous surface already
        // satisfies these slope bounds, so a held column stays still even
        // if the column next to it requests the opposite direction.
        const u32 limits=0x05030503;
        u32 edge=goal[0];
        for(int i=1;i<32;i++)edge=slope13(goal+i,edge,limits);
        for(int i=31;i>=0;i--){
            edge=minHeights27(goal[i],edge+limits);
            unsigned g=(edge>>16)&255,w=edge>>24;
            u32 back=edge>>16;
            // The stone may rise only as far as the bank. Its permitted
            // slope is larger, so clamping to the bank is safe here.
            if(w>g)back-=(w-g)<<8;
            u32 out=(edge&65535)+(0x4242-back)-(top[i]>>8);
            top[i]=(out<<8)|(out&255);
        }
    }else{
        for(int i=0;i<32;i++){
            u32 pair=minHeights27(goal[i],0x4040);
            history[i]=pair|(pair<<16);
            oldest[i]=pair;
            top[i]=(pair<<8)|(pair&255);
        }
    }
    }
    // The source heights and samplePan stay fixed until all 31 columns
    // are finished. During link battles let long frames make progress in
    // smaller portions, carrying the first unfinished column forward.
    static int split;
    if(stage<=0)split=copyCycles>600+dialTicks?8:10;
    int startCol=stage==1?split:0;
    int endCol=stage==0?split:31;
    if(stage>=0){
        int endLine=link==3?103:link==2?87:link?88:(timedMode==2 && courseId<16?108:courseId>=16?88:night?90:95);
        int scanline=LINE;
        int left=endLine-(scanline>=160?scanline-228:scanline);
        int columns=left>0?left*3/4:0;
        if(endCol>startCol+columns)endCol=startCol+columns;
        split=endCol;
    }
    if(endCol==31)for(int i=0;i<32;i++){
        support[i]=(top[i]>>8)&255;wall58[i]=(top[i]>>16)&255;skyEdge[i]=top[i]&255;
    }
    // A single pose owns both halves. Commit only complete angular rings.
#if defined(__arm__) && !defined(__thumb__)
    Vista27 mapData={(const u8*)top,ridgeTiles,vistaMap[0],pixels,silhouette[0],samplePan>>3};
    if(startCol<endCol)changes=stamp27(&mapData,startCol,endCol,changes);
#else
    for(int i=startCol;i<endCol;i++){
        int col=((samplePan>>3)+i)&63;
        u16 *out=vistaMap[col>>5]+(col&31);
        // Ordered trapezoid edges. At a shared edge, use the same
        // interpolant for the bottom of the bank and the top of the wall.
        int fa=edgeHeight27(top[i],0),fb=edgeHeight27(top[i+1],0);
        int ga=fa,gb=fb;
        int wa=edgeHeight27(top[i],2),wb=edgeHeight27(top[i+1],2);
        int lo=fa<fb?fa:fb,hi=wa>wb?wa:wb;
        for(int y=0;y<8;y++){
            int tile=ridgeTiles[y*64+col],q=y*8;
            if(q>=hi)tile=320+q+(col&7);
            else if(q+8>lo){
                int tex[3]={256+(q<16?q+16:q)+(col&7),256+(q&8)+(col&7),320+q+(col&7)};
                int base=ga<=q&&gb<=q?1:0;
                if(base)tile=tex[base];
                int end=wa<q+8||wb<q+8?2:1;
                if(end>base && changes<128){
                    const u32 *old=pixels+8*tile;
                    u32 *dst=silhouette[changes];
                    for(int k=base+1;k<=end;k++){
                        int a=edgeHeight27(top[i],k)-q,b=edgeHeight27(top[i+1],k)-q;
                        int maskIndex=(512*(k!=0)+16*clamp(a+9,0,31)+(b-a+7));
                        const u32 *ink=pixels+8*tex[k];
                        blend23(dst,old,ink,maskIndex);
                        old=dst;
                    }
                    tile=384+changes++;
                }
            }
            out[32*y]=tile|((y<7?6+y:12)<<12);
        }
    }
#endif
    ready=endCol==31;
    pending=!ready;
    if(ready)activePan=samplePan;
    pan=activePan;
}
