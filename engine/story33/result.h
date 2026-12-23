#ifndef STORY33_RESULT
#define STORY33_RESULT
#include "clock.h"
// The owner runs only in the Legend and Bunta result loops. Return zero
// on an automatic advance. Do not synthesize a key, a chime or an award.
static __attribute__((noinline)) int watchStory33(int id,int live,int remaining,int bought){
    int kind=grant22.kind,flashes=0;
    int ticks=storyTicks33(id,kind,grantRows22,tuning22.flags,bought);
    int paid=id==206&&kind==3&&bought;
    if(live&&paid)panelCue27(11,1); // Tick 0 coincides with YES.
    for(int tick=0;tick<ticks;tick++){
        if(live)panelTick27(id,remaining,tick+paid,&flashes);
        else blank();
        if(live&&id==201&&tick<=30)REG(0x54)=storyDim33(tick,1);
        int edge=taButtons();
        // GBA keeps the quick advance and review controls. Held keys
        // never buy a part or answer the following continue request.
        if((edge&(A|START))||(id==206&&(edge&B))){
            if(live)stopPanel27();
            REG(0x50)=0;REG(0x54)=0;
            return edge;
        }
    }
    if(live)stopPanel27();
    if(id==206||!kind){
        REG(0x50)=0x00c4;
        for(int tick=0;tick<STORY_EXIT33;tick++){
            // Clear Mode 3 in four VBlanks once completely dark. This
            // prevents a flash when the next scene restores blending.
            if(tick==30)fillBox(0,0,240,40,0);
            blank();taButtons();
            REG(0x54)=storyDim33(tick,0);
            if(tick>=30)dma(screen,VR((tick-30)*40*480),40*480);
        }
    }
    REG(0x50)=0;REG(0x54)=0;
    return 0;
}
#endif
