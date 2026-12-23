#ifndef TOUR_POSE51
#define TOUR_POSE51
// Signed Q8 degrees. Both cars select from the same 53 player views.
static inline int playerPose51(int relative){
    int q=(mag(relative)+180)/360;
    return 26+(relative<0?-clamp(q,0,26):clamp(q,0,26));
}
static inline int steer51(void){
    return clamp(rnd(motion41.steer,5),-8,8);
}
#endif
