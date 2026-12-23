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
// Rebuild on race start and camera changes with the sky scroll offsets.
// The cap is one-based, so profile row zero remains a valid light sample.
static i16 beamRows27[96][3];
static int firstBeamRow;
static void prepareLamp27(void){
    const u8 *profiles=beamDepth[frontView];
    for(int r=3;r<96;r++){
#ifdef DUSK_CROWN
        const Lens *l=lens[r]+(frontView?1:0);
#else
        const Lens *l=lens[r]+(frontView?2:0);
#endif
        int d=l->tex+(frontView?40:0);
        int span=(l->scale*19)>>10;
        beamRows27[r][0]=(unsigned)d<1024u?profiles[d]+1:0;
        beamRows27[r][1]=span;
        beamRows27[r][2]=frontView?256:l->fade;
    }
    // Lens rows are relative to horizon+1. Both lenses have blank rows
    // above the first valid sample, leaving time for the priority switch.
    firstBeamRow=3;
    while(firstBeamRow<95 && !beamRows27[firstBeamRow][0])firstBeamRow++;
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
        for(;i<keep;i++)dst[i]=x|((u32)skyRows[i]<<16);
    }
    for(unsigned y=keep;y<n;y++){
        dst[y]=x|((u32)skyRows[y]<<16);
        if(n!=160)beamWindow[bank][y]=0;
    }
    skyLines33[bank]=n;
}
static int lastBody;
static FAST void headlamps(int cam,int lateral){
    u32 *bg=lighting[bank];
    u16 *win=beamWindow[bank];
    int body=car.body;
    // Render the previous light direction. The next frame gets the current
    // actor orientation. The front rack alone cannot swivel the headlights.
    if(state!=RUN || !car.frames)lastBody=body;
    int dir=clamp((lastBody+128)>>8,-64,64)+64;
    lastBody=body;
    beamPage=dir+129*frontView;

    int skyline=horizon+4;
    scrollSky33(skyline);
    for(int y=skyline;y<160;y++){
        int sc=visualScale[(y)-VERGE_TOP];
        const i16 *z=beamRows27[y-horizon-1];
        int cap=z[0];
        int span=z[1];
        int fade=z[2];
        if(!cap){win[y]=0;bg[y]=(u32)((63-y)&255)<<16;continue;}
        int center=120+(((car.x-lateral)*sc+524288)>>20);
        center-=(fade*cam)>>8;
        // The sampled row already includes the oblique rotation of both
        // light lobes in road space. End caps rotate with the car too.
        int cx=visualX[(y)-VERGE_TOP]>>8;
        // If the interval misses the display, left >= right also rejects
        // it before either endpoint reaches the hardware window register.
        int left=cx-span>0?cx-span:0;
        int right=cx+span<240?cx+span:240;
        if(left>=right || center< -96 || center>336){
            win[y]=0;bg[y]=(u32)((63-y)&255)<<16;
        }else{
            win[y]=(left<<8)|right;
            bg[y]=((256-center)&511)|(((63+cap-y)&255)<<16);
        }
    }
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
    REG(0x42)=240;REG(0x46)=horizon+firstBeamRow+1;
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
    REG(4)=((horizon+firstBeamRow+1)<<8)|32;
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
