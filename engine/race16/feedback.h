// OriginalRaceFeedback timing. A separate controller keeps pause, retry
// and the section HUD independent of the race camera and map cache.
typedef struct {
    int remaining,shown;
    unsigned index,life,age,refilling,refillCue;
} GateClock;
static inline void clockStart(GateClock *g,int seconds){
    *g=(GateClock){.remaining=seconds*6000,.shown=seconds*6000};
}
static inline void clockAdvance(GateClock *g,int bonus){
    if(bonus>0){
        g->life=120;g->age=0;g->refilling=1;
        g->remaining+=6000*bonus;g->index++;
    }
    // R16 remains playable at zero. Never charge time from a later bonus.
    if(g->remaining>0)g->remaining-=100;
    if(bonus>0)g->shown=g->remaining-6000*bonus;
    if(g->life)g->life--;
    g->refillCue=0;
    if(!g->refilling){g->shown=g->remaining;return;}
    g->refillCue=(g->age%5)==0;++g->age;
    g->shown+=6000;
    if(g->shown>=g->remaining){g->shown=g->remaining;g->refilling=0;}
}
