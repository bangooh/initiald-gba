// R22. Car 0 uses the separate Trueno lamp and steering overlays.
// pose is a zero-based heading (166..218 -> 0..52). Canvas is aligned IWRAM.
#ifndef TURN22_H
#define TURN22_H
extern const u32 turnArt22[];

static __attribute__((noinline)) void applyTurn22(unsigned car, unsigned pose,
                                                  int lock, u8 *canvas) {
    if (!lock || car == 0 || car > 34 || pose >= 53 || lock < -8 || lock > 8)
        return;
    const u8 *base = (const u8 *)turnArt22 + turnArt22[car-1];
    unsigned slot = 16 * pose + (unsigned)(lock + 8 - (lock > 0));
    const u8 *src = base + ((const u16 *)base)[slot];
    const u32 *table = turnArt22 + 34;
#if defined(__arm__) && !defined(__thumb__)
    // Each word holds a halfword delta (high 16) and two palette indices.
    // Both indices are <48, so bit 15 is always zero. LSR 15 produces the
    // byte displacement directly. 0xc000..0xcfff encode extended pairs,
    // 0xd000..0xffff single writes. Bias the two bases once per frame.
    __asm__ volatile(
      "1:\n\tldrb r4,[%0],#1\n\t"
      "cmp r4,#192\n\tbhs 3f\n\t"
      "cmp r4,#0\n\tbeq 4f\n\t"
      "add r12,%2,r4,lsl #3\n\t"
      "2:\n\tldmia r12,{r4,r5}\n\t"
      "add %1,%1,r4,lsr #15\n\tstrh r4,[%1]\n\t"
      "add %1,%1,r5,lsr #15\n\tstrh r5,[%1]\n\tb 1b\n\t"
      "3:\n\tldrb r5,[%0],#1\n\t"
      "cmp r4,#208\n\torr r4,r5,r4,lsl #8\n\t"
      "addlo r12,%3,r4,lsl #3\n\tblo 2b\n\t"
      "ldr r4,[%4,r4,lsl #2]\n\t"
      "add %1,%1,r4,lsr #15\n\tstrh r4,[%1]\n\tb 1b\n\t"
      "4:\n\t"
      : "+&r"(src), "+&r"(canvas)
      : "r"(table), "r"((unsigned)table-(0xc000u-192u)*8u),
        "r"((unsigned)table-(0xc000u-192u-4288u)*4u)
      : "r4","r5","r12","cc","memory");
#else
    u16 *dst = (u16 *)canvas;
    for (;;) {
        unsigned id = *src++;
        if (!id) return;
        // Common entries take a byte, rare ones take two. Entries 0..4287
        // carry a pair of writes. Entries beyond that are single writes.
        if (id >= 192)
            id = 192 + ((id - 192) << 8) + *src++;
        if (id < 4288) {
            const u32 *pair = table + id * 2;
            u32 a = pair[0], b = pair[1];
            dst += a >> 16;
            *dst = (u16)a;
            dst += b >> 16;
            *dst = (u16)b;
        } else {
            u32 a = table[4288 + id];
            dst += a >> 16;
            *dst = (u16)a;
        }
    }
#endif
}
#endif
