#ifndef STORY33_CLOCK
#define STORY33_CLOCK
// OriginalBattleResultAnimation: the endpoints of each phase are drawn.
enum { STORY_COUNT33=31+61+301, STORY_EXIT33=31+3 };
static inline int storyTicks33(int id,int kind,int rows,unsigned flags,int bought){
    if(id==201)return STORY_COUNT33;
    // Optional tuning tick 0 was handled by the buy/pass selector. Phase 5
    // sends the close command on the very next tick after passing.
    if(kind==3)return bought?244:1;
    // 115F60/116EA0. Same-threshold grants chain without a second award.
    if(kind!=1)return 368;
    return 368+(rows>1?(rows-1)*243:0)+((flags&1u)?262:0);
}
static inline int storyDim33(int tick,int incoming){
    int alpha=tick>=30?255:tick*255/30;
    if(incoming)alpha=255-alpha;
    return (alpha*16+127)/255;
}
#endif
