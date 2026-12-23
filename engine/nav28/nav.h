#ifndef NAV28_H
#define NAV28_H
// The map uses 25 tiles. Each bit says whether this cell differs from
// its common tile. Every changed tile is four pairs of ready-to-write words.
extern const u16 navDict[];
extern const u32 navRows28[],navBase28[][8];

static inline void uploadNav28(volatile u32 *dst,const u16 *pages,unsigned index){
    const u16 *in=pages+pages[index];
    unsigned mask=in[0]|((unsigned)in[1]<<16);
    in+=2;
    for(unsigned i=0;i<25;i++,mask>>=1,dst+=8){
        if(mask&1){
            const u16 *ids=navDict+*in++;
            for(int j=0;j<4;j++){
                const u32 *row=navRows28+ids[j];
                dst[j*2]=row[0];
                dst[j*2+1]=row[1];
            }
        }else{
            const u32 *tile=navBase28[i];
            for(int j=0;j<8;j++)dst[j]=tile[j];
        }
    }
}
#endif
