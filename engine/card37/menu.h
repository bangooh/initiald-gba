#ifndef TOUR_CARD37_MENU
#define TOUR_CARD37_MENU
// Native original_saved_data.cpp uses courseOrder19. Rows are forward
// and reverse per surface. Snow has two directions in the single GBA bank.
static u8 recordPage37,recordRow37;
static unsigned firstRoute37(void){return 2u*courseOrder19[recordPage37-1];}
static void recordKeys37(int hit){
    if(!recordPage37){
        recordPage37=1;
        while(recordPage37<9&&firstRoute37()!=(courseId&~1u))recordPage37++;
        recordRow37=(courseId&1u)+2*(courseId<16&&rainMode);
    }else if(hit&(A|B|START)){
        recordPage37=recordRow37=0;
    }else if(hit&(LEFT|RIGHT)){
        recordPage37=1+(recordPage37+((hit&LEFT)?7:9))%9;
        if(firstRoute37()==16)recordRow37&=1;
    }else if(hit&(UP|DOWN)){
        recordRow37=(recordRow37+((hit&UP)?3:1))&(firstRoute37()==16?1:3);
    }
}

typedef struct {unsigned gate[3];Stamp28 stamp;int kind;} Record37;
// The cartridge readers address a bank via courseId and rainMode. Select
// only those bytes, then restore them before any UI or audio call. Never
// call switchRoute, loadRankings or a save routine while inspecting data.
static __attribute__((noinline)) unsigned personal37(unsigned id,int wet,Record37 *selected){
    unsigned before=courseId,total=0;
    int surface=rainMode;
    courseId=id;rainMode=wet;
    if(wet){
        u8 pair[2][HUD_SPLIT_BYTES];
        int n=hudSplitLatest(driverIndex,pair);
        if(n>=0)total=driverWord(pair[n]+8);
    }else{
        u8 pair[2][DRIVER_RECORD_BYTES];
        int n=driverLatest(driverIndex,pair);
        if(n>=0&&pair[n][3])total=driverWord(pair[n]+12);
    }
    if(selected)selected->kind=readSplits28(driverIndex,total,selected->gate,&selected->stamp);
    rainMode=surface;courseId=before;
    return total;
}
static void taMillis28(char *out,unsigned ms);
static void paintRecords37(void){
    unsigned base=firstRoute37(),count=base==16?2:4,chosen=0;
    Record37 data={0};
    char file[]="FILE 01",number[]="01 / 09",t[12];
    file[6]+=driverIndex;number[1]='0'+recordPage37;
    fillBox(0,0,240,160,NAVY);ribbon(0,0,236,23,SEA);
    textRun(7,5,"PERSONAL BEST",DISPLAY_FACE,TEXT);
    rightText(231,4,file,SMALL,ICE);
    rightText(231,12,drivers[driverIndex].name,HEAVY,TEXT);
    textRun(10,28,tour[base].name,HEAVY,GOLD);
    rightText(230,29,number,SMALL,ICE);
    for(unsigned row=0;row<count;row++){
        unsigned id=base+(row&1);
        int on=recordRow37==row,y=base==16?47+24*row:40+14*row;
        unsigned total=personal37(id,row>>1,on?&data:0);
        if(on)chosen=total;
        taTime(t,total);
        fillBox(7,y,226,13,on?RED:SHADE);
        if(on)borderBox(7,y,226,13,TEXT);
        textRun(13,y+3,tour[id].direction,HEAVY,on?TEXT:ICE);
        textRun(97,y+3,base==16?"SNOW":row>=2?"RAIN":"DRY",NORMAL,on?TEXT:ICE);
        rightText(226,y+3,t,HEAVY,on?TEXT:total?GOLD:MUTED);
    }
    fillBox(7,99,226,1,SEA);
    if(!data.kind){
        centerText(120,116,chosen?"NO SECTION DATA":"NO RECORD",HEAVY,MUTED);
    }else{
        // These are the intervals of the saved PB run, never a composite
        // of different runs. Whole-frame totals follow the ranking screen.
        int sections=tour[base+(recordRow37&1)].sections;
        textRun(10,104,"PB SECTIONS",SMALL,ICE);
        if(data.kind==2){
            taMillis28(t,precise28(chosen,data.stamp.lag[3])/6u);
            rightText(169,104,"GATE",SMALL,ICE);rightText(230,103,t,NORMAL,GOLD);
        }else rightText(230,104,"FRAME TIMES",SMALL,ICE);
        unsigned start=0;
        for(int i=0;i<sections;i++){
            int last=i+1==sections,x=(2*i+1)*(sections==3?40:30);
            unsigned stop=last?chosen:data.gate[i];
            if(data.kind==2){
                stop=precise28(stop,data.stamp.lag[last?3:i]);
                taMillis28(t,(stop-start)/6u);
            }else taTime(t,stop-start);
            start=stop;
            centerText(x,116,sectionNames[i+1],SMALL,ICE);
            centerText(x,126,t,NORMAL,TEXT);
        }
    }
    fillBox(0,142,240,18,SHADE);
    keyPrompt(5,147,"<>","COURSE",SEA);
#ifdef TOUR_CARD43
    keyPrompt(77,147,"U/D","ROW",SEA);
    keyPrompt(129,147,"L","CODES",SEA);
#else
    keyPrompt(84,147,"UP/DOWN","ROW",SEA);
#endif
    keyPrompt(188,147,"B","BACK",EDGE);
}
#endif
