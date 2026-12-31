#include "mode.h"
#ifdef S30_FACES
extern const u8 faces19[] __attribute__((aligned(4)));
static __attribute__((noinline)) const u16 *portrait7(int id){
    u16 *p=(u16*)0x03000800u;
    decodeChunk(faces19,id,p);
    return p;
}
enum { PORTRAIT_STRIDE30=50, PORTRAIT_START30=0 };
#else
extern const u16 faces19[31][4096];
enum { PORTRAIT_STRIDE30=64, PORTRAIT_START30=7 };
#endif
static const u8 courseOrder19[]={0,1,2,3,5,8,4,6,7};
static int buntaOK(void){return draft.used&&points19>=4000;}
static void writeAmount19(char *dst,int amount,int sign){
    if(sign)*dst++=amount<0?'-':'+';
    unsigned v=mag(amount),pow=1;
    while(v/pow>=10)pow*=10;
    do{*dst++='0'+v/pow;v%=pow;pow/=10;}while(pow);
    *dst=0;
}
static void face19(int id,int x,int y){
    const u16 *pic=portrait7(id);
    borderBox(x-2,y-2,54,68,GOLD);
    for(int j=0;j<64;j++)
        for(int i=0;i<50;i++)screen[(y+j)*240+x+i]=pic[PORTRAIT_STRIDE30*j+i]&32767;
}
static void raceSong19(int y,int height){
    fillBox(0,y,240,height,SHADE);
    int mid=y+height/2;
    keyPrompt(7,mid-5,"L","",SEA);
    keyPrompt(219,mid-5,"R","",SEA);
    textRun(26,mid-2,"BGM",SMALL,GOLD);
    centerText(131,mid-3,trackTitle(music.pick),NORMAL,TEXT);
}
static void previewOpponent19(void){
#ifdef S30_POSES
    const u8 *src=pose30(carBank19(),2);
#else
    const u8 *src=cars19[carBank19()][2];
#endif
    const u16 *pal=(const u16*)(gameColors+512);
    fillBox(176,43,60,32,RGB5(8,10,14));
    for(int j=0;j<32;j++)for(int i=2;i<62;i++){
        int c=src[((j>>3)*8+(i>>3))*64+(j&7)*8+(i&7)];
        if(c)screen[(43+j)*240+174+i]=pal[c];
    }
}
#include "../select28/menu28.h"
static void arcadeCourse19(void){
    int story=mode19==STREET;
    int course=courseId>>1;
    int choices=legendChoices(course,openMask27());
    int count=story?9:8;
    fillBox(0,24,240,136,NAVY);
    fillBox(0,24,240,14,SEA);
    textRun(8,28,story&&page==UI_RIVAL?ACTIVE.caption:arcadeTitle(),SMALL,TEXT);
    char p[12];writeAmount19(p,points19,0);
    rightText(208,28,p,SMALL,GOLD);rightText(232,28,"PTS",SMALL,ICE);
    if(page==UI_RIVAL||!story){
        face19(enemy19,12,45);
        previewOpponent19();
        // Rendering a rival plus the lineup can exhaust the FIFO lookahead.
        audioPump(1);
        int face=textRun(0,0,opponent19(),DISPLAY_FACE,-1)<=100?DISPLAY_FACE:
                 textRun(0,0,opponent19(),HEAVY,-1)<=100?HEAVY:NORMAL;
        if(story&&textRun(0,0,opponent19(),face,-1)>100)face=SMALL;
        textRun(73,(face==DISPLAY_FACE?46:50)-(story?4:0),opponent19(),face,TEXT);
        if(story)details28(course,choices);
        else{
            textRun(74,66,model19(),HEAVY,GOLD);
            char s[]="00 / 15 STARS";twoDigits(s,level19);
            const char *status=(complete19&(1u<<slot19))?"MASTER":s;
            int space=233-74-4-textRun(0,0,status,SMALL,-1);
            int style=textRun(0,0,ACTIVE.caption,HEAVY,-1)<=space?HEAVY:NORMAL;
            rightText(233,86,status,SMALL,GOLD);
            fillBox(74,79,155,1,SEA);
            textRun(74,85,ACTIVE.caption,style,TEXT);
            textRun(74,99,courseId>=16?"SNOW":rainMode?"WET":"DRY",NORMAL,ICE);
            textRun(106,99,draft.night?"NIGHT":"DAY",NORMAL,ICE);
            for(int i=0;i<15;i++)fillBox(152+5*i,99,4,7,i<level19?GOLD:EDGE);
        }
    }else{
        fillBox(7,43,98,69,SHADE);drawRoute(12,48);
        int width=textRun(0,0,ACTIVE.name,DISPLAY_FACE,-1);
        centerText(171,52,ACTIVE.name,width>118?HEAVY:DISPLAY_FACE,TEXT);
        int done=0;
        for(int i=0;i<choices;i++)done+=(cleared19>>legendId(course,i))&1;
        char countText[]="0 / 0 DEFEATED";countText[0]+=done;countText[4]+=choices;
        centerText(170,72,countText,HEAVY,ICE);
        audioPump(1);
        lineup28(course,initialPick28(course,cleared19,openMask27(),phase28),choices,1);
    }
    audioPump(1);
    if(page==UI_RIVAL)raceSong19(118,20);
    else{
        int w=216/count;
        for(int i=0;i<count;i++){
            int x=12+i*w;
            // Keep the numbered tabs below the 28 px lineup and above BGM.
            fillBox(x,115,w-2,9,i==slot19?RED:SHADE);
            char n[]="01";n[1]+=i;
            centerText(x+w/2-1,117,n,SMALL,i==slot19?TEXT:MUTED);
        }
        raceSong19(125,15);
    }
    fillBox(0,140,240,1,SEA);
    keyPrompt(6,146,"D-PAD",page==UI_RIVAL?"RIVAL":"COURSE",SEA);
    keyPrompt(98,146,"A",page==UI_RIVAL||!story?"START":"RIVALS",RED);
    keyPrompt(184,146,"B","BACK",EDGE);
}
