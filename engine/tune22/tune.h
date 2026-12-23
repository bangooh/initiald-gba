#ifndef ORIGINAL_TUNE_22
#define ORIGINAL_TUNE_22
// Compact profile +152..166, followed by bits 10 and 11 of flags +1180.
// A driver file represents an accepted card. The RNG is supplied by its owner.
typedef struct {
    unsigned char package,step,optional,cooldown,parts[8],level,mask,special,flags;
} Tune22;
typedef struct {int kind;unsigned threshold;int slot,value;unsigned price;const char *name;} Offer22;
typedef struct {unsigned short first,count,extra,extras;} TuneIndex22;
typedef struct {unsigned short first,count;} TuneCourse22;
typedef struct {unsigned char slot,value,cost,name;} TunePart22;
#include "shop_data.h"
static inline int tuneCount22(int model){
    return (unsigned)model<35?tuneModels22[model].count:0;
}
static inline int tuneSteps22(int model,int package){
    if((unsigned)package>=(unsigned)tuneCount22(model))return 0;
    return tuneCourses22[tuneModels22[model].first+package].count;
}
static inline int tuneOverride22(const Tune22 *t,int model){
    return model==0 && t->level>4 && t->package<=2;
}
static inline int tuneSoundLevel22(const Tune22 *t){
    return t->level>4?4:t->level>2?3:t->level>1?2:!!t->parts[6];
}
static inline int tuneValid22(const Tune22 *t,int model){
    if((unsigned)model>=35||t->package>=tuneModels22[model].count||t->flags>3||t->flags==2)return 0;
    if(t->step>=((t->flags&1)?58:tuneSteps22(model,t->package)))return 0;
    if(t->level>75||t->cooldown>2||t->special>3||t->optional>=((tuneModels22[model].extras)?tuneModels22[model].extras:1))return 0;
    for(int i=0;i<8;i++)if(t->parts[i]>6)return 0;
    return 1;
}
static inline Offer22 tuneNone22(void){Offer22 x={0,0,0,0,0,""};return x;}
static inline Offer22 tuneBasic22(int model,int package,int step){
    if((unsigned)step>=(unsigned)tuneSteps22(model,package))return tuneNone22();
    const TunePart22 *r=tuneParts22+tuneCourses22[tuneModels22[model].first+package].first+step;
    Offer22 o={1,r->cost*1000u,r->slot,r->value,0,tuneNames22[r->name]};return o;
}
static inline Offer22 tuneNext22(const Tune22 *t,int model){
    if((unsigned)model>=35 || (t->flags&2))return tuneNone22();
    if(!(t->flags&1))return tuneBasic22(model,t->package,t->step);
    if(t->step>=58)return tuneNone22();
    Offer22 o={2,135000u+15000u*t->step,8,6+t->step,0,tuneNames22[tuneLevels22[model][t->step]]};return o;
}
static inline Offer22 tuneOptional22(const Tune22 *t,int model){
    if((unsigned)model>=35||t->optional>=tuneModels22[model].extras)return tuneNone22();
    const TunePart22 *r=tuneExtra22+tuneModels22[model].extra+t->optional;
    Offer22 o={3,0u,r->slot,r->value,r->cost*1000u,tuneNames22[r->name]};return o;
}
static inline unsigned tuneRand22(unsigned *seed){
    *seed=*seed*0x41c64e6du+12345u;
    return (*seed>>16)&32767;
}
static inline void tuneRepair22(Tune22 *t){
    // The generated data asserts all 35 performance ladders have levels 6..63.
    int next=t->level<6?0:t->level-5;
    if(next>=58){next=57;t->flags|=2;}
    t->step=(unsigned char)next;
}
static inline void tuneChange22(Tune22 *t,int model,int package){
    if((unsigned)package>=(unsigned)tuneCount22(model)||package==t->package)return;
    for(int i=0;i<8;i++)t->parts[i]=0;
    t->package=(unsigned char)package;t->mask=t->cooldown=t->optional=0;
    if(package!=tuneCount22(model)-1){t->step=t->flags=0;}
    else if(!(t->flags&1)){
        t->step=t->level;
        // Switching to NORMAL from a restarted body package with a retained
        // level >=5 leaves no basic steps. Keep the saved level in range.
        if(t->step>=5){t->flags|=1;tuneRepair22(t);}
    }
}
static inline int tuneInstalled22(const Tune22 *t,Offer22 o){
    return (o.slot==9?t->mask:t->parts[o.slot])==o.value;
}
static inline Offer22 tunePrepare22(Tune22 *t,int model,unsigned points,unsigned *seed){
    if(!tuneValid22(t,model))return tuneNone22();
    unsigned n=tuneModels22[model].extras;int available=0;
    Offer22 opt=tuneNone22();
    if(n){
        unsigned attempts=0;
        do {
            t->optional=(unsigned char)(tuneRand22(seed)%n);
            opt=tuneOptional22(t,model);
            if(attempts==n){t->optional=0;break;}
            if(!tuneInstalled22(t,opt)){available=1;break;}
            ++attempts;
        }while(1);
    }
    if((t->flags&3)==1&&t->level>6+t->step)tuneRepair22(t);
    Offer22 o=tuneNext22(t,model);
    if(o.kind&&points>=o.threshold)return o;
    if(t->flags&1){
        if(available && t->cooldown>1 && points>=opt.price){
            t->cooldown=0;return opt;
        }
        if(t->cooldown<=1)t->cooldown++;
    }
    return tuneNone22();
}
static inline void tuneAdvance22(Tune22 *t,int model){
    if(++t->optional>=tuneModels22[model].extras)t->optional=0;
}
static inline void tuneOne22(Tune22 *t,int model,Offer22 o){
    int slot=o.slot,package=t->package,value=o.value;
    if(slot==8){
        int fourth=model==4||model==18||(model==22&&package==1)||(model==25&&package!=0)||model==26||model==30;
        if(((model==19||model==1)&&package==0&&value==5)||
           (fourth&&value==4&&package!=tuneCount22(model)-1))t->special=1;
        t->level=t->level<value?(unsigned char)value:(unsigned char)(package+1);
    }else if(slot==9)t->mask=(unsigned char)(2*t->mask+1);
    else {
        int part=package+1;
        if(((model==3&&package==3)||(model==4&&package==2))&&slot==7)part=1;
        else if(model==1&&package==0&&slot==1)part=2;
        else if((model==1&&package==2&&slot==6)||(model==16&&package==1&&slot==7)||(model==15&&package==1&&slot==2))part=package;
        t->parts[slot]=(unsigned char)part;
    }
    if(slot==7)t->optional=(unsigned char)(package+2);
    int count=tuneSteps22(model,package);
    while(++t->step<count){
        Offer22 next=tuneBasic22(model,package,t->step);
        if(next.slot!=8||t->level<next.value)break;
    }
    if(t->step>=count){t->flags|=1;tuneRepair22(t);}
}
static inline int tuneApply22(Tune22 *t,int model,int command,unsigned *points){
    if(!tuneValid22(t,model))return 0;
    if(command==3||command==4){
        Offer22 opt=tuneOptional22(t,model);
        if(!opt.kind)return 0;
        if(command==3){
            if(*points<opt.price)return 0;
            *points-=opt.price;
            if(opt.slot==9)t->mask=(unsigned char)opt.value;
            else t->parts[opt.slot]=(unsigned char)opt.value;
        }
        tuneAdvance22(t,model);
        if(command==4&&t->optional==t->parts[7])tuneAdvance22(t,model);
        return 1;
    }
    Offer22 o=tuneNext22(t,model);
    if(!o.kind||o.kind!=command||*points<o.threshold)return 0;
    if(command==2){
        t->level=(unsigned char)o.value;
        if(t->step<57)t->step++;else t->flags|=2;
        return 1;
    }
    // Equal-threshold basic rows chain during the same result child. The
    // performance child, even with a large balance, instead grants one row.
    unsigned current=o.threshold;int count=0;
    do{tuneOne22(t,model,o);count++;o=tuneNext22(t,model);}
    while(o.kind==1&&o.threshold==current);
    return count;
}
#endif
