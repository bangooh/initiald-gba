// The title-only target keeps the stock menu. menu_entry.c enables driver profiles.
#define game runR16
#include "../race16/main.c"
#undef game
extern const u32 titleV3Frame[240*160/2];

void game(void) {
    REG(0x204)=0x4317;
    REG(0x0c)=0;
    REG(0x20)=REG(0x26)=256;
    REG(0x22)=REG(0x24)=REG(0x28)=REG(0x2a)=REG(0x2c)=REG(0x2e)=0;
    DISPLAY=0;
#ifdef DUSK_PROFILES
    showTitle75();
    waitTitle75(0);
#else
    dma(titleV3Frame, VR(0), sizeof(titleV3Frame));
    blank();
    DISPLAY=0x0403; // Mode 3, BG2, native BGR555.
    do {
        blank();
        prev=(~REG(0x130))&1023;
    } while(!(prev & (A|START)));
#endif
    // Preserve all held keys so the menu only responds to fresh presses.
    DISPLAY=0;
    runR16();
}
