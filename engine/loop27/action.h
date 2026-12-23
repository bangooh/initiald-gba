#ifndef LEGEND_LOOP_ACTION_27
#define LEGEND_LOOP_ACTION_27
// Called only from the explicit Saved Data confirmation. Never reset on a
// preview, card load, change of vehicle, result page, timer or title return.
static void advanceLoop27(int slot){
    if(readyLoop27()){
        archive27=loop27+1;
        driverPutWord(history27,twice19|((cleared19&(1u<<30))<<1));
        for(int i=0;i<16;i++){history27[i+4]=attempts19[i];attempts19[i]=0;}
        cleared19=twice19=0;
        if(loop27<7)loop27++;
    }else if(undoLoop27()){
        unsigned packed=driverWord(history27);
        cleared19=0x3fffffffu|((packed>>1)&(1u<<30));
        twice19=packed&0x7fffffffu;
        for(int i=0;i<16;i++)attempts19[i]=history27[4+i];
        loop27=archive27-1;archive27=0;
    }else return;
    save19(slot);
}
#endif
