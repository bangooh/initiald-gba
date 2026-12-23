#ifndef TOUR_RESEARCH_COURSE_CONFIRM_H
#define TOUR_RESEARCH_COURSE_CONFIRM_H
#include <stdint.h>

// One owner per active solo menu. Course IDs are Native course numbers
// (courseId / 2 on Tour), never the menu slot or the directional route ID.
enum CCMode { CC_LEGEND, CC_ATTACK, CC_BUNTA };
enum CCPage { CC_COURSE, CC_ROUTE, CC_WEATHER, CC_TIME, CC_RIVAL, CC_MODE };
enum CCCondition { CC_REVERSE=1, CC_WET=2, CC_NIGHT=4 };
enum CCPhase { CC_IDLE, CC_HOLD, CC_EXIT, CC_DONE };
enum CCKey {
    CC_A=1, CC_B=2, CC_SELECT=4, CC_START=8,
    CC_RIGHT=16, CC_LEFT=32, CC_UP=64, CC_DOWN=128, CC_R=256, CC_L=512
};
enum CCEvent {
    CC_ACCEPT=1, CC_BACK=2, CC_RELEASE_MUSIC=4, CC_STOP_MUSIC=8,
    CC_NEW_PAGE=16, CC_OPEN_RIVALS=32, CC_SET_BUNTA=64, CC_LAUNCH=128
};
typedef struct {
    uint16_t previous;
    uint8_t mode,page,course,condition;
    uint8_t phase,frame,exitTick,age,badge,pulse;
    int8_t direction,wait;
} CourseConfirm;
typedef struct {uint16_t hit;int8_t move;} CourseInput;

// Seed held with the previous sample when entering this group of pages.
int cc_begin(CourseConfirm *s,unsigned mode,unsigned page,unsigned course,
             unsigned condition,unsigned held);
int cc_ready(const CourseConfirm *s);
// Poll every tick, including while locked. Let the menu update its course
// or rival cursor from move before passing hit to cc_buttons. The core
// handles Route, Weather and Time movement without external callbacks.
CourseInput cc_poll(CourseConfirm *s,unsigned down);
void cc_course(CourseConfirm *s,unsigned course);
unsigned cc_buttons(CourseConfirm *s,unsigned hit);
// One 60 Hz owner update, including on the frame that accepted the key.
// Poll and latch do not advance time. Events are pulses, not saved fields.
unsigned cc_tick(CourseConfirm *s);
// Screen alpha 0..255, confirmation progress 0..36, selected outline.
int cc_glow(const CourseConfirm *s);
unsigned cc_fade(const CourseConfirm *s);
unsigned cc_phase36(const CourseConfirm *s);
#endif
