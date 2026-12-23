#ifndef TOUR_FILM43_H
#define TOUR_FILM43_H
// Credits still own BG0/1 and the final-card canvas. Behind both, draw
// a 4bpp chase view in four 64x64 OBJs plus two affine 8bpp cars.
// Reuse the retired turn table for generation, never the physics state.
static unsigned frame43(unsigned tick43){
    unsigned n=film43->length;
    if(tick43<n)return tick43;
    unsigned ticks=film43->frames,end=(ticks-1)%3600,start=end+143;
    unsigned dt=tick43-n,duration=start<3600?3458:end+2;
    unsigned i=dt>=duration?(ticks<3600?0:ticks%3600):
        !dt?start:start<3600?(start+dt)%3600:dt-1;
    return i>=ticks||i>=3600?n-1:i+5000;
}
static const Pose43 *at43(unsigned index){
    return index<5000?film43->best+index/3:film43->ring+(index-5000)/3;
}
static __attribute__((noinline)) void start43(void){
    // Extract a 64x32 view per car from the real 128px artwork.
    // Keep the road capture outside staging30's first 4 KiB.
    oldAngle=-1;angle=192;wheel=0;ride42.p=ride42.r=0;
    prepareCar();audioPump(1);
    int preset=opponentPreset24();
    for(int i=0;i<10240;i++)canvas46[i]=0;
    decode46(model43[preset],26,0,rival.lamps);audioPump(1);
    u8 *bits=(u8*)turnIds;
    for(int j=0;j<32;j++){
        for(int i=0;i<64;i++){
            int x=i*2,y=j*2+16;
            int dst=((j>>3)*8+(i>>3))*64+(j&7)*8+(i&7);
            int pos=y<64?((y>>5)*2+x/64)*2048+((y&31)/8*8+(x&63)/8)*64:
                8192+(x/32)*512+((y&15)/8*4+(x&31)/8)*64;
            bits[dst]=((u8*)0x03000000)[pos+(y&7)*8+(x&7)];
            bits[2048+dst]=canvas46[pos+(y&7)*8+(x&7)];
        }
        if((j&7)==7)audioPump(1);
    }
    dma(bits,VR(0x10000),4096);
    volatile u16 *pal=(volatile u16*)0x05000200;
    dma(moonColors+512,pal,96);
    for(int i=8;i<16;i++)pal[i]=paintNight20(drivingModel20,draft.paint,i);
    paint46(pal,preset,rival.lamps);
    static const u16 asphalt[] __attribute__((aligned(4)))={
        0,RGB5(1,2,4),RGB5(4,5,8),RGB5(5,6,9),RGB5(9,12,17),
        RGB5(16,14,8),RGB5(12,16,20),RGB5(12,3,4)};
    for(int i=1;i<8;i++)pal[128+i]=asphalt[i]; // index 128 is a paint slot
    volatile Obj *o=(volatile Obj*)0x07000000;
    for(int i=0;i<128;i++)o[i].a=512;
    for(int i=0;i<4;i++){
        o[2+i].a=96;o[2+i].b=0xc000|(64*i);
        o[2+i].c=0x8c00|(128+64*i);
    }
    report[53]=film43->length;report[54]=film43->frames;
}
static __attribute__((noinline)) void filmTick43(unsigned age){
    unsigned a=frame43(age);
    const Pose43 *p=at43(a),*q=at43(frame43(age+3));
    int frac=(a>=5000?a-5000:a)%3;
    if(frame43(age+3)!=a+3)q=p;
#define BLEND43(field) ((int)p->field+((int)q->field-(int)p->field)*frac/3)
    int s=BLEND43(s),t=BLEND43(t),turn=BLEND43(bend);
    int last=s<t?s:t,shift=0;
    // Geometry is intentionally small. Trace positions and curvature come
    // from this run. Render in RAM outside blank, DMA on the next blank.
    for(int y=0;y<64;y++){
        int d=turn*(64-y)*(64-y)>>12,cx=120+d;
        int lane=4+2*y;
        static const u16 depth43[64]={1000,750,600,500,428,375,333,300,272,250,230,214,200,187,176,166,157,150,142,136,130,125,120,115,111,107,103,100,96,93,90,88,85,83,81,78,76,75,73,71,69,68,66,65,63,62,61,60,58,57,56,55,54,53,52,51,50,50,49,48,47,46,46,45};
        int dash=(last+depth43[y])>>5;
        u32 *line=(u32*)(void*)turnIds+(y>>3)*64+(y&7);
        u32 road=(dash&1)?0x22222222u:0x33333333u;
        u32 bank=0x11111111u;
        // Four OBJ rows have fixed addresses. Select the surface once per
        // tile, then apply the exact nibble edges only where they cross.
#pragma clang loop unroll(full)
        for(int i=0;i<30;i++)
            line[(i>>3)*512+(i&7)*8]=(unsigned)(i*8-cx+lane)<(unsigned)(lane*2)?road:bank;
        for(int j=0;j<2;j++){
            int x=cx+(j?lane:-lane);
            if((unsigned)x>=240)continue;
            int at=(x>>6)*512+(x&56);
            unsigned phase=(x&7)*4;
            u32 mask=~0u<<phase;
            u32 stripe=(dash&1)?0x66666666u:0x77777777u;
            // Kerb markings and the white edge share a four-pixel strip.
            u32 color=j?(stripe&0xff00u)|0x44u:(stripe&0xffu)|0x4400u;
            line[at]=((j?road:bank)&~mask)|((j?bank:road)&(mask<<16))|(color<<phase);
            if(phase>16){
                int next=((x+8)>>6)*512+((x+8)&56);
                line[next]=(line[next]&(~0u<<(phase-16)))|(color>>(32-phase));
            }
        }
        if((dash&3)!=0){
            int at=(cx>>6)*512+(cx&56);
            int phase=(cx&7)*4;
            line[at]=(line[at]&~(15u<<phase))|(5u<<phase);
        }
    }
    // Write affine matrices through a temporary OAM table. The game's
    // permanent road matrices must remain unchanged after the credits.
    Obj *cars=(Obj*)(void*)(turnIds+4096);
    for(int i=0;i<2;i++){
        int peer=i^(t<s),distance=(peer?t:s)-last;
        int z=clamp(288+distance*4,288,4096);
        int depth43=16128/z;
        int lane=peer?BLEND43(z):BLEND43(x);
        int x=120+((turn*(64-depth43)*(64-depth43))>>12)+((lane*depth43)>>5);
        int y=96+depth43-3840/z;
        cars[i].a=(y-16)|0x6100;
        cars[i].b=((x-32)&511)|(i<<9)|0xc000;
        cars[i].c=0x800|(peer*64);
        cars[i*4].d=cars[i*4+3].d=z;
        cars[i*4+1].d=cars[i*4+2].d=0;
        shift+=lane;
    }
#undef BLEND43
    report[55]=age;report[56]=(unsigned)s<<16|t;report[57]=(unsigned)shift;
    turnIds[4130]=p->lamps;
}
static void show43(void){
    volatile Obj *o=(volatile Obj*)0x07000000;
    const Obj *cars=(const Obj*)(const void*)(turnIds+4096);
    for(int i=0;i<2;i++){o[i].a=cars[i].a;o[i].b=cars[i].b;o[i].c=cars[i].c;}
    for(int i=0;i<8;i++)o[i].d=cars[i].d;
    volatile u16 *lights=(volatile u16*)0x05000200;
    lights[29]=(turnIds[4130]&1)?0x35bf:0x109f;
    dma(turnIds,VR(0x11000),8192);
    DISPLAY=0x1340;
}
#endif
