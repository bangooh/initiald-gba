#ifndef R21_GRIP_H
#define R21_GRIP_H
// All distances Q12 metres on the GBA road plane. One steering row per
// course (both directions); car ID is the original ID, not the menu slot.
typedef struct {
    short front,rear,halfTrack,rearTrack,nose,tail,noseHalf,tailHalf;
    unsigned char type,historyMask,sumShift;
} GripShape21;
typedef struct {
    int primary,path;                              // Q30
    int yawKeep,pathKeep;                          // Q20
    int brake,coast,throttle,reversal;             // Q19 with rad/degree
    int surface,transfer,limit;                    // Q20
} GripChannel21;
#include "data.h"

static const GripShape21 *grip21;
static const GripChannel21 *channel21;
static int akinaSurface21,ignoreRoad24;
static unsigned steeringMask21;
// Native road.mode0C9015E0 is the opponent, never the player's model.
// A Bunta Challenge is remapped to 31 by initializeOriginalRival().
static inline void gripEnemy21(int enemy){
    ignoreRoad24=enemy==24 || enemy==25 || enemy==31;
    steeringMask21=masks21[enemy];
}
static void gripSelect21(int model,int condition){
    grip21=&shapes21[model];
    channel21=&channels21[condition>>1][model];
    akinaSurface21=(condition>>1)==3;
}
#endif
