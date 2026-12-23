#ifndef TOUR_FLOW23_H
#define TOUR_FLOW23_H
// Native/src/original_legend_return.cpp. Use R22's post-award win and loss
// flags. These are decisions only: never apply a result from a display page.
#include "banks23.h"
enum { BACK_TITLE23=0, NORMAL_MENU23=1, COURSE_SELECT23=2, COURSE_LOAD23=3,
       ENDING23=4, PROMPT23=5 };
static int nextRival23(int id,unsigned wins){
    int next=id==30?0:id+1;
    return legendOpen(next,wins)?next:0;
}
static int courseClear23(int course,int enemy,unsigned wins,unsigned rematches){
    unsigned start=groups22[course*2],length=groups22[course*2+1];
    unsigned mask=((1u<<length)-1)<<start,bit=1u<<enemy;
    return (mask&bit)&&!(bit&rematches)&&(wins&mask)==mask;
}
static int branch23(int opponent,int status,int afterNext,int previouslyCompleted){
    if(afterNext)return opponent==30&&!previouslyCompleted?COURSE_LOAD23:PROMPT23;
    if(opponent==30)return status==2?BACK_TITLE23:ENDING23;
    return PROMPT23;
}
// Header index is the same as selectScript22(0) for the next rival, or
// selectScript22(1) for a defeat. Empty accepted pages 1/8/15 carry E only.
static const u8 *sceneResponse23(int header,int refusal){
    static const u8 column[]={0,4,8,0,0,0,2,6,10,12};
    return follow23+offset23[14*(header/10)+column[header%10]+refusal];
}
static int destination23(int firstNo,int secondNo){
    return firstNo?BACK_TITLE23:secondNo?COURSE_SELECT23:COURSE_LOAD23;
}
static unsigned nibble23(unsigned i){
    return (endingRle23[i>>1]>>((i&1)*4))&15;
}
#endif
