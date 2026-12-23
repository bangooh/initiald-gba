#ifndef GUTTER24_H
#define GUTTER24_H
// Host and GBA use signed wheel position in Q12 metres. Only the original
// conditions 6 and 7 qualify for the Akina gutter feedback event. This
// lookup never writes contact state or changes the wall solver.
typedef struct { unsigned short at,lo,hi; } GutterNode24;
#include "gutter_data24.h"
static __attribute__((noinline,unused)) unsigned gutter24(int course,int xQ12,int sQ12){
    if((unsigned)course-6u>1u || (unsigned)sQ12>GUTTER_END24 ||
       (unsigned)xQ12+32768u>65536u)return 0;
    int rev=course&1;
    int x=xQ12<0?-xQ12:xQ12;
    if(x<GUTTER_MIN24 || x>GUTTER_MAX24)return 0;
    int s=rev?GUTTER_REVERSE24-sQ12:sQ12;
    if((unsigned)s>=GUTTER_END24)return 0;
    unsigned q=(unsigned)s>>9;
    const unsigned short *index=gutterIndex24[(xQ12>0)^rev]+(q>>7);
    int l=index[0],r=index[1];
    while(l<r){
        int mid=(l+r+1)>>1;
        if(gutterNodes24[mid].at<=q)l=mid;
        else r=mid-1;
    }
    const GutterNode24 *p=gutterNodes24+l;
    int lo=p->lo,hi=p->hi;
    int d=p[1].at-p[0].at;
    int t=s-(p[0].at<<9);
    if(!lo || !p[1].lo){
        // Never interpolate across an absent span. Resolve each cap
        // halfway between the last hit and the first miss.
        if(!lo){
            if(t<(d<<9)-256)return 0;
            lo=p[1].lo;hi=p[1].hi;
        }else if(t>=256)return 0;
    }else{
        int f=(t*gutterInv24[d]+2048)>>12;
        lo+=((p[1].lo-lo)*f+2048)>>12;
        hi+=((p[1].hi-hi)*f+2048)>>12;
    }
    return x>=lo && x<=hi ? 0x20u : 0;
}
#endif
