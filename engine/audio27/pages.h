#ifndef RESULT_PAGES_27
#define RESULT_PAGES_27
#include "timing.h"
#include "../tune22/names32.h"
// The card is already settled. These functions own presentation only.
static int panelPage27(int pageID,int buy,int closed){
    if((pageID==201&&BATTLE&&mode19!=QUICK)||pageID==205)return 1;
    if(pageID==206&&(grant22.kind!=3||(closed&&buy)))return 2;
    return 0;
}
static void amountRow27(int id,int balance,int ink){
    int y=id==205?97:id==206?126:129;
    int bg=id==205?SEA:NAVY;
    char text[14];
    fillBox(149,y,81,7,bg);
    writeAmount19(text,balance,0);
    rightText(id==205?226:id==206?224:228,y,text,HEAVY,ink);
}
static void noteRow27(const char *label,int ink){
    fillBox(4,123,232,13,NAVY);
    centerText(120,127,label,SMALL,ink);
}
static void initialPanel27(int id){
    if(id!=206)amountRow27(id,points19-lastAward,id==205?GOLD:TEXT);
    else if(grant22.kind==3)amountRow27(id,points19+(int)grant22.price,GOLD);
    else noteRow27(grant22.kind==1?"BASIC TUNING":"PERFORMANCE TUNING",ICE);
}
static void mandatoryRow27(int t,int cue){
    if(cue==6){
        int installed=1+(t-183)/243;
        if(grantRows22>1){
            char line[]="UPGRADES INSTALLED 00 / 00";
            twoDigits(line+19,installed);twoDigits(line+24,grantRows22);
            noteRow27(line,GOLD);
        }else noteRow27("UPGRADE INSTALLED",GOLD);
    }else if(cue==13){
        Offer22 o=tuneNext22(&tuning22,draft.model);
        char line[24]="NEXT UPGRADE   ";
        writeAmount19(line+15,o.threshold,0);
        noteRow27(line,ICE);
    }else if(t==183+243*(grantRows22-1)+204&&cue==12)
        noteRow27("BASIC TUNING COMPLETE",GOLD);
    else if(cue==11)noteRow27(grant22.kind==1?"BASIC TUNING":"PERFORMANCE TUNING",GOLD);
    else if(cue==12){
        // The first chained description arrives 182 ticks after install.
        // Subsequent rows keep the same 243-tick spacing as upgrade27.
        int index=t<365?0:1+(t-365)/243;
        if(index>=grantRows22)index=0;
        noteRow27(grantName32(&grant22,draft.model,tuning22.package,index),ICE);
    }
}
// One original animation sample, including its VBlank. Shared by
// the TA watcher and the automatic Legend/Bunta result owner.
static __attribute__((noinline)) void panelTick27(int id,int remaining,int t,int *flashes){
    int kind=grant22.kind,blink=*flashes;
    int y=-1,h=7;
    if(id!=206){
        if(t==31)panelCue27(5,0);
        if(notice27(t,kind))effect(S_NOTICE24);
        if(t>=31&&t<=392){
            unsigned value=amount27(t,(unsigned)(points19-lastAward),resultDelta27);
            int reached=kind&&kind<=2&&value>=grant22.threshold;
            if(reached)++blink;
            if(t<=91||t==392||(reached&&(blink%30==20||blink%30==0))){
                int bg=id==205?SEA:NAVY;
                int ink=id==205||reached?GOLD:TEXT;
                if(reached&&blink%30>=20&&t!=392)ink=bg;
                amountRow27(id,(int)value,ink);
                y=id==205?97:129;
            }
        }
    }else if(kind==3){
        int cue=debitCue27(t,878-remaining);
        if(cue&&(cue!=5||t<126))panelCue27(cue,1);
        if(t>=123&&t<=182){
            amountRow27(id,(int)debit27(t,points19,grant22.price),GOLD);
            y=126;
        }
    }else{
        int cue=upgrade27(t,kind,grantRows22,tuning22.flags);
        if(cue){
            panelCue27(cue,0);
            mandatoryRow27(t,cue);
            y=123;h=13;
        }
    }
    blank();
    if(y>=0)dma(screen+240*y,VR(480*y),480*h);
    *flashes=blink;
}
// Present only dirty rows. The prior controls and the replay deadlines
// stay live throughout the animation, including during the leading hold.
static __attribute__((noinline)) int watchPanel27(int id,int remaining){
    int hit=0,blink=0;
    for(int t=0;;){
        panelTick27(id,remaining,t,&blink);
        hit=taButtons();
        if(hit&(A|START|B))break;
        // Avoid signed overflow on an unattended results page.
        if(t<366+243*grantRows22+32)++t;
    }
    stopPanel27();
    return hit;
}
#endif
