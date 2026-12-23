// The link session exists outside arcade settlement. The only untrusted
// data are button masks, a validated car descriptor and allowed race flags.
#define TOUR_ASYNC30 1
#include "../cable29/link29.h"
#undef TOUR_ASYNC30
#include "../vsrules29/rules29.h"
#include "../twin29/twin.h"
enum { LINK_LOST29=-4, LINK_END29=-5, LINK_MISMATCH29=-6,
       LINK_HELLO29=0x2941, DAYLIGHT29=64, SPEEDUP29=128, BODY29=256 };
typedef struct {
    unsigned mode,local,active,init,ready,serial,wait,stamp,pairs;
    u16 buttons[2],sig,pending;
    int ok;
    VsClock29 clocks[2];
    TwinSeat29 seats[2];
    int outcome;
} Versus29;
static Versus29 vs29;
#include "../render29/render.h"
static void startLinkRace29(void){
    vs29.init=vs29.ready=vs29.serial=vs29.wait=vs29.pairs=0;
    vs29.outcome=VS_WAIT29;
    vs29.buttons[0]=vs29.buttons[1]=0;
    for(int i=0;i<2;i++)vsResetClock29(&vs29.clocks[i],courseId,ROAD_WET);
    if(!twinStart29(vs29.local,vs29.seats)){
        vs29.outcome=LINK_MISMATCH29;
        return;
    }
    twinBoost29(vs29.mode&SPEEDUP29);
    twinCollisions29(vs29.mode&BODY29);
    clockStart(&gateClock,vsSeconds29(courseId,ROAD_WET));
    event=0;tick=0;
    vs29.sig=twinSignature29();
}
// A ready P1 arms its next packet immediately. Before the peer is
// present, keep both menus responsive at their own display rate.
static inline void slotWait30(void){
    if((REG(0x128)&12)!=12)videoBlank();
}
