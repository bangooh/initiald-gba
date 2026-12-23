#ifndef GUTTER35_STRIP_H
#define GUTTER35_STRIP_H
// 30 connected 0x18 triangles in each Tsuchisaka mesh. Inner edge is
// X=0. Keep the slant of each cap and all 16 measured outer corners.
typedef struct {int s,x;} Outer35;
typedef struct {int begin,end;Outer35 edge[16];} Strip35;
#include "strip.h"
static inline int stripHit35(int course,int x,int s){
    if((unsigned)(course-14)>1)return 0;
    const Strip35 *p=strip35+(course&1);
    if(course==14)x=-x;
    if(x<=0||x>17500||s<p->begin-512||s>p->end+512)return 0;
    const Outer35 *a=p->edge;
    if(s<p->begin+512 && (s-p->begin)*a[0].x < x*(a[0].s-p->begin))return 0;
    if(s>p->end-512 && (s-p->end)*a[15].x > x*(a[15].s-p->end))return 0;
    // Cells are within 128 Q12 units of a two-metre lattice in mapping.py.
    int i=(s-a[0].s)>>13;
    if(i<=0)i=0;else if(i>=15)i=14;
    if(i>0&&s<a[i].s)--i;
    else if(i<14&&s>a[i+1].s)++i;
    a+=i;
    return (x-a[0].x)*(a[1].s-a[0].s)<=(s-a[0].s)*(a[1].x-a[0].x);
}
#endif
