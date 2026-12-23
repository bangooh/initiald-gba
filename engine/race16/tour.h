#include "../build/p28/options.h"
#include "../pack28/rows.h"
typedef struct {i16 curve,angle,horizon,grade;} Route;
typedef struct {i16 direction,metres,chevron,paint;} Cue;
typedef struct {
 const char *name,*direction,*caption;
 int sections,check[5],limit[4],entry,apex,exit;
 const Route *path;
 const Section *surface;
 const Edge *width;
 const u16 *turns;
 const i16 (*offset)[2];
 const u8 *map,*preview,*rails;
} Course;
#include "../build/tour/routes.h"
static unsigned courseId;
extern const u8 tourRoads[],tourColors[];
_Static_assert(sizeof(tour)/sizeof(*tour)==18,"course table size");
#define ACTIVE (tour[courseId])
#define ROAD_END ACTIVE.check[4]
#define GATE1 ACTIVE.check[1]
#define GATE2 ACTIVE.check[2]
#define GATE3 ACTIVE.check[3]
#define TURN_IN ACTIVE.entry
#define CLIP_POINT ACTIVE.apex
#define TURN_OUT ACTIVE.exit
#define edges ACTIVE.width
#define mesh ACTIVE.surface
// The menu canvas has been DMA-copied before this becomes a route.
#include "../look24/work.h"
static union {
    struct { u16 canvas[38400]; LookWork24 look; };
    Route road[9728];
} shared __attribute__((aligned(4)));
_Static_assert(sizeof(shared)==sizeof(Route)*9728,"menu workspace exceeds road storage");
static u16 turnIds[9714] __attribute__((aligned(4),section(".scratch")));
#define route shared.road
extern const Cue cueDict[];
#define CUE_AT(i) cueDict[turnIds[(i)]]
#define sweep ACTIVE.offset
#define nav ACTIVE.map
