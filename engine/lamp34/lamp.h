// Rear lamp channels for the local 8bpp player. truenoArt contains the packed
// R21T car-0 deltas and the additional models. No persistent RAM, OAM or palette.
#ifndef LAMP34_H
#define LAMP34_H
#include "offsets.h"

// ARM7TDMI hot loop. Replaces the 148-byte tileSpans IWRAM allocation.
// r0 stream, r1 OBJ destination, r2 dictionary, r3 channel shift.
// The long-tag adjustment is 247*256-937 = 0xf357. A build with
// LAMP34_PORTABLE uses the equivalent C below, also used by the host audit.
#if defined(__arm__) && !defined(__thumb__) && !defined(LAMP34_PORTABLE)
#if WIDE_START34 != 181 || NIBBLE_START34 != 201 || LONG_START34 != 247 || LONG_INDEX34 != 937
#error Lamp data and ARM decoder must be updated together
#endif
extern u32 *lampCore34(const u8 *, u8 *, const u32 *, unsigned);
__asm__(
    ".syntax unified\n"
    ".arm\n"
    ".pushsection .iwram,\"ax\",%progbits\n"
    ".balign 4\n"
    ".global lampCore34\n"
    ".type lampCore34,%function\n"
    "lampCore34:\n"
    "    push {r4-r8,lr}\n    ldr r6,=mapPeer9\n    ldr r7,=cachePeer9\n    mov r8,r3,lsr #5\n    and r3,r3,#31\n"
    "1:\n"
    "    ldrb r4,[r0],#1\n"
    "    cmp r4,#0\n"
    "    moveq r0,r7\n    popeq {r4-r8,pc}\n"
    "    cmp r4,#181\n"
    "    movlo r5,#0\n"
    "    ldrbhs r5,[r0],#1\n"
    "    cmp r4,#201\n"
    "    blo 3f\n"
    "    cmp r4,#247\n"
    "    bhs 4f\n"
    "    sub r4,r4,#201\n"
    "    add r4,r5,r4,lsl #8\n"
    "    mov r4,r4,lsr #4\n"
    "    add r4,r4,#201\n"
    "    and r5,r5,#15\n"
    "3:\n"
    "    ldr r4,[r2,r4,lsl #2]\n"
    "    add r4,r4,r5\n"
    "    mov r5,r4,lsl #20\n"
    "    add r1,r1,r5,lsr #20\n"
    "    mov r12,r4,lsr #12\n"
    "    and r12,r12,#3\n"
    "    add r12,r1,r12\n"
    "    mov r4,r4,lsr r3\n"
    "    and r4,r4,#63\n"
    "    cmp r4,#63\n"
    "    beq 6f\n    cmp r8,#0\n    bne 7f\n"
    "5:\n"
    "    strb r4,[r1],#1\n"
    "    cmp r1,r12\n"
    "    bls 5b\n"
    "6:\n"
    "    mov r1,r12\n"
    "    b 1b\n"
    "4:\n"
    "    add r4,r5,r4,lsl #8\n"
    "    sub r4,r4,#0xf300\n"
    "    sub r4,r4,#0x57\n"
    "    ldrb r5,[r0],#1\n"
    "    b 3b\n"
    "7:\n    ldrb r4,[r6,r4]\n8:\n    ldrb r5,[r1]\n    orr r5,r5,r1,lsl #8\n    str r5,[r7],#4\n    strb r4,[r1],#1\n    cmp r1,r12\n    bls 8b\n    b 6b\n    .pool\n.size lampCore34,.-lampCore34\n"
    ".popsection\n"
);
#endif

static inline unsigned halfIndex34(const u32 *src, unsigned index) {
    return (src[index >> 1] >> ((index & 1u) * 16u)) & 65535u;
}

// State 1 is the unchanged R20 raster. Every run moves from the last pixel of
// the previous run, even when its selected channel says "keep the base" (63).
static __attribute__((noinline)) void applyLamps34(unsigned model, unsigned pose,
                                                    unsigned lights, u8 *canvas) {
    const u8 *src = (const u8 *)truenoArt + truenoArt[model]
                  + halfIndex34(truenoArt + 35, model * 53u + pose);
    const u32 *table = truenoArt + LAMP_TABLE34;
    unsigned shift = lights == 0 ? 14u : lights == 2 ? 20u : 26u;
#if defined(__arm__) && !defined(__thumb__) && !defined(LAMP34_PORTABLE)
    lampCore34(src, canvas, table, shift);
#else
    for (;;) {
        unsigned id = *src++;
        if (!id) return;
        unsigned extra = 0;
        if (id >= NIBBLE_START34) {
            unsigned byte = *src++;
            if (id >= LONG_START34) {
                id = LONG_INDEX34 + ((id - LONG_START34) << 8) + byte;
                extra = *src++;
            } else {
                id = NIBBLE_START34 + ((id - NIBBLE_START34) << 4) + (byte >> 4);
                extra = byte & 15u;
            }
        } else if (id >= WIDE_START34) {
            extra = *src++;
        }
        unsigned command = table[id] + extra;
        unsigned colour = (command >> shift) & 63u;
        unsigned n = (command >> 12) & 3u;
        canvas += command & 4095u;
        if (colour != 63u) {
            for (unsigned i = 0; i <= n; ++i) canvas[i] = (u8)colour;
        }
        canvas += n;
    }
#endif
}

static __attribute__((noinline)) void truenoTurn34(unsigned pose, int wheel, u8 *canvas) {
    const u8 *src = (const u8 *)(truenoArt + TURN_DATA34)
                  + halfIndex34(truenoArt + TURN_OFFSETS34, pose * 17u + (unsigned)(wheel + 8));
    const u32 *table = truenoArt + TURN_TABLE34;
    u16 *dst = (u16 *)canvas;
    for (;;) {
        unsigned tag = *src++;
        if (!tag) return;
        if (tag >= 253u) tag = 253u + ((tag - 253u) << 8) + *src++;
        unsigned command = table[tag];
        dst += command >> 16;
        *dst = (u16)command;
    }
}

// Called after bodySpans20, before wheel spin. The same path is compiled by
// the host audit. Inputs have already been clamped by the player renderer.
static inline void applyBody34(unsigned model, unsigned pose, int wheel,
                               unsigned lights, u8 *canvas) {
    if (lights != 1) applyLamps34(model, pose, lights, canvas);
    if (wheel) {
        if (!model) truenoTurn34(pose, wheel, canvas);
        else applyTurn22(model, pose, wheel, canvas);
    }
}
#endif
