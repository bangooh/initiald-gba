#ifndef TOUR_MENU28_H
#define TOUR_MENU28_H
#include "rules28.h"
static unsigned char phase28;

// Scale the resident 50x64 face region into the menu canvas. No new atlas,
// scene buffers or OBJ slots. The framed portrait is 4/3 of inactive size.
static void smallFace28(int x,int cy,int id,int selected,int locked){
    int width=selected?22:16,height=selected?28:21;
    int top=cy-height/2;
    const u16 *picture=locked?(const u16*)0x03000800u:portrait7(id);
    int dx=selected?(50<<12)/22:(50<<12)/16;
    int dy=selected?(64<<12)/28:(64<<12)/21;
    if(selected)borderBox(x-1,top-1,width+2,height+2,GOLD);
    for(int j=0,v=dy/2;j<height;j++,v+=dy){
        const u16 *src=picture+(v>>12)*PORTRAIT_STRIDE30;
        u16 *dst=screen+(top+j)*240+x;
        for(int i=0,u=dx/2;i<width;i++,u+=dx){
            unsigned c=locked?0:(src[u>>12]&32767);
            if(locked)c=locked28[16*j+i];
            else if(!selected)c=((c&0x7bde)>>1)+((c&0x739c)>>2);
            dst[i]=c;
        }
    }
    int mark=clearMark28(id,selected,cleared19,twice19);
    if(mark)menuIcon20(mark==1?once28:twice28,16,21,x+8,cy,16,21);
}
static void lineup28(int course,int selected,int choices,int overview){
    int count=legendChoices(course,~0u);
    int gap=(overview?3:9)+(6-count)*3;
    int left=(overview?171:153)-((count-1)*(16+gap)+22)/2;
    for(int i=0;i<count;i++){
        int active=i==selected;
        smallFace28(left,overview?99:92,legendId(course,i),active,i>=choices);
#ifdef DUSK_AUDIO
        if(i<choices)audioPump(1);
#endif
        left+=(active?22:16)+gap;
    }
}
static void details28(int course,int choices){
    textRun(74,59,model19(),HEAVY,GOLD);
    for(int i=0;i<difficulty28[enemy19];i++)
        menuIcon20(star28,9,9,78+10*i,72,9,9);
    lineup28(course,pick19,choices,0);
    textRun(74,110,courseId>=16?"SNOW":rainMode?"WET":"DRY",SMALL,ICE);
    textRun(99,110,draft.night?"NIGHT":"DAY",SMALL,ICE);
    unsigned mark=clearMark28(enemy19,0,cleared19,twice19);
    centerText(159,110,mark==2?"2+ WINS":mark?"1 WIN":"CHALLENGER",SMALL,GOLD);
    char n[]="01 / 01";twoDigits(n,pick19+1);twoDigits(n+5,choices);
    rightText(232,110,n,SMALL,ICE);
}
#endif
