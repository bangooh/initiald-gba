// Host harness. Uses the very same decoder as the ROM.
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#include "turn.h"

void testTurn22(unsigned car, unsigned pose, int lock, u8 *canvas) {
    applyTurn22(car, pose, lock, canvas);
}
