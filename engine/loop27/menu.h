#ifndef LEGEND_LOOP_MENU_27
#define LEGEND_LOOP_MENU_27
static void drawLoop27(void){
    int ready=readyLoop27(),undo=undoLoop27();
    fillBox(0,0,240,160,NAVY);
    fillBox(0,0,240,23,SEA);
    textRun(8,6,"LEGEND",DISPLAY_FACE,TEXT);
    rightText(231,8,drivers[driverIndex].name,HEAVY,ICE);
    char round[]="CYCLES 0 / 7";
    round[7]+=loop27;
    textRun(10,31,round,HEAVY,GOLD);
    char wins[]="00 / 31 WINS";
    int n=0;for(unsigned w=cleared19;w;w&=w-1)n++;
    twoDigits(wins,n);
    rightText(230,31,wins,HEAVY,TEXT);
    fillBox(8,46,224,58,SHADE);
    if(ready){
        centerText(120,52,"START A NEW CYCLE?",HEAVY,TEXT);
        centerText(120,67,"RESET LEGEND WINS AND LOSSES",SMALL,ICE);
        centerText(120,78,archive27?"REPLACE THE PREVIOUS BACKUP":"BACK UP THE CURRENT CYCLE",SMALL,GOLD);
        centerText(120,89,"KEEP CARS + POINTS + STARS",SMALL,ICE);
    }else if(undo){
        centerText(120,52,"RESTORE THE LAST CYCLE?",HEAVY,TEXT);
        centerText(120,67,"RESTORE LEGEND RESULTS ONLY",SMALL,ICE);
        centerText(120,78,"BEFORE THE FIRST LEGEND RACE",SMALL,GOLD);
        centerText(120,89,"KEEP CARS + POINTS + STARS",SMALL,ICE);
    }else{
        centerText(120,56,"CYCLE IN PROGRESS",HEAVY,TEXT);
        centerText(120,72,"BEAT RIVALS 01 TO 30",SMALL,ICE);
        centerText(120,84,"THEN RACE BUNTA IN LEGEND",SMALL,GOLD);
    }
    for(int i=0;i<1+(ready||undo);i++){
        int x=ready||undo?10+112*i:66;
        fillBox(x,111,106,20,i==choice27?RED:EDGE);
        centerText(x+53,117,i?(ready?"NEW CYCLE":"RESTORE"):"KEEP",HEAVY,TEXT);
    }
    fillBox(0,140,240,1,SEA);
    keyPrompt(6,147,"D-PAD","SELECT",SEA);
    keyPrompt(103,147,"A","OK",RED);
    keyPrompt(180,147,"B","BACK",EDGE);
}
#endif
