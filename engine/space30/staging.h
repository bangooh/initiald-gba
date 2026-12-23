#ifndef TOUR_STAGING30_H
#define TOUR_STAGING30_H
// Before racing this is raw road texture. The front end may borrow the first
// 2 KiB before preloadRoad. R40 AI may use 4 KiB after the road DMA.
// The 32 KiB store stays in exactly the same .scratch section.
typedef union {
    u8 bytes[32768];
    u32 strips[128][4];
    u16 lamps[1024];
} Staging30;
_Static_assert(sizeof(Staging30)==32768, "road scratch size changed");
static Staging30 staging30 __attribute__((aligned(4),section(".scratch")));
#define roadImage staging30.bytes
#endif
