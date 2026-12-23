#ifndef TOUR_RETURN23_H
#define TOUR_RETURN23_H
#include "flow23.h"

static void prepareCard23(void){
    unsigned n=0,repeat=0,idx=0;
    fillBox(0,0,240,160,0);
    for(int y=0;y<160;y++){
        u16 *dst=screen+y*240+13;
        for(int x=0;x<214;x++){
            if(repeat)repeat--;
            else{
                idx=nibble23(n++);
                if(idx==15){idx=nibble23(n++);repeat=nibble23(n++)+3;}
            }
            dst[x]=endingPal23[idx];
        }
        if((y&15)==15)audioPump(1);
    }
}
#include "../credits25/roll25.h"
#include "../clear25/card.h"
static void buttons23(int next,int no){
    for(int i=0;i<2;i++){
        int x=10+111*i;
        ribbon(x,108,102,24,i==no?RED:SHADE);
        const char *label=next?(i?"COURSE SELECT":"RACE"):(i?"NO - TITLE":"YES");
        centerText(x+54,117,label,HEAVY,i==no?TEXT:MUTED);
    }
}
// 0F0600 draws floor(timer/60), centered without leading zeroes.
static void digits33(int seconds){
    fillBox(207,76,24,7,INK);
    taNumber(seconds>9?225:222,76,seconds,seconds>9?2:1);
}
static void drawChoice23(int next,int no,int seconds){
    taHeader(next?(rival.win>0?"NEXT RIVAL":"REMATCH"):"CONTINUE?",ACTIVE.caption,1);
    face19(enemy19,10,33);
    textRun(70,40,opponent19(),HEAVY,TEXT);
    textRun(70,54,model19(),SMALL,ICE);
    textRun(70,73,next?"BATTLE THIS RIVAL?":"KEEP THIS DRIVER?",NORMAL,TEXT);
    textRun(70,88,next?"RACE OR COURSE SELECT":draft.name,SMALL,GOLD);
    fillBox(206,67,26,25,INK);borderBox(206,67,26,25,SEA);
    digits33(seconds);
    buttons23(next,no);
    fillBox(14+111*no,133,98,2,GOLD);
    keyPrompt(8,146,"D-PAD","CHANGE",SEA);keyPrompt(104,146,"A","OK",RED);
    keyPrompt(166,146,"B",next?"COURSE":"TITLE",EDGE);
}
// Update only affected rows. A full card transfer for every countdown
// change or confirmation flash would extend the original choice interval.
static void repaint33(int next,int no,int old,int left,int *shown,int redrawMark,int visible){
    int seconds=left/60;
    if(old!=no)buttons23(next,no);
    if(*shown!=seconds)digits33(seconds);
    if(redrawMark||old!=no){
        fillBox(14,133,209,2,NAVY);
        if(visible)fillBox(14+111*no,133,98,2,GOLD);
    }
    blank();
    if(old!=no)dma(screen+108*240,VR(108*480),24*480);
    if(*shown!=seconds){dma(screen+76*240,VR(76*480),7*480);*shown=seconds;}
    if(redrawMark||old!=no)dma(screen+133*240,VR(133*480),2*480);
}
// Free play. Continue expires to NO even with a simultaneous A. Next
// Rival accepts the current option, including a last-tick change.
static int choose23(int next){
    int left=879,no=0,shown=left/60,old=0,mark=1;
    drawChoice23(next,no,shown);
    taPresent(screen,next?195:194);
    while(left){
        --left;
        repaint33(next,no,old,left,&shown,0,1);
        old=no;
        int hit=taButtons();
        if(hit&(UP|LEFT))no=0;
        if(hit&(DOWN|RIGHT|B))no=1;
        if((hit&(A|B|START))||!left){
            if(!next&&!left)no=1;
            break;
        }
        if(old!=no)soundChime(1870,3);
    }
    soundChime(1936,3);
    // OriginalLegendReturn freezes the Continue timer during confirmation,
    // then waits four credit ticks. DrawNextRival keeps counting down.
    for(int t=1;t<=(next?41:45);++t){
        if(next&&left)--left;
        int visible=t<=41&&!!(t&6);
        repaint33(next,no,old,left,&shown,visible!=mark,visible);
        old=no;mark=visible;
        taButtons();
    }
    return no;
}
static int return23(void){
    int musicStatus28=timeUp?2:rival.win>0?0:1;
    afterStart28(enemy19,mode19==CHALLENGE,musicStatus28,prev&START);
    rivalScene22(1);
    if(!musicStatus28||mode19==CHALLENGE||enemy19==30)afterClose28();
    // Native main.cpp::renderBuntaVisit sends completed Challenge results
    // straight to course selection within the current session.
    if(mode19==CHALLENGE)return NORMAL_MENU23;
    int won=rival.win>0;
    int dest=branch23(enemy19,timeUp?2:won?0:1,0,0);
    if(dest==ENDING23){ending23();return BACK_TITLE23;}
    if(dest==BACK_TITLE23)return BACK_TITLE23;
    if(won){
        if(courseClear23(courseId/2,enemy19,cleared19,twice19))clearedCard23();
        enemy19=nextRival23(enemy19,openMask27());
#undef route
        courseId=legends[enemy19].route;
#define route shared.road
        rivalScene22(0);
        // OriginalLegendReturn checks profile word 148, not this run's victory mask.
        dest=branch23(enemy19,0,1,loop27!=0);
        if(dest!=PROMPT23)return dest;
    }
    int firstNo=choose23(0);
    int secondNo=firstNo?0:choose23(1);
    int refusal=firstNo||secondNo;
    if(!won||refusal){
        int header=selectScript22(!won);
        playDialog22(!won,196,sceneResponse23(header,refusal));
    }
    if(musicStatus28)afterClose28();
    return destination23(firstNo,secondNo);
}
#endif
