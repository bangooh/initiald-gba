// Immutable ROM data. There is one EWRAM byte per player, no sample buffer.
#include "layout.h"
typedef struct {u16 step[2]; u8 id[2];} TonePair22;
typedef struct {
    u16 span[ROWS22][2][2];
    TonePair22 tone[TONES22];
    u8 gain[GAINS22][2];
    u8 point[POINTS22][3];
    u8 profile[25][35];
} EngineMap22;
extern const EngineMap22 engineMap22;
static u8 soundClass22;

// Call once for every launch, including untuned and non-card starts.
// Pack 4 also represents NORMAL and all IDs outside A/B/C/D.
static inline void selectEngine22(unsigned level, int highRev, unsigned pack){
    if(level>4)level=4;
    if(pack>4)pack=4;
    soundClass22=(u8)(level*5+pack+(highRev && level==4 ? 32 : 0));
}
static inline unsigned engineRow22(unsigned model){
    unsigned c=soundClass22&31;
    if(!model && c>=20){
        // A/B/C at Step 5 use the high-rev family only when installed.
        if(soundClass22&32)c=20;
        else if(c<23)c=24;
    }
    return engineMap22.profile[c][model];
}
static inline void readEngine22(unsigned model,unsigned load,unsigned index,EnginePoint21 p[2]){
    const u16 *span=engineMap22.span[engineRow22(model)][load];
    if(index>span[1])index=span[1];
    const u8 *k=engineMap22.point[span[0]+index];
    unsigned packed=k[0]|(k[1]<<8)|(k[2]<<16);
    const TonePair22 *t=engineMap22.tone+(packed&16383);
    const u8 *g=engineMap22.gain[packed>>14];
    p[0]=(EnginePoint21){t->id[0],g[0],t->step[0]};
    p[1]=(EnginePoint21){t->id[1],g[1],t->step[1]};
}
