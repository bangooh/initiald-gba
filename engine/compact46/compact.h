// Include in race16/main.c before uploadCar. R45 player IWRAM tile order
// and decoded pixels are unchanged; only the VRAM allocation is compacted.
#ifndef TOUR_COMPACT46_H
#define TOUR_COMPACT46_H
extern const u16 layoutPlayer46[];
static inline const u16 *choosePlayer46(void){
    unsigned pose=(unsigned)clamp(angle,166,218)-166u;
    return layoutPlayer46+35*53+layoutPlayer46[53*drivingModel20+pose];
}
static __attribute__((noinline)) void compactUpload46(void){
    const u16 *p=choosePlayer46();
    unsigned count=*p++>>8;
    unsigned dst=0x10000;
    do{
        unsigned part=*p++;
        unsigned len=(part>>8)*64;
        dma((const void*)(unsigned long)(0x03000000u+(part&255)*64u),VR(dst),len);
        dst+=len;
    }while(--count);
}
static __attribute__((noinline)) void compactSprites46(void){
    const u16 *p=choosePlayer46();
    unsigned head=*p++;
    p+=head>>8;
    int n=head&255;
    items=n;
    for(int i=0;i<n;i++){
        unsigned v=*p++,u=*p++;
        obj[i].a=0x2000u|(v&0xc000u)|((v+carY-32u)&255u);
        obj[i].b=(u&0xc000u)|((u+carX-64u)&511u);
        obj[i].c=*p++;
    }
}
#endif
