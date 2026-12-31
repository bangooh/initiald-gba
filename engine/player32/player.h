#ifndef TOUR_PLAYER32
#define TOUR_PLAYER32
#ifndef PLAYER_FAST32
#error "Regenerate the player bank with player32/pack.py"
#endif
// Header bits 0..9 give the OBJ strip, bits 10..14 count commands and
// bit 15 selects the first command stream. Thereafter bit 0 of the
// current token selects the *next* read, so wide IDs need one LDRH.
// r8 is the destination, r9 counts commands and r10 retains this selector.

#define READ_LANE32(mask,reg) \
    "tst r10,#" #mask "\n\t" \
    "ldrbeq " #reg ",[%1],#1\n\t" \
    "ldrhne " #reg ",[%0],#2\n\t" \
    "ldr " #reg ",[%3," #reg ",lsl #2]\n\t"
static FAST void bodyShared46(const u16 *src,const u32 *tiles,const u32 *dict,u8 *canvas){
    const u8 *low=(const u8*)(src+src[0]);
    ++src;
    __asm__ volatile(
       "1:\n\tldrh r8,[%0],#2\n\t"
       "mov r10,r8,lsr #15\n\tbic r8,r8,#32768\n\t"
       "movs r9,r8,lsr #10\n\tbeq 6f\n\t"
       "mov r8,r8,lsl #22\n\tmov r8,r8,lsr #18\n\t"
       "add r8,r8,%4\n\t"
       "b 2f\n\t"
       // Wide IDs 0..8191 follow the 64 most common direct strips.
       "13:\n\tldrh r10,[%0],#2\n\tcmp r10,#16384\n\tbhs 7f\n\t"
       "mov r12,r10,lsr #1\n\tadd r12,r12,#64\n\t"
       "8:\n\tadd r12,%2,r12,lsl #4\n\tldmia r12,{r4-r7}\n\t"
       "3:\n\tstmia r8!,{r4-r7}\n\t"
       "subs r9,r9,#1\n\tbeq 1b\n\t"
       // Short IDs 0..63 are direct, 64..95 repeat one color 1..4 times.
       "2:\n\ttst r10,#1\n\tbne 13b\n\t"
       "ldrb r10,[%1],#1\n\tcmp r10,#192\n\tbhs 5f\n\t"
       "cmp r10,#128\n\tmovlo r12,r10,lsr #1\n\tblo 8b\n\t"
       "adr r12,9f\n\tcmp %4,#0x03000000\n\taddne r12,r12,#32\n\tand r4,r10,#14\n\tldr r4,[r12,r4,lsl #1]\n\t"
       "mov r5,r4\n\tmov r6,r4\n\tmov r7,r4\n\t"
       "cmp r10,#144\n\tstmiahs r8!,{r4-r7}\n\tcmp r10,#160\n\tstmiahs r8!,{r4-r7}\n\tcmp r10,#176\n\tstmiahs r8!,{r4-r7}\n\tb 3b\n\t"
       "9:\n\t.word 0,0x01010101,0x08080808,0x09090909,0x0a0a0a0a,0x0b0b0b0b,0x0c0c0c0c,0x12121212\n\t"
       ".word 0,0x01010101,0x30303030,0x40404040,0x50505050,0x60606060,0x70707070,0x12121212\n\t"
       // The remaining wide IDs select a packed (b,a,d,c) reference tuple.
       "19: .word playerWords20+66560\n\t7:\n\tmov r12,r10,lsr #1\n\tldr r4,19b\n\tadd r12,r4,r12,lsl #3\n\t"
       "ldmia r12,{r4,r6}\n\t"
       "mov r5,r4,lsl #16\n\tmov r7,r6,lsl #16\n\t"
       "mov r4,r4,lsr #16\n\tmov r6,r6,lsr #16\n\t"
       "ldr r4,[%3,r4,lsl #2]\n\tldr r5,[%3,r5,lsr #14]\n\t"
       "ldr r6,[%3,r6,lsl #2]\n\tldr r7,[%3,r7,lsr #14]\n\tb 3b\n\t"
       // Tags 96..99 borrow 8 pixels on the left, 100..103 on the right.
       "5:\n\t"
       "cmp r10,#224\n\tbhs 10f\n\t"
       "ldrh r12,[%0],#2\n\tadd r12,%2,r12,lsl #3\n\t"
       "cmp r10,#200\n\tbhs 11f\n\tldmia r12,{r4,r5}\n\t"
       READ_LANE32(2,r6) READ_LANE32(4,r7)
       "b 3b\n\t"
       "11:\n\tldmia r12,{r6,r7}\n\tcmp r10,#208\n\tbhs 12f\n\t"
       READ_LANE32(2,r4) READ_LANE32(4,r5)
       "b 3b\n\t"
       // Tag 104 loads two halves. Tags 112..127 use four independent lanes.
       "12:\n\tldrh r12,[%0],#2\n\tadd r12,%2,r12,lsl #3\n\tmov r4,r6\n\tmov r5,r7\n\tldmia r12,{r6,r7}\n\tb 3b\n\t"
       "10:\n\t"
       READ_LANE32(2,r4) READ_LANE32(4,r5)
       READ_LANE32(8,r6) READ_LANE32(16,r7)
       "b 3b\n\t6:\n\t"
       : "+&r"(src), "+&r"(low) : "r"(tiles),"r"(dict),"r"(canvas)
       : "r4","r5","r6","r7","r8","r9","r10","r12","cc","memory");
}
#undef READ_LANE32
static inline void bodySpans20(const u16 *src,const u32 *tiles){
    bodyShared46(src,tiles,playerQuad23,(u8*)0x03000000u);
}
#endif
