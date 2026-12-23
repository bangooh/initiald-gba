#ifndef CONTACT_CUES36
#define CONTACT_CUES36
// Audio-only state in the former impact cooldown. No extra sound RAM,
// shared random draws, physics edits, link input or persistent writes.
// Bits 0..4 hold the queue delay, 5..6 the last probe and pending entry,
// 7..10 the wall contact mask, 11..30 the last local integration index.
static inline int contactCue36(int *status,unsigned frames,unsigned walls,int bodyEvent,
                               int gutter,unsigned draw){
    unsigned stamp=(frames&0xfffffu)<<11,prior=(unsigned)*status;
    if((prior>>11)==(stamp>>11))return -1; // link wait or pause release
    unsigned wait=prior&31;
    // Native 159B20 considers only the lowest numbered current wall corner.
    // It requests PACK22 #2 if this corner was clear on the previous tick.
    walls&=15u;
    unsigned first=walls&-walls;
    int wall=(first&~(prior>>7))!=0;
    // Native dynamics reads the previous completed wheel probes. Publish
    // their rising edge on the following integration, without requeuing it.
    unsigned next=stamp|(walls<<7);
    if(gutter)next|=(prior&32u)?32u:96u;
    int cue=-1;
    if(!wait){
        if(wall)cue=S_IMPACT;
        else if(bodyEvent){
            // The GBA body solver already gated this event. Its first draw
            // selects PACK22 #1 or #2, leaving the next draw for cooldown.
            cue=(draw&65536u)?S_IMPACT:S_IMPACT_BODY;
            draw=draw*1103515245u+12345u;
        }else if(prior&64u)cue=S_IMPACT_ALT; // PACK22 #4, Akina ditch
        if(cue>=0){
            unsigned value=(draw>>16)&32767u;
            wait=10u+value-20u*((value*52429u)>>20);
        }
    }
    *status=(int)(next+(wait?wait-1:0));
    return cue;
}
#endif
