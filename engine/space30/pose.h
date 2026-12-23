#ifndef TOUR_POSE30_H
#define TOUR_POSE30_H
#ifdef ORIGINAL_CAMERA39

#define POSE_COUNT39 18
#else
#define POSE_COUNT39 9
#endif
extern const u16 cars19[][1][128];
extern const u32 poseWords30[];

// Decode only dirty poses. A strip is one read from the dictionary and
// sixteen contiguous bytes written to the retired texture staging area.
static __attribute__((noinline)) const u8 *pose30(unsigned id,unsigned pose){
    (void)pose; // The menu is the sole remaining user, formerly pose 2.
    const u16 *indices=cars19[id][0];
#if defined(__arm__) && !defined(__thumb__)
    u32 *dst=staging30.strips[0];
    unsigned n=32;
    // Force a single sequential bus burst at both ends of each strip.
    __asm__ volatile(
        "1:\n\t.rept 4\n\t"
        "ldrh r12,[%0],#2\n\t"
        "add r12,%3,r12,lsl #2\n\t"
        "ldmia r12,{r4-r7}\n\t"
        "stmia %1!,{r4-r7}\n\t"
        ".endr\n\t"
        "subs %2,%2,#1\n\tbne 1b\n\t"
        : "+&r"(indices), "+&r"(dst), "+&r"(n)
        : "r"(poseWords30) : "r4","r5","r6","r7","r12","cc","memory");
#else
    for(int i=0;i<128;++i){
        const u32 *src=poseWords30+indices[i];
        u32 *dst=staging30.strips[i];
        dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];dst[3]=src[3];
    }
#endif
    return staging30.bytes;
}

#include "../share46/draw.h"
#endif
