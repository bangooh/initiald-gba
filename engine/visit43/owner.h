// GBA adapter to the Native-verified research/course state machine.
// Front-end movement still owns the SRAM view, weather and forced night.
#ifndef TOUR_VISIT43_H
#define TOUR_VISIT43_H
#include "../research/course/course_confirm.c"

_Static_assert(UI_RIVAL-UI_COURSE==CC_RIVAL && STREET==0 && ATTACK==1 && CHALLENGE==2,
               "course-confirm page/mode mapping changed");

static void shade43(unsigned alpha){
    REG(0x54)=(alpha+8)>>4;
    REG(0x50)=alpha?0x00c4:0;
}
static __attribute__((noinline)) void mark43(CourseConfirm *c){
    // Pulse the selected item on a single Mode 3 scanline pair rather
    // than repainting the entire 76,800-byte canvas at the display rate.
    int x=11,y=114,w=96;
    if(page==UI_COURSE&&mode19!=ATTACK){
        int tab=mode19==CHALLENGE?27:24;
        x=12+slot19*tab;w=tab-2;y=112;
    }else if(page==UI_RIVAL){x=10;w=54;y=112;}
    else if(page==UI_COURSE||page==UI_ROUTE){x=125;w=96;y=92;}
    else if(page==UI_WEATHER){x=9+rainMode*173;w=49;y=74;}
    else if(page==UI_TIME){x=9+draft.night*113;w=104;y=99;}
    int n=(w*cc_phase36(c)+35)/36;
    int color=cc_glow(c)?GOLD:SEA;
    for(int j=0;j<2;j++){
        volatile u16 *dst=(volatile u16*)VR(0)+(y+j)*240+x;
        for(int i=0;i<n;i++)dst[i]=color;
    }
}
// AA0 argument 8. Reuse the music-only gain path before effects are
// mixed. Native gives the command timing, the release curve is local.
static void release43(CourseConfirm *c,unsigned events){
    if(music.score!=M_SELECT)return;
    if(events&CC_STOP_MUSIC){menuAudio(-1);return;}
    int n=c->phase==CC_EXIT?c->exitTick:c->page==CC_RIVAL?c->frame:0;
    if(n>0&&n<=8)music.looped=ENDING_FADE25|(unsigned)(127-15*n);
    if(n==9)menuAudio(-1);
}
static __attribute__((noinline)) int courseTick43(CourseConfirm *c,int keys,int previous,int *redraw){
    if(c->phase==CC_DONE){
        unsigned flags=(courseId&1)|(!!ROAD_WET<<1)|(draft.night<<2);
        cc_begin(c,mode19,page-UI_COURSE,courseId/2,flags,previous);
    }
    CourseInput input=cc_poll(c,keys);
    int hit=(input.hit&~(LEFT|RIGHT))|(input.move<0?LEFT:input.move>0?RIGHT:0);
    unsigned flags=0;
    if(hit){
        soundChime((hit&B)?1780:(hit&(A|START))?1936:1870,3);
        // The GBA L/R, SELECT, up/down, Free Run and rankings paths are
        // active only before confirmation. The captured key never leaks.
        int edit=hit&~(A|B|START);
        if(edit){
            handleMenu(edit);
            if(page==UI_COURSE)cc_course(c,courseId/2);
            c->previous=prev; // browseRankings may have consumed inputs
            *redraw=1;
        }
        flags=cc_buttons(c,hit);
        if(flags&CC_BACK){
            handleMenu(B);
            *redraw=1;
        }
    }
    unsigned tickEvent=cc_tick(c);
    report[58]=((unsigned)c->phase<<24)|(c->frame<<8)|c->exitTick;
    // Remain black during the first loading/dialog decode.
    shade43((tickEvent&CC_LAUNCH)?255:cc_fade(c));
    if(c->phase==CC_EXIT||c->phase==CC_HOLD)mark43(c);
    release43(c,tickEvent);
    if(tickEvent&(CC_LAUNCH|CC_NEW_PAGE)){
        // Reuse the existing transition once, at the completion boundary.
        // In particular this sets the actual route, not the menu slot.
        *redraw=1;
        return handleMenu(A);
    }
    return 0;
}
#endif
