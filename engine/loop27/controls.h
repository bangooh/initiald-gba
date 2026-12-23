#ifndef LEGEND_LOOP_KEYS_27
#define LEGEND_LOOP_KEYS_27
static void loopKeys27(int hit,int slot){
    if(hit&B){panel27=choice27=0;return;}
    if(hit&(LEFT|RIGHT|UP|DOWN)){
        if(readyLoop27()||undoLoop27())choice27^=1;
        return;
    }
    if(hit&A){
        if(choice27)advanceLoop27(slot);
        panel27=choice27=0;
    }
}
#endif
