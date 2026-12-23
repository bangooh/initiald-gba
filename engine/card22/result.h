#include "../tune22/names32.h"
// Show every different part on entry and when revisiting the result. A
// multi-piece kit with one repeated label still gets its original count.
static void grantTitle32(void){
    const char *labels[3]={grant22.name};
    int n=1;
    for(int i=1;i<grantRows22 && i<3;i++){
        const char *name=grantName32(&grant22,draft.model,tuning22.package,i);
        if(name!=labels[n-1])labels[n++]=name;
    }
    if(n==1){
        centerText(120,110,grant22.name,fitFace20(grant22.name,224),TEXT);
        return;
    }
    int gap=1+textRun(0,0," + ",SMALL,-1);
    int width=gap*(n-1)-1;
    for(int i=0;i<n;i++)width+=1+textRun(0,0,labels[i],SMALL,-1);
    int x=120-(width>>1);
    for(int i=0;i<n;i++){
        if(i)x+=1+textRun(x,111," + ",SMALL,GOLD);
        x+=1+textRun(x,111,labels[i],SMALL,TEXT);
    }
}
// Result has already settled. Only the optional part awaits a decision.
static void drawGrant22(int yes,int closed){
    int optional=grant22.kind==3;
    char label[18],amt[16];
    courseName22(label,draft.model,tuning22.package);
    taHeader(optional?"PARTS SHOP":"TUNING",label,1);
    fillBox(7,29,226,77,SHADE);
    fillBox(7,29,3,77,GOLD);
    // A pending optional item is previewed only while YES is highlighted.
    Tune22 shown=tuning22;
    if(optional&&!closed&&yes){
        if(grant22.slot==9)shown.mask=(u8)grant22.value;
        else if((unsigned)grant22.slot<8)shown.parts[grant22.slot]=(u8)grant22.value;
    }
    drawLook24(draft.model,draft.paint,67,68,113,&shown);
    textRun(128,37,carsInfo20[draft.model].code,HEAVY,ICE);
    textRun(128,52,optional?(closed?(yes?"INSTALLED":"DECLINED"):"OPTIONAL PART"):
            grant22.kind==2?"PERFORMANCE":"BASIC TUNING",SMALL,GOLD);
    char stageText[]="LEVEL 00";twoDigits(stageText+6,tuning22.level);
    textRun(128,64,stageText,NORMAL,TEXT);
    textRun(128,79,optional?"COST":"POINTS",SMALL,ICE);
    writeAmount19(amt,optional?(int)grant22.price:points19,0);
    rightText(223,88,amt,HEAVY,GOLD);
    grantTitle32();
    if(optional&&!closed){
        writeAmount19(amt,points19,0);
        textRun(10,127,"PTS",SMALL,ICE);textRun(35,126,amt,NORMAL,GOLD);
        for(int i=0;i<2;i++){
            int x=132+i*49;
            fillBox(x,122,45,14,(yes==i)?RED:SEA);
            centerText(x+22,126,i?"YES":"NO",SMALL,TEXT);
        }
        keyPrompt(8,146,"<>","CHANGE",SEA);keyPrompt(106,146,"A","OK",RED);keyPrompt(171,146,"B","PASS",EDGE);
    }else{
        if(optional){
            writeAmount19(amt,points19,0);
            textRun(14,128,"BALANCE",SMALL,ICE);rightText(224,126,amt,HEAVY,GOLD);
        }else if(grantRows22>1){
            char group[]="00 UPGRADES INSTALLED";twoDigits(group,grantRows22);centerText(120,127,group,SMALL,GOLD);
        }else centerText(120,127,"UPGRADE INSTALLED",SMALL,GOLD);
        keyPrompt(8,146,"A","CONTINUE",RED);keyPrompt(163,146,"B","BACK",EDGE);
    }
}
