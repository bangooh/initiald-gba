#ifndef POWER21_DRIVE_H
#define POWER21_DRIVE_H
// Original E52E..EA42. Called after contact.h and before angular.h. The
// linear engine coupling cancels in the velocity step, so convergence can
// be evaluated directly in speed space without a divide on ARM7TDMI.
static int engine(unsigned keys,int u){
    int gear=car.gear,edge=(keys&~car.previous)&(L|R);
    int speed=car.v*4096+car.velFrac;
    const PowerCurve21 *p=powerCurve21;
    if(car.shift)car.shift--;
    if(car.manual){
        gear=clamp(gear+(edge==R)-(edge==L),0,p->count-1);
    }else{
        gear=power21Auto(speed);
        if(gear<car.gear && speed>p->gears[gear].down)gear=car.gear;
        // E682..E6CC. AT and saved AT+ use the same L edge, even with R.
        if(edge&L)car.hold=60;
        if(car.hold){if(gear)gear--;car.hold--;}
    }
    if(car.gear!=gear)car.shift=6;
    car.gear=gear;car.previous=keys;
    // Original E452..E4E6. Per-tick m/s losses converted to Q20 km/h.
    int norm=power21Norm(speed);
    int loss=mul(norm,3775,20)+((keys&B)?mul(1048576-norm,868221,20):0);
    if(FORCED_STOP)loss+=1358955;
    loss+=wallLoss(u);
    if(car.frames>1&&!(car.grounded&3))loss=0;
    speed-=loss;
    const PowerGear21 *g=&p->gears[gear];
    int target=(keys&A)&&!FORCED_STOP?g->full:g->idle;
    int rate=g->fall;
    if(target>speed){
        rate=g->rise;
        if(gear&&speed<g->low)rate>>=1;
        else if(speed>g->boostFrom&&speed<g->boostTo)rate*=2;
    }
    int step=mul(target-speed,rate,28);
    // +18 tracks filtered revs, +1C smoothes the tach separately. Preserve
    // sub-RPM state; integer-only (target - rpm)/20 sticks 19 RPM too early.
    int tach=mul(speed+2*step,g->rpmPerKmh,30);
    if(tach<800*256)tach=800*256;
    tach+=mul(car.force[car.velocityYaw>0?2:3],914286,20);
    if(tach<800*256)tach=800*256;
    if(car.frames<=1){powerTach21=car.rpm*256;powerPhase21=0;}
    powerTach21+=(tach-powerTach21)/20;
    int excess=powerTach21-p->base*256;
    if(excess>50*256){
        // Sine argument in original_math is in radians. Use unsigned turns
        // Q32 and the same interpolated quarter-wave as the road projection.
        powerPhase21+=excess>4000*256?(unsigned)(excess>>8)*683565276u:2661902050u;
        int phase=(int)(((unsigned long long)powerPhase21*92160u)>>32);
        powerTach21=(p->base+100)*256+mul(sine12(phase),clamp(excess/2,0,200*256),15);
    }
    car.rpm=(powerTach21+128)>>8;
    speed+=step;
    if(speed<0)speed=0;
    int next=rnd(speed,12);
    car.velFrac=speed-next*4096;
    return next-car.v;
}
#endif
