#ifndef TOUR_TIRE43
#define TOUR_TIRE43
// Corner order FR, FL, RR, RL follows original_car_assembly.cpp. The GBA
// canvas is a tiled backing store, not a linear bitmap. The visible rim
// has an independent travel key at each corner, before body projection.
extern const u32 wheelPanels43[][53];
typedef struct { unsigned code; u8 edge[64]; } RimCache43;
static RimCache43 rim43;
static inline const u8 *layout43(int model,int pose){
    return (const u8*)(wheelPanels43+35)+wheelPanels43[model][pose];
}
static inline unsigned travel43(const u8 *g,unsigned old){
    if(state!=RUN)return 0;
    unsigned key43=0;
    for(int i=0;i<4;++i){
        if(!g[i])continue;
        // Q20 metres. Rear projection is ~34 px/m and front ~20 px/m.
        // A 1/8-pixel dead band stops frame-to-frame toggling at the seam.
        int q=car.force[i]*(i<2?20:34);
        unsigned prev=(old>>(2*i))&3;
        if(q>(prev==1?393216:524288))key43|=1u<<(2*i);
        if(q< -(prev==2?393216:524288))key43|=2u<<(2*i);
    }
    return key43;
}
// Table base addresses are independent of the low five bits of X.
// For the ARM loop only one new byte is loaded for each body row.
#include "rows.h"
#ifdef __arm__
#define RIMFAST43 FAST
#else
#define RIMFAST43 __attribute__((noinline))
#endif
static RIMFAST43 u8 *columnsFast43(const u8 *p,int n,u8 *saved,int flags){
    int up=flags&1,undo=flags&2;
    int delta=up?1:-1;
    for(;n;n--,p+=3){
        unsigned x=p[0],a=p[1],b=p[2];
        const unsigned short *table=wheelRow43[x>>5];
        u8 *base=(u8*)CANVAS42+((x&24)<<3)+(x&7);
        int y=up?a:b;
        unsigned at=table[y];
        if(!undo)*saved=base[at];
        for(unsigned j=b-a;j;--j){
            y+=delta;
            unsigned next=table[y];
            base[at]=base[next];at=next;
        }
        if(undo)base[at]=*saved;
        ++saved;
    }
    return saved;
}
static __attribute__((noinline)) void moveRims43(const u8 *g,unsigned code,int undo){
    const u8 *p=g+4;
    u8 *saved=rim43.edge;
    for(int i=0;i<4;i++,code>>=2){
        int n=g[i];
        if(n&&(code&3))saved=columnsFast43(p,n,saved,(((code&3)==1)^undo)|(undo<<1));
        p+=n*3;
    }
}
#endif
