#ifndef TOUR_MODEL24_H
#define TOUR_MODEL24_H
#include "data24.h"
// HLecture input, times in 1/6000 seconds. The sign tests mirror the
// native signed 32-bit views, including wraparound on timing subtraction.
typedef struct {
    unsigned course,model,status,manual,filtered,walls,ditches,topGear;
    float gas,brake,steering;
    unsigned finish,best,now[4],old[4];
} Input24;
typedef struct {unsigned kind,index,worst,timeout,random;} Advice24;

static float asFloat24(unsigned n){
    float x;__builtin_memcpy(&x,&n,4);return x;
}
static int predicate24(const Input24 *s,unsigned kind,unsigned index){
    const unsigned *limit=limits24+7*s->course;
    if(kind==0)switch(index){
        case 0:return (s->course<4||s->course>6)&&speeds24[s->model]&&s->manual&&!s->topGear;
        case 1:return 0;
        case 2:return s->steering<asFloat24(limit[3]);
        case 3:return 100.f-(s->gas+s->brake)*100.f>asFloat24(limit[2]);
        case 4:return (int)s->walls>(int)limit[4];
        case 5:return asFloat24(limit[0])>s->brake*100.f;
        case 6:return s->brake*100.f>asFloat24(limit[1]);
        default:return 1;
    }
    if(kind==1)switch(index){
        case 0:return (int)s->walls>=(int)limit[5];
        case 1:return 0;
        default:return s->best!=0;
    }
    switch(index){
        case 0:return !s->best||(int)s->best>(int)s->finish;
        case 1:return (int)(s->finish-s->best)<3000;
        default:return s->best!=0;
    }
}
static Advice24 analyze24(const Input24 *s,unsigned *seed){
    Advice24 out;
    out.kind=(int)s->status>1?0:(int)s->filtered>(int)limits24[7*s->course+6]?1:2;
    out.worst=0;out.random=0;out.timeout=out.kind==2?1679:1279;
    int maximum=0;
    for(unsigned i=0;i<sections24[s->course];++i){
        int delta=(int)(s->now[i]-s->old[i]);
        if(delta>maximum){maximum=delta;out.worst=i;}
    }
    unsigned count=out.kind?3:8,k=0;
    while(k<count&&!predicate24(s,out.kind,k))k++;
    if(out.kind==1&&k==3)k=(int)s->ditches>0?1:0;
    if(out.kind==2){
        if(k<2){
            out.random=1;*seed=*seed*0x41c64e6du+12345u;
            unsigned draw=(*seed>>16)&32767;
            k=k?2+draw%3:draw%2;
        }else k=5;
    }
    out.index=k;
    return out;
}
static const char *line24(const Input24 *s,Advice24 out,unsigned line){
    unsigned row=out.index+(out.kind==0?0:out.kind==1?8:11);
    if(!line&&(row==10||row==16))return adviceLines24[(s->course<2?51:54)+out.worst];
    return adviceLines24[3*row+line];
}
// Match the native stat renderer: round away from zero to 0.01 percent.
static unsigned percent24(float fraction){
    float value=(fraction*100.f)*100.f;
    if(value>=10000.f)return 10000;
    if(!(value>0.f))return 0;
    unsigned base=(unsigned)value;
    return base+(value>(float)base);
}
static unsigned framesTo6000_24(unsigned frames){
    return (unsigned)(((unsigned long long)frames*26334000u+131072u)>>18);
}
static void timing24(Input24 *s,const unsigned current[3],unsigned completed,unsigned finish,
                     const unsigned saved[3],unsigned previous){
    unsigned n=sections24[s->course],last=0,old=0;
    s->best=previous;s->finish=s->status>1?0:finish;
    for(unsigned i=0;i<4;i++)s->now[i]=s->old[i]=0;
    for(unsigned i=0;i+1<n;i++){
        if(previous){
            unsigned value=saved[s->course==1?1:i];
            s->old[i]=value-old;old=value;
        }
        if(i<completed){s->now[i]=current[i]-last;last=current[i];}
    }
    s->old[n-1]=old?previous-old:0;
    s->now[n-1]=s->status>1?0:finish-last;
}
#endif
