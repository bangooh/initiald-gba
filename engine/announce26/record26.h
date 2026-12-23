#ifndef TOUR_RECORD26_H
#define TOUR_RECORD26_H
#ifndef TOUR26_ARCADE_FINISH
#define TOUR26_ARCADE_FINISH 1
#endif
// One bit per frozen target, in the order of OriginalResultsState bits 28..30.
typedef struct {unsigned prior[3],flags;} Records26;
static Records26 records26;
static unsigned improved26(const unsigned prior[3],unsigned frames){
    unsigned flags=0;
    for(unsigned i=0;i<3;i++)
        if(!prior[i]||frames<prior[i])flags|=1u<<i;
    return flags;
}
// Match the native magnitude clamp and digit truncation. Preserve the GBA
// video clock and subtract cumulative, individually measured checkpoints.
static int differenceTicks28(char text[10],unsigned a,unsigned b){
    unsigned d=a<b?b-a:a-b;
    unsigned ms=(d>3594000?3594000:d)/6u;
    text[0]=a<b?'-':'+';
    text[1]='0'+ms/60000;
    text[3]='0'+ms/10000%6;text[4]='0'+ms/1000%10;
    text[6]='0'+ms/100%10;text[7]='0'+ms/10%10;text[8]='0'+ms%10;
    return a<b;
}
static int difference26(char text[10],unsigned current,unsigned old){
    unsigned a=(unsigned)(((unsigned long long)current*26334000u+131072u)>>18);
    unsigned b=(unsigned)(((unsigned long long)old*26334000u+131072u)>>18);
    return differenceTicks28(text,a,b);
}
#if TOUR26_ARCADE_FINISH
// OriginalOfflineFinishPresentation, numeric mode 2. The race owns the
// controls. START is an edge and cannot be buffered during the first 120.
typedef struct {
    unsigned short counter;
    unsigned char phase,exitTick,remaining,selected,visible,blank;
} Finish26;
enum { F26_OFF,F26_AWAIT,F26_HOLD,F26_EXIT,F26_DONE };
static Finish26 finish26;
static void advance26(Finish26 *s,int goal,int start){
    s->visible=s->selected;
    if(s->phase==F26_AWAIT){s->phase=F26_HOLD;return;}
    if(s->phase==F26_HOLD){
        unsigned n=s->counter++;
        if(!goal)s->selected=6;
        else if(n<120||(!s->remaining&&s->selected<7))s->selected=3;
        else if(!(n%120)&&s->remaining){
            unsigned first=s->remaining&1?1u:s->remaining&2?2u:4u;
            s->remaining-=first;s->selected=first==1?7:first==2?8:9;
        }
        if(n>=120&&(n>600||start))s->phase=F26_EXIT;
        return;
    }
    if(s->phase==F26_EXIT){
        s->blank=(++s->exitTick<6);
        if(!s->blank)s->phase=F26_DONE;
    }
}
#endif
static void beginResults26(int full,int goal,int timed,unsigned frames){
    records26.flags=full&&goal?improved26(records26.prior,frames):0;
#if TOUR26_ARCADE_FINISH
    finish26=(Finish26){0};
    if(full&&timed){
        finish26.phase=F26_AWAIT;finish26.remaining=records26.flags;
        advance26(&finish26,goal,0);
    }
#else
    (void)timed;
#endif
}
static int resultsReady26(int frames){
#if TOUR26_ARCADE_FINISH
    if(finish26.phase)return finish26.phase==F26_DONE;
#endif
    return frames>=54;
}
#endif
