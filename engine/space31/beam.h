#ifndef TOUR_DIRECT_BEAM31_H
#define TOUR_DIRECT_BEAM31_H
_Static_assert(10240-HSIZE==800,"beam tail layout");
extern const u16 beamMap23[][32],beamDict[][50];
extern const u32 beamWords31[];
// 32 or 50 sixteen-byte strips per source block. Process two at a time.
// Runs during VBlank only. Reads word-aligned ROM and writes VRAM directly.
#if defined(__arm__) && !defined(__thumb__)
__attribute__((naked,section(".iwram"),noinline))
#endif
static void copyBeam31(volatile void *dst,const u16 *src,unsigned count,const u32 *dict){
#if defined(__arm__) && !defined(__thumb__)
    __asm__ volatile(
        "stmdb sp!,{r4-r7}\n\t"
        "1:\n\t.rept 2\n\t"
        "ldrh r12,[r1],#2\n\tadd r12,r3,r12,lsl #2\n\t"
        "ldmia r12,{r4-r7}\n\tstmia r0!,{r4-r7}\n\t"
        ".endr\n\tsubs r2,r2,#2\n\tbne 1b\n\t"
        "ldmia sp!,{r4-r7}\n\tbx lr");
#else
    volatile u32 *out=dst;
    while(count--){
        const u32 *p=dict+*src++;
        for(int k=0;k<4;k++)*out++=p[k];
    }
#endif
}
static __attribute__((noinline)) void uploadBeam(void){
    if(shownBeam==beamPage)return;
    const u16 *keys=(const u16*)beamPages;
    const u16 *page=keys+6*beamPage;
    // Neighbouring angles can share complete tiles, including the
    // distant part of the beam. Never reuse VRAM across a reload.
    const u16 *old=(unsigned)shownBeam<258u?keys+6*shownBeam:0;
    for(int j=0;j<3;j++)if(!old || old[j]!=page[j])copyBeam31(VR(0xc200+j*512),beamMap23[page[j]],32,beamWords31);
    for(int j=0;j<3;j++)if(!old || old[j+3]!=page[j+3])copyBeam31(VR(0xca00+j*512),beamMap23[page[j+3]],32,beamWords31);
    if(!old || keys[258*6+shownBeam]!=keys[258*6+beamPage])copyBeam31(VR(0xd000+HSIZE),beamDict[keys[258*6+beamPage]],50,beamWords31);
    shownBeam=beamPage;
}
#endif
