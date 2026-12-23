#ifndef TOUR_CARD34_MENU
#define TOUR_CARD34_MENU
// OriginalCardCheck, final options page. One draft for the card. A
// commits it, B cancels it. The four real GBA controls fit a single page.
static u8 prefPanel34,prefRow34,prefDraft34;
static void menuPref34(int hit,int slot){
    unsigned shift=2*prefRow34-(prefRow34==3),count=prefRow34<2?3:2;
    if(hit&B){prefPanel34=0;return;}
    if(hit&(UP|DOWN)){
        prefRow34=(prefRow34+((hit&UP)?3:1))&3;
    }else if(hit&(LEFT|RIGHT)){
        unsigned mask=(count==3?3u:1u)<<shift;
        unsigned choice=(prefDraft34&mask)>>shift;
        choice=(hit&LEFT)?(choice?choice-1:count-1):(choice+1==count?0:choice+1);
        prefDraft34=(prefDraft34&~mask)|(choice<<shift);
    }else if(hit&(A|START)){
        if(prefDraft34!=options34)putPref34(slot,prefDraft34);
        options34=prefDraft34;prefPanel34=0;
    }
}
static void paintPref34(void){
    static const char *const labels[]={"RACE MUSIC","NAVIGATION","TIME DISPLAY","QUICK RETIRE"};
    static const char *const choices[][3]={{"NORMAL","OFF","FIXED AUTO"},{"MAP","OFF","WATER CUP"},{"FULL","SIMPLE",0},{"OFF","ON",0}};
    static const char *const note[][3]={
        {"L/R AT COURSE OR TIME SELECT","ONLY RACE MUSIC IS MUTED","REUSE THE LAST AUTO SONG"},
        {"SHOW THE COURSE MAP","HIDE NAVIGATION","SHOW THE WATER CUP"},
        {"TOTAL AND SECTION TIMES","TOTAL TIME ONLY",0},
        {"START PAUSES THE RACE","START + SELECT  /  TIMED SOLO",0}};
    unsigned last=0;
    fillBox(0,0,240,160,NAVY);
    ribbon(0,0,236,23,SEA);
    textRun(7,6,"CARD OPTIONS",DISPLAY_FACE,TEXT);
    char file[]="FILE 01";file[6]+=driverIndex;
    rightText(231,9,file,SMALL,TEXT);
    for(unsigned j=0;j<4;j++){
        int y=30+j*21,on=prefRow34==j;
        int n=(prefDraft34>>(2*j-(j==3)))&(j<2?3:1);
        if(on)last=n;
        fillBox(7,y,226,18,on?RED:RAISED);
        borderBox(7,y,226,18,on?TEXT:EDGE);
        textRun(14,y+5,labels[j],HEAVY,on?TEXT:ICE);
        rightText(226,y+5,choices[j][n],HEAVY,on?TEXT:GOLD);
    }
    centerText(120,119,note[prefRow34][last],SMALL,ICE);
    if(prefRow34==3&&last)centerText(120,130,"START PAUSE IS DISABLED",SMALL,GOLD);
    fillBox(0,142,240,18,SHADE);
    keyPrompt(5,147,"<>","CHANGE",SEA);
    keyPrompt(103,147,"A","SAVE",RED);
    keyPrompt(172,147,"B","CANCEL",EDGE);
}
#endif
