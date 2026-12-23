#undef route
#include "pace.h"
#include "legend.h"
#include "bunta.h"
#include "../rival24/light.h"
enum { STREET, ATTACK, CHALLENGE, QUICK, LINK_VS29 };
static unsigned otherSeat29,otherCar29;
static int clockLevel19=2;
// Native original_race_rules_data.inc, condition = course * 2 + direction.
static const u8 startSeconds19[5][18]={
#include "timers.h"
};
static int mode19, slot19, pick19, enemy19, level19, timer19;
static int lastAward,points19;
static unsigned stars19,cleared19,twice19,complete19;
static u8 attempts19[16];
static unsigned loop27;
static unsigned openMask27(void){return loop27?0x7fffffffu:cleared19;}
static int loss19(int id){return (attempts19[id>>1]>>(4*(id&1)))&15;}
static int starsAt(int slot){return (stars19>>(4*slot))&15;}
static const char *arcadeTitle(void){
    if(mode19==LINK_VS29)return "LINK BATTLE";
    return mode19==STREET?"LEGEND OF THE STREET":mode19==CHALLENGE?"BUNTA CHALLENGE":"RIVAL BATTLE";
}
static const char *opponent19(void){
    if(mode19==LINK_VS29)return otherSeat29?"PLAYER 2":"PLAYER 1";
    return mode19==QUICK?"GOLD AE86":legends[enemy19].name;
}
static const char *model19(void){
    if(mode19==LINK_VS29)return carsInfo20[otherCar29].code;
    return mode19==QUICK?"AE86":mode19==CHALLENGE?buntaModel(slot19,level19):legends[enemy19].model;
}
static const char *hudName(void){
    return mode19!=STREET?opponent19():enemy19==6?"TOKYO DUO":enemy19==5?"MAYA/SIMONE":
           enemy19==27?"EVO VI":opponent19();
}
#define route shared.road
#include "../build/poses19.h"
#ifndef S30_POSES
extern const u8 cars19[][9][2048] __attribute__((aligned(4)));
#endif
static int opponentPreset24(void){
    return preset24(mode19==CHALLENGE,enemy19,level19);
}
static int carBank19(void){
    return bank19[opponentPreset24()];
}
