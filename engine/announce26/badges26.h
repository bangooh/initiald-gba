#ifndef TOUR_BADGES26_H
#define TOUR_BADGES26_H
// Display the three independent wins, with the original first announcement
// in gold. Missing or tied improvements keep a muted horizontal dash.
static void badges26(unsigned flags){
    static const char *const labels[]={"COURSE","MODEL","PERSONAL"};
    unsigned first=flags&-flags;
    for(int i=0;i<3;i++){
        int x=8+i*76;
        unsigned bit=1u<<i;
        int earned=flags&bit;
        int bg=first==bit?GOLD:earned?ICE:SHADE;
        int fg=earned?INK:MUTED;
        fillBox(x,71,72,11,bg);
        if(earned){
            // Seven-pixel check, independent of the menu font.
            for(int j=0;j<3;j++)fillBox(x+5+j,76+j,2,1,fg);
            for(int j=1;j<=5;j++)fillBox(x+7+j,78-j,2,1,fg);
        }else fillBox(x+6,76,7,1,fg);
        centerText(x+42,73,labels[i],NORMAL,fg);
    }
}
#endif
