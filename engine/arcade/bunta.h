#ifndef TOUR_ARCADE_BUNTA_H
#define TOUR_ARCADE_BUNTA_H

/* original_battle_profile.cpp, selectOriginalBuntaCourse. Index by menu
 * slot throughout, including saves. Irohazaka precedes Happogahara. */
typedef struct { int route, wet, night; } BuntaRow;
static const BuntaRow buntaCourses[] = {
    {0, 0, 1}, {2, 0, 1}, {4, 0, 1}, {6, 0, 1},
    {10, 0, 1}, {9, 0, 1}, {12, 0, 1}, {14, 0, 1}
};

static inline BuntaRow buntaPick(int course, int level) {
    BuntaRow pick = buntaCourses[(unsigned)course < 8 ? course : 0];
    if (course == 3 && level > 10) {
        pick.route = 16;
        pick.wet = 1;
    }
    return pick;
}

/* Rival IDs 13 and 29 both use car 0, ID 30 uses car 29. */
static inline const char *buntaModel(int course, int level) {
    (void)course;
    return level <= 10 ? "AE86" : "GC8V";
}

/* original_rival.cpp profile 31, tables.bin 0x0C27230C and 0x0C272354.
 * round(256 * (low[route] + (high[route]-low[route])*level/15)).
 * Level = saved stars before the race. Akina switches to Snow at 11. */
static inline int buntaFactor(int course, int level) {
    static const unsigned short pace[8][16] = {
#include "pace_levels.h"
    };
    if ((unsigned)course >= 8) return 256;
    return pace[course][level < 0 ? 0 : level > 15 ? 15 : level];
}

/* original_bunta_results.cpp. Pass the saved level BEFORE the race.
 * The result is a signed change. Clamp the resulting balance to 0..999999999.
 * Snow has no effective lead bonus in the original. */
static inline int buntaDelta(int course, int level, int won, int leadQ12) {
    int stars = level + (won != 0);
    int base = stars < 5 ? 1000 : stars < 10 ? 2000 : 4000;
    if (!won) return -base;
    int bonus = 0;
    if (leadQ12 > 0 && !(course == 3 && level > 10))
        bonus = leadQ12 >= (150 << 12) ? 1500 : (leadQ12 * 10) >> 12;
    return base * 3 + bonus;
}

#endif
