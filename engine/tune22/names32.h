#ifndef TOUR_NAMES32
#define TOUR_NAMES32
#include "tune.h"
// Read the same-price run in the original package. Do not walk backwards
// from the saved cursor. Applying an upgrade can skip a retained level,
// or switch the cursor to the performance table. audit/names32.c checks
// every start row and retained level against the actual mutation routine.
static const char *grantName32(const Offer22 *first,int model,int package,int index){
    if(index<=0 || first->kind!=1)return first->name;
    int n=tuneSteps22(model,package);
    if(index>=n)return first->name;
    const TunePart22 *r=tuneParts22+tuneCourses22[tuneModels22[model].first+package].first;
    for(int i=0;i+index<n;i++,r++){
        if(r->slot==first->slot && r->value==first->value &&
           r->cost*1000u==first->threshold && r[index].cost==r->cost)
            return tuneNames22[r[index].name];
    }
    return first->name;
}
#endif
