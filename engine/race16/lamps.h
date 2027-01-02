// BG1 is a distant panorama above the road and a projector below it.
// Under the beam BG1 must sit directly over BG2. Otherwise a priority-3
// tree can interrupt their blend even where the road hides the tree.
// DMA0 advances the road. DMA1 supplies the matching BG1 scroll pair.
// WIN0 clips colour math to the road and shoulder. Audio builds use DMA3
// for WIN0 during visible lines and for graphics uploads during VBlank.
extern const u8 beamDepth[2][1024],beamPages[];
static int beamPage,shownBeam;
// Each of the two maps consists of three DMA-ready 512-byte pages.
#ifdef S31_BEAMS
#include "../space31/beam.h"
#elif defined(P23_BEAMS)
extern const u8 beamDict[][800],beamMap23[][512];
static __attribute__((noinline)) void uploadBeam(void){
    if(shownBeam==beamPage)return;
    const u16 *ids=(const u16*)beamPages;
    const u16 *page=ids+beamPage*6;
    for(int j=0;j<3;j++)dma(beamMap23[page[j]],VR(0xc200+512*j),512);
    for(int j=0;j<3;j++)dma(beamMap23[page[j+3]],VR(0xca00+512*j),512);
    dma(beamDict[ids[258*6+beamPage]],VR(0xd000+HSIZE),10240-HSIZE);
    shownBeam=beamPage;
}
#else
extern const u8 beamDict[][800];
static void uploadBeam(void){
    if(shownBeam==beamPage)return;
    const u8 *src=beamPages+beamPage*3072;
    const u16 *ids=(const u16*)(beamPages+258*3072);
    // 8 map rows + 32 4bpp tiles in each of the two screen blocks.
    dma(src,VR(0xc200),1536);
    dma(src+1536,VR(0xca00),1536);
    dma(beamDict[ids[beamPage]],VR(0xd000+HSIZE),10240-HSIZE);
    shownBeam=beamPage;
}
#endif
static u32 lighting[2][161];
static u16 beamWindow[2][161];
static const i16 (*beamRows27)[3];
static int lampLine;
// In the chase lens all flat rows past row 40 have a zero cap.
// Invalidate both banks when changing camera or reloading the course.
static int tailW5[2];
static __attribute__((noinline)) void clearTailW5(int y){
    int end=tailW5[bank];tailW5[bank]=y;
    for(;y<end;++y){
        beamWindow[bank][y]=0;
        lighting[bank][y]=(u32)((63-y)&255)<<16;
    }
}
static void prepareLamp27(void){
    tailW5[0]=tailW5[1]=160;
    beamRows27=beamLookup[frontView];
}
// The sky's vertical scroll changes only when skyPrepare rebuilds skyRows.
// Retain the common prefix in this back buffer. A pan changes just the
// low halfwords. Rows formerly used by the beam need both halves again.
static FAST void scrollSky33(unsigned n){
    u32 *dst=lighting[bank];
    unsigned old=skyLines33[bank];
    if(old==160 && n<160)old=0; // night also needs a cleared WIN0
    unsigned keep=old<n?old:n;
    unsigned x=pan&511;
    if(keep && (dst[0]&511)!=x){
#if defined(__arm__) && !defined(__thumb__)
        u32 *p=dst;
        unsigned runs=keep>>3;
        if(runs)__asm__ volatile(
            "1:\n"
            "strh %2,[%0],#4\nstrh %2,[%0],#4\n"
            "strh %2,[%0],#4\nstrh %2,[%0],#4\n"
            "strh %2,[%0],#4\nstrh %2,[%0],#4\n"
            "strh %2,[%0],#4\nstrh %2,[%0],#4\n"
            "subs %1,%1,#1\nbne 1b\n"
            : "+&r"(p),"+&r"(runs) : "r"(x) : "cc","memory");
        unsigned i=keep&~7u;
#else
        unsigned i=0;
#endif
        for(;i<keep;i++)dst[i]=x|((u32)hillSkyRows[i]<<16);
    }
    for(unsigned y=keep;y<n;y++){
        dst[y]=x|((u32)hillSkyRows[y]<<16);
        if(n!=160)beamWindow[bank][y]=0;
    }
    skyLines33[bank]=n;
}
static int lastBody;
static __attribute__((noinline)) void aim11(void){
    int body=car.body;
    // Render the previous light direction. The next frame gets the current
    // actor orientation. The front rack alone cannot swivel the headlights.
    if(state!=RUN || !car.frames)lastBody=body;
    int dir=clamp((lastBody+128)>>8,-64,64)+64;
    lastBody=body;
    static int queued11;
    if(!frontView && (unsigned)shownBeam<129 && queued11<2 && shownBeam!=dir &&
       mag(shownBeam-dir)<=4 && LINE>86){
        dir=shownBeam;++queued11;
    }else queued11=0;
    beamPage=dir+129*frontView;

}
#if defined(R22_PROJECT_RAILS) && defined(__arm__) && !defined(__thumb__)
#define ARM_BEAM_ROWS 1
// The two EWRAM shoulder reads are on the critical path for night link
// races. Keep the row pointers, lens and camera in registers across lines.
typedef struct {
    const i16 (*beam)[3];
    u16 *win;
    u32 *bg;
    const u8 *row;
    int y;
    const i16 *scale;
    const int *edge;
    int cam,dx;
} BeamPass;
_Static_assert(sizeof(BeamPass)==36 && sizeof(verge[0])==384,"ARM beam row layout");
static FAST __attribute__((naked)) int beamPass(const BeamPass *data){
    __asm__ volatile(
        "push {r4-r11,lr}\n"
        "ldm r0,{r0-r8}\n"
        "1:\n"
        // High byte of hillRow gives the flat road row on this scanline.
        "ldrb r9,[r3],#2\n"
        "add r10,r9,r9,lsl #1\n"
        "add r10,r0,r10,lsl #1\n"
        "ldrh r11,[r10]\n"
        "cmp r11,#0\n"
        "beq 4f\n"
        // Round each shoulder independently before clipping to WIN0.
        "add r12,r6,r9,lsl #2\n"
        "ldr lr,[r12,#384]\n"
        "ldr r12,[r12]\n"
        "add r12,r12,#128\n"
        "movs r12,r12,asr #8\n"
        "movmi r12,#0\n"
        "add lr,lr,#128\n"
        "mov lr,lr,asr #8\n"
        "cmp lr,#240\n"
        "movgt lr,#240\n"
        "cmp r12,lr\n"
        "bge 5f\n"
        "orr r12,lr,r12,lsl #8\n"
        // Center relative to x=120, using the original beam aim and fade.
        "ldrsh lr,[r10,#4]\n"
        "mul r10,lr,r7\n"
        "add r9,r5,r9,lsl #1\n"
        "ldrsh lr,[r9]\n"
        "mul r9,lr,r8\n"
        "add r9,r9,#524288\n"
        "mov r9,r9,asr #20\n"
        "sub r9,r9,r10,asr #8\n"
        "add r10,r9,#216\n"
        "cmp r10,#432\n"
        "bhi 5f\n"
        // Pack the two scroll offsets and advance the DMA destinations.
        "rsb r9,r9,#136\n"
        "mov r9,r9,lsl #23\n"
        "add r11,r11,#63\n"
        "sub r11,r11,r4\n"
        "and r11,r11,#255\n"
        "mov r11,r11,lsl #16\n"
        "orr r11,r11,r9,lsr #23\n"
        "2:\n"
        "strh r12,[r1],#2\n"
        "str r11,[r2],#4\n"
        "add r4,r4,#1\n"
        "cmp r4,#160\n"
        "blt 1b\n"
        "3:\n"
        "mov r0,r4\n"
        "pop {r4-r11,lr}\n"
        "bx lr\n"
        // Both tables have a dark prefix. Only the rear lens has a tail.
        "4:\n"
        "cmp r9,#40\n"
        "bgt 3b\n"
        "ldr r10,=lampLine\n"
        "add r9,r4,#1\n"
        "str r9,[r10]\n"
        "5:\n"
        "mov r12,#0\n"
        "rsb r11,r4,#63\n"
        "and r11,r11,#255\n"
        "mov r11,r11,lsl #16\n"
        "b 2b\n"
    );
}
#endif
static FAST void headlamps(int cam,int lateral){
    u32 *bg=lighting[bank];
    u16 *win=beamWindow[bank];
    aim11();
    int skyline=horizon+1+hillTop;
    scrollSky33(skyline);
#ifdef ARM_BEAM_ROWS
    int h=horizon+1;
    const BeamPass pass={
        beamRows27,win+skyline,bg+skyline,(const u8 *)(hillRow+HILL_UP+hillTop)+1,
        skyline,visualScale+h-VERGE_TOP,verge[0]+(h-64),cam,car.x-lateral
    };
    lampLine=skyline;
    int y=beamPass(&pass);
    if(y<160)clearTailW5(y);
#else
    int first=0;
    for(int y=skyline;y<160;y++){
        int r=hillRow[y-horizon-1+HILL_UP]>>8; // flat road row on this line
        int sc=visualScale[r+horizon+1-VERGE_TOP];
        const i16 *z=beamRows27[r];
        int cap=z[0];
        int fade=z[2];
        if(!cap){if(r>40){clearTailW5(y);break;}win[y]=0;bg[y]=(u32)((63-y)&255)<<16;continue;}
        if(!first)first=y;
        int center=120+(((car.x-lateral)*sc+524288)>>20);
        center-=(fade*cam)>>8;
        // The sampled row already includes the oblique rotation of both
        // light lobes in road space. End caps rotate with the car too.
#ifdef R22_PROJECT_RAILS
        // Use the same projected shoulders as the road on this hill row.
        // A bend can widen one side well past the nominal 4.75 m.
        int j=r+horizon+1-64;
        int left=(verge[0][j]+128)>>8;
        int right=(verge[1][j]+128)>>8;
        if(left<0)left=0;
        if(right>240)right=240;
#else
        int span=z[1];
        int cx=visualX[r+horizon+1-VERGE_TOP]>>8;
        int left=cx-span>0?cx-span:0;
        int right=cx+span<240?cx+span:240;
#endif
        // Reject off-screen intervals before packing the window register.
        if(left>=right || center< -96 || center>336){
            win[y]=0;bg[y]=(u32)((63-y)&255)<<16;
        }else{
            win[y]=(left<<8)|right;
            bg[y]=((256-center)&511)|(((63+cap-y)&255)<<16);
        }
    }
    lampLine=first;
#endif
}
enum { SKY_BG1=0x580b, BEAM_BG1=0x580a, NIGHT_DISPLAY=0x7741 };
#define LAMP_VECTOR (*(volatile u32*)0x03007ffc)
static struct {u32 vector; u16 ie,ime,stat,active;} lampIRQ;
// BIOS calls this ARM function with r0-r3, r12 and lr already saved.
// VCOUNT is the only enabled source. Keep the serial IF latch for link.
static FAST void lightRowIRQ(void){
    REG(10)=BEAM_BG1;
    REG(0x202)=4;
}
static __attribute__((noinline)) void stopLightIRQ(void){
    if(!lampIRQ.active)return;
    REG(0x208)=0;
    REG(4)=lampIRQ.stat;
    REG(0x202)=4;
    REG(0x200)=lampIRQ.ie;
    LAMP_VECTOR=lampIRQ.vector;
    REG(10)=SKY_BG1;
    lampIRQ.active=0;
    REG(0x208)=lampIRQ.ime;
}
static inline void stopRaster(void){
    stopLightIRQ();
    REG(0xba)=0;REG(0xc6)=0;
#ifdef DUSK_AUDIO
    REG(0xde)=0; // DMA2 keeps feeding the audio FIFO through VBlank.
#else
    REG(0xd2)=0;
#endif
}
static void lampsOn(void){
    uploadBeam();
    // WIN1 preserves the entire sky. Hide the projector outside WIN0
    // on lower lines, including unlit rows and both screen margins.
    REG(0x44)=160;
    REG(0x42)=240;REG(0x46)=lampLine;
    REG(0x48)=0x1f3f;REG(0x4a)=0x001d;
    REG(0x50)=0x0442; // first target BG1, second target BG2
#ifdef DISABLE_BEAMS
    REG(0x52)=0x1000; // QA reference, identical road without light contribution
#else
    REG(0x52)=0x100c; // retain pavement detail, add 12/16 projector
#endif
    // Switch at the first valid profile, while the narrow beam is still off-screen to the left.
    // Disable and restore this vector each VBlank, before any Flash I/O.
    lampIRQ.ime=REG(0x208);REG(0x208)=0;
    lampIRQ.ie=REG(0x200);lampIRQ.stat=REG(4);lampIRQ.vector=LAMP_VECTOR;
    lampIRQ.active=1;
    REG(10)=SKY_BG1;
    LAMP_VECTOR=(u32)lightRowIRQ;
    REG(4)=(lampLine<<8)|32;
    REG(0x202)=4;REG(0x200)=4;REG(0x208)=1;
    *(volatile u32*)0x04000014=lighting[bank][0];
    REG(0x40)=beamWindow[bank][0];
    volatile u32 *d=(volatile u32*)0x040000bc;
    d[0]=(u32)&lighting[bank][1];d[1]=0x04000014;d[2]=0xa6400001;
#ifdef DUSK_AUDIO
    d[6]=(u32)&beamWindow[bank][1];d[7]=0x04000040;d[8]=0xa2400001;
#else
    d[3]=(u32)&beamWindow[bank][1];d[4]=0x04000040;d[5]=0xa2400001;
#endif
}
