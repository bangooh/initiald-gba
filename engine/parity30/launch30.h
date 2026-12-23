#ifndef LAUNCH30_H
#define LAUNCH30_H
// Solo COUNT owns a neutral transmission. Public gear indices remain 0..5.
// OriginalHUD draws the first gear tile even for neutral (original_hud.cpp:183).
static int soloStart30(void){
    return !stage && (mode19==STREET || mode19==ATTACK || mode19==CHALLENGE);
}

static int launchRev30;  // filtered18 in Q12 RPM. powerTach21 holds tach1c in Q8.
static __attribute__((noinline)) void rev30(int gas){
    // Native original_transmission.cpp:166..240. Only gear 0 feeds its own
    // previous filtered RPM back into the calculation. Gear 1 recouples to
    // road speed on GO. Neither wheel speed nor powertrain loss is staged.
    int model=drivingModel20,base=power21Base();
    int delta=(gas?base-500:800)*4096-launchRev30;
    if(delta>0){
        // All 36 authored rows, including AE86 override, checked in check.cpp.
        // Profile offset 32 has divisor 9 on seven stock cars, otherwise 10.
        int quick=model==5||model==8||model==12||model==18||
                  model==26||model==28||model==34;
        int upper=(base==12000?10500:base-1000)*4096;
        if(launchRev30<3500*4096)delta>>=1;
        else if(launchRev30>upper-2500*4096 && launchRev30<upper)delta*=2;
        launchRev30+=mul(delta,quick?1864135:1677722,24);
    }else launchRev30+=rnd(delta,5); // offset 60, divisor 32
    int target=rnd(launchRev30,4);
    if(target<800*256)target=800*256;
    powerTach21+=(target-powerTach21)/20;
    car.rpm=(powerTach21+128)>>8;
}
static void warmup30(void){
    // original_race_start.cpp:24 and main.cpp:1980. The frozen raw gas
    // gate stays closed for all 60 warmup ticks even if A was held.
    launchRev30=powerTach21=0;
    for(int i=0;i<60;i++)rev30(0);
}
static void neutral30(unsigned buttons,int at){
    int gas=!!(buttons&A);
    int down=!!(buttons&~car.previous&L);
    rev30(gas);
    // Maintain the steering response and actual rolling throttle history,
    // right-aligned so RUN frame 1 evicts the oldest sample from slot 0.
    // At rest the wheels may turn. Chassis pose and race clock stay fixed.
    steerRack(!!(buttons&RIGHT)-!!(buttons&LEFT));
    car.frames=1+(((unsigned)at-180u)&grip21->historyMask);
    dynamics(gas,!!(buttons&B),down);
    car.frames=0;
    car.path=-car.slip;
    if(!car.manual&&down)car.hold=60;
    if(car.hold)--car.hold;
    car.previous=buttons;
}
static void engage30(unsigned buttons){
    // MT starts in neutral: either edge at GO still selects first, never
    // second. AT passes the GO edge through to its ordinary 60-tick hold.
    if(car.manual)car.previous=buttons;
}
#endif
