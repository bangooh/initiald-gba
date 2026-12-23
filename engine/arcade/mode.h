#ifndef TOUR_ARCADE_MODE19_H
#define TOUR_ARCADE_MODE19_H

// English artwork packed by mode.py. Include after frontend.h's keyPrompt.
// The canvas and the incbin blob are both 4-byte aligned. Each full row
// contains 120 words. Service the audio queue between bursts of 8 rows.
#ifdef S31_PANEL
static void modeStrip19(int y,int sourceY,int height){
    for(int j=0;j<height;j+=8){
        panelMode31(screen+(y+j)*240,sourceY+j);
#ifdef DUSK_AUDIO
        audioPump(1);
#endif
    }
}
#else
extern const u16 modeArt19[];
static void modeStrip19(int y, int sourceY, int height) {
    const u32 *src = (const u32 *)(modeArt19 + sourceY * 240);
    u32 *dst = (u32 *)(screen + y * 240);
    for (int j = 0; j < height; j += 8) {
        for (int i = 0; i < 120 * 8; i++) *dst++ = *src++;
#ifdef DUSK_AUDIO
        audioPump(1);
#endif
    }
}
#endif

static void drawMode19(int mode, int unlocked, int points, int remaining) {
    modeStrip19(0, 0, 24);
    for (int i = 0; i < 3; i++)
        modeStrip19(24 + i*32, 24 + (2*i + (mode == i))*32, 32);

    // Two independent digit sheets in the common menu bank.
    if (remaining < 0) remaining = 0;
    if (remaining > 15) remaining = 15;
    for (int k = 0; k < 2; k++) {
        int digit = (k ? remaining % 10 : remaining / 10) + (remaining <= 5 ? 10 : 0);
#ifdef S31_PANEL
        const u16 *src = panelDigit31(digit);
#else
        const u16 *src = modeArt19 + 240*216 + digit*225;
#endif
        for (int j = 0; j < 15; j++) {
            u16 *dst = screen + 240*(j+4) + 204 + 15*k;
            for (int x = 0; x < 15; x++, src++) if (!(*src & 0x8000)) dst[x] = *src;
        }
    }
    if (!unlocked) {
        fillBox(12, 108, 44, 10, INK);
        borderBox(12, 108, 44, 10, GOLD);
        borderBox(16, 110, 4, 4, GOLD);
        fillBox(15, 112, 6, 4, GOLD);
        textRun(24, 111, "LOCKED", SMALL, GOLD);
    }

    fillBox(0, 120, 240, 24, NAVY);
    fillBox(0, 120, 240, 11, SHADE);
    static const char *const times[]={"EASIEST","EASY","NORMAL","HARD","HARDEST"};
    keyPrompt(6,121,"L","TIME LIMIT",SEA);
    textRun(68,123,times[clockLevel19],SMALL,ICE);
    keyPrompt(108,121,"SEL","LINK",SEA);
    char score[16] = {0};
    int n = 11;
    if (points < 0) points = 0;
    do {
        score[--n] = '0' + points % 10;
        points /= 10;
    } while (points);
    score[11] = ' '; score[12] = 'P'; score[13] = 'T'; score[14] = 'S';
    rightText(233, 123, score+n, SMALL, GOLD);
    const char *detail = mode == 0 ? "DEFEAT RIVALS AND EARN POINTS" :
                         mode == 1 ? "SET YOUR BEST TIME ON EACH COURSE" :
                         unlocked ? "RACE BUNTA TO WIN POINTS AND STARS" :
                                    "EARN 4000 PTS TO CHALLENGE BUNTA";
    centerText(120, 133, detail, NORMAL, mode == 2 && !unlocked ? GOLD : TEXT);
#ifdef DUSK_AUDIO
    audioPump(1);
#endif
    fillBox(0, 144, 240, 16, INK);
    fillBox(0, 144, 240, 1, SEA);
    keyPrompt(5, 148, "D-PAD", "SELECT", SEA);
    keyPrompt(72, 148, "A", "OK", RED);
    keyPrompt(109, 148, "B", "BACK", EDGE);
    keyPrompt(156, 148, "R", "QUICK BATTLE", SEA);
}
#endif
