// Entering a preview is read-only. Continue accepts a card, consuming even
// the last use. Result retries reuse that acceptance until the title.
static int inspect43(int slot,int model,int renew){
    if(accepted43==model+1)return 1;
    int count=uses43;
    if(model!=activeModel22){
        int empty=-1;
        int found=locate43(slot,model,&empty);
        count=restoreProgress43(slot,model,0);
        if(count<0){notice43=3;return 0;}
        if(found<0&&empty<0){notice43=2;return 0;}
        if(found<0&&activeModel22>=0&&locate43(slot,activeModel22,0)<0){
            int n=0;
            for(int j=0;j<4;j++){u8 b[10];n+=readRow43(slot,j*6,b)&&b[0]==0xc3;}
            if(n>=3){notice43=2;return 0;}
        }
    }
    if(!count&&!renew){notice43=1;return 0;}
    return 1;
}
static void accept43(int slot){
    if(accepted43==activeModel22+1)return;
    if(!uses43)uses43=50;
    uses43--;accepted43=activeModel22+1;
    save19(slot);
}
static void message43(void){
    int m=notice43;
    fillBox(0,0,240,160,NAVY);ribbon(0,0,236,23,SEA);
    textRun(8,6,m==1?"CAR INSPECTION":m==2?"CARD LIMIT":"CARD ERROR",DISPLAY_FACE,TEXT);
    centerText(120,40,carsInfo20[draft.model].name,HEAVY,ICE);
    if(m==1){
        centerText(120,66,"NO PLAYS LEFT",HEAVY,GOLD);
        centerText(120,86,"RENEW FOR 50 PLAYS?",HEAVY,TEXT);
        centerText(120,108,"PARTS AND POINTS ARE KEPT",SMALL,ICE);
        keyPrompt(164,146,"A","RENEW",RED);
    }else if(m==2){
        centerText(120,65,"4 CARS ON THIS FILE",HEAVY,GOLD);
        centerText(120,84,"CHOOSE A SAVED CAR",HEAVY,TEXT);
        int n=0;
        for(int k=0;k<4;k++){
            u8 b[10];
            if(!readRow43(driverIndex,k*6,b)||b[0]!=0xc3||b[1]>=35||b[1]==activeModel22)continue;
            centerText(34+56*n++,110,carsInfo20[b[1]].code,NORMAL,ICE);
        }
        centerText(34+56*n,110,carsInfo20[activeModel22].code,NORMAL,GOLD);
    }else centerText(120,78,"CARD NOT SAVED. PLEASE RETRY.",NORMAL,GOLD);
    keyPrompt(9,146,"B","BACK",EDGE);
}
