typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
extern const u32 truenoArt[];
#include "garage/turn22/turn.h"
#include "lamp.h"

void readBody34(unsigned model, unsigned pose, int wheel, unsigned lights, u8 *dst) {
    applyBody34(model, pose, wheel, lights, dst);
}
void readTurn22(unsigned model, unsigned pose, int wheel, u8 *dst) {
    applyTurn22(model, pose, wheel, dst);
}
