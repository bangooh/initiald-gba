#ifndef TOUR_RIVAL_YAW32
#define TOUR_RIVAL_YAW32
// tour.py stores 8192 units/revolution. The player's path and lookYaw
// are Q8 degrees. In Q10, these scale exactly by 45 and 4 respectively.
// arcade/cars/generate.py and rival24 use nine poses at 2.5 degree intervals.
static inline int storyPose32(int roadAngle,int cameraQ8){
    int offset=45*roadAngle-4*cameraQ8;
    int a=offset<0?-offset:offset;
    int steps=(a>=1280)+(a>=3840)+(a>=6400)+(a>=8960);
    return offset<0?4-steps:4+steps;
}
#endif
