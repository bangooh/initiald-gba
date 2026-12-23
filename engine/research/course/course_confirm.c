#include "course_confirm.h"

_Static_assert(sizeof(CourseConfirm)<=16,"keep the menu owner small");
static unsigned defaults(unsigned id){
    return id==8?CC_WET|CC_NIGHT:id==4?CC_NIGHT:0;
}
int cc_begin(CourseConfirm *s,unsigned mode,unsigned page,unsigned course,
             unsigned condition,unsigned held){
    if(!s||mode>CC_BUNTA||page>CC_RIVAL||course>8||condition>7)return 0;
    if(page!=CC_COURSE&&!(mode==CC_LEGEND&&page==CC_RIVAL)&&
       !(mode==CC_ATTACK&&page>=CC_ROUTE&&page<=CC_TIME))return 0;
    *s=(CourseConfirm){.previous=(uint16_t)(held&1023u),.mode=(uint8_t)mode,
        .page=(uint8_t)page,.course=(uint8_t)course,.condition=(uint8_t)condition};
    return 1;
}
int cc_ready(const CourseConfirm *s){return s->phase==CC_IDLE;}
CourseInput cc_poll(CourseConfirm *s,unsigned down){
    down&=1023u;
    unsigned hit=down&~(unsigned)s->previous;
    s->previous=(uint16_t)down;
    int dir=!!(down&CC_RIGHT)-!!(down&CC_LEFT),move=0;
    // Native at dt=1/60: 0.32 s, then 0.12 s. Each unit is 1/300 s.
    // At exact ties the source's double subtraction stays just positive.
    if(!dir){s->direction=0;s->wait=0;}
    else if(dir!=s->direction){move=dir;s->direction=(int8_t)dir;s->wait=96;}
    else if((s->wait-=5)<0){move=dir;s->wait+=36;}
    if(hit&(CC_A|CC_START))s->wait=96;
    if(!cc_ready(s))return (CourseInput){0};
    if(move){
        if(s->page==CC_ROUTE)s->condition^=CC_REVERSE;
        if(s->page==CC_WEATHER)s->condition^=CC_WET;
        if(s->page==CC_TIME)s->condition^=CC_NIGHT;
    }
    return (CourseInput){(uint16_t)hit,(int8_t)move};
}
void cc_course(CourseConfirm *s,unsigned id){
    if(!cc_ready(s)||s->page!=CC_COURSE||id>8)return;
    if(s->course!=id)s->badge=0;
    s->course=(uint8_t)id;
    if(id==8)s->condition|=CC_WET|CC_NIGHT;
}
static void pageTo(CourseConfirm *s,unsigned page){
    s->page=(uint8_t)page;s->age=s->frame=s->exitTick=s->badge=s->pulse=0;
    s->phase=page==CC_MODE?CC_DONE:CC_IDLE;
}
unsigned cc_buttons(CourseConfirm *s,unsigned hit){
    if(!cc_ready(s))return 0;
    unsigned events=0;
    if(hit&CC_B){
        // Native processes Back first. A simultaneous Confirm may accept
        // the preceding page. Returning to Mode ends this owner instead.
        unsigned next=s->page==CC_COURSE?CC_MODE:s->page==CC_RIVAL?CC_COURSE:
            s->page==CC_TIME&&s->course==8?CC_ROUTE:s->page-1;
        pageTo(s,next);events=CC_BACK|CC_NEW_PAGE;
    }
    if(cc_ready(s)&&(hit&(CC_A|CC_START))){
        s->phase=CC_HOLD;s->frame=0;events|=CC_ACCEPT;
    }
    return events;
}
static unsigned finish(CourseConfirm *s){
    s->phase=CC_DONE;s->frame=s->exitTick=0;
    return CC_LAUNCH;
}
unsigned cc_tick(CourseConfirm *s){
    if(s->phase==CC_DONE)return 0;
    if(s->age<8)s->age++;
    s->pulse=(uint8_t)((s->pulse+1)&7);
    if(s->mode==CC_BUNTA&&s->badge<34)s->badge++;
    if(s->phase==CC_IDLE)return 0;
    if(s->phase==CC_EXIT){
        if(++s->exitTick==1)return CC_RELEASE_MUSIC;
        if(s->exitTick==16)return CC_STOP_MUSIC|finish(s);
        return 0;
    }
    ++s->frame;
    if(s->page==CC_RIVAL){
        if(s->frame==1)return CC_RELEASE_MUSIC;
        return s->frame==135?finish(s):0;
    }
    if(s->mode==CC_BUNTA)return s->frame==122?CC_SET_BUNTA|finish(s):0;
    if(s->frame<31)return 0;
    if(s->mode==CC_LEGEND){pageTo(s,CC_RIVAL);return CC_OPEN_RIVALS|CC_NEW_PAGE;}
    if(s->page==CC_COURSE){
        s->condition=(uint8_t)defaults(s->course);
        pageTo(s,CC_ROUTE);return CC_NEW_PAGE;
    }
    if(s->page==CC_TIME||(s->page==CC_WEATHER&&(s->course==4||s->course==8))||
       (s->page==CC_ROUTE&&s->course==8)){
        s->condition|=(uint8_t)defaults(s->course);
        s->phase=CC_EXIT;s->exitTick=0;return 0;
    }
    pageTo(s,s->page+1);return CC_NEW_PAGE;
}
int cc_glow(const CourseConfirm *s){
    return s->phase!=CC_DONE&&(!cc_phase36(s)||(s->pulse&6));
}
unsigned cc_fade(const CourseConfirm *s){
    if(s->phase==CC_DONE)return 0;
    if(s->phase==CC_EXIT)return s->exitTick*17u;
    if(s->mode==CC_ATTACK)return 0;
    unsigned end=s->page==CC_RIVAL?130u:s->mode==CC_BUNTA?122u:31u;
    if(s->phase==CC_HOLD&&s->frame>=end-8){
        unsigned n=s->frame-(end-8)+1;
        return (n<8?n:8)*255u/8u;
    }
    return (8u-s->age)*255u/8u;
}
unsigned cc_phase36(const CourseConfirm *s){
    if(s->phase!=CC_HOLD&&s->phase!=CC_EXIT)return 0;
    return s->mode==CC_BUNTA&&s->frame<36?s->frame:36;
}
