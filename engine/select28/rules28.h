#ifndef TOUR_RULES28_H
#define TOUR_RULES28_H
#include "../arcade/legend.h"
#include "data28.h"

// These are menu session states, never additional card fields.
enum { CARD28, WON28, ROLLED28 };

static inline int initialPick28(int course,unsigned wins,unsigned unlocked,int phase){
    int n=legendChoices(course,unlocked);
    if(!n)return 0;
    // OriginalLegendChoices tests the secret bits last, with highest priority.
    if(n>legendCount[course])return n-1;
    // refreshOriginalLegendCardProgress stores the old prefix before rollover.
    if(phase==ROLLED28)return n-1;
    // refreshOriginalLegendCourseProgress has counts 4,4,4,4,4,4,0,0,0.
    // For every course below 6 the base count minus one is already <=4.
    if(phase==WON28&&course>=6)return 0;
    int i=0;
    while(i+1<n&&(wins&(1u<<(legendFirst[course]+i))))i++;
    return i;
}

static inline int clearMark28(int id,int selected,unsigned wins,unsigned repeats){
    unsigned bit=1u<<id;
    if(selected||!(wins&bit))return 0;
    return (repeats&bit)?2:1;
}
#endif
