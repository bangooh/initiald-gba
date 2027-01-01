#ifndef HILL1_H
#define HILL1_H
// Project the physical road at the very same lens samples as the ARM raster.
#define HILL_FINE 12
typedef struct {u16 p, gain;} HillRay;
#include "optics.h"
static const HillRay *hillRay;
typedef struct {u32 pa;int x;} HillPix; // flat rows, y texel in the top 10 bits
// Max bakedEnd is 44. hillBend stores index end-2 inclusive.
static HillPix hillPix[43] __attribute__((section(".scratch")));
static i16 hillLift[HILL_ROWS+1] __attribute__((aligned(4),used));        // Q4 pixels, positive up, by flat row
static int hillView=-1,hillEnd=3;
static u8 hillKept;
// On the way down the camera rises and tips forward, to look over the roof.
// A higher eye stretches the whole flat road by one factor from the horizon.
#ifndef HILL_EYE
#define HILL_EYE 67   // Q8, 26% higher
#endif
#ifndef HILL_SINK
#define HILL_SINK 10  // rival races have no time for more road: 10 rows, no tip
#endif
#ifndef HILL_PITCH
#define HILL_PITCH 8  // rows the horizon moves up
#endif
enum { HILL_FOOT=65 }; // the player's wheels, rows below the horizon
static int hillLook,hillEye,hillEyeInv; // Q12 0..1, and the Q8 stretch now in use
#ifndef HILL_KEEP
#define HILL_KEEP (pending<=0 || (hillRace1 && !frontView))
#endif
static u8 hillRace1; // set when a rival race starts
static inline int hillMakeView(void){return frontView+2*hillMode1(hills34);}
static int flatW5;
static HILL_ROM void hillTables(void){
    flatW5=0;
    hillView=hillMakeView();
    hillRay=bakedRay[hillView];
    hillEnd=bakedEnd[hillView];
    hillEye=hillLook=0;
    hillEyeInv=65536;
    // On a lens change hillLifts immediately rewrites rows 3..47.
    // hillBend (or its flat path) then fills through hillEnd-1.
    // Skip those initial stores only when projection will actually run.
    int off=hillMode1(hills34)==HILLS_OFF1;
    for(int r=off?0:HILL_NEAR;r<=HILL_ROWS;r++)hillLift[r]=0;
    for(int y=off?0:HILL_UP+hillEnd;y<HILL_UP+HILL_ROWS+8;y++)
        hillRow[y]=(i16)((y-HILL_UP)*256);
}
// Q12 height at a Q8 station. The common datum cancels. The final
// section has a look-ahead vertex even for the two short variants.
static inline int point7(const Section *m,int q,int end){
    if(q>end)q=end;
    const Section *p=m+(q>>8);
    int h=p[0].level;
    return h+((((int)p[1].level-h)*(q&255)+128)>>8);
}
// Perspective vertical projection in the track frame. F is in px.
// u=F*(eye-Y)/Z, p=F*tan(pitch), screen=(u+p)/(1-u*p/F^2).
// Reciprocal expanded about the optical axis with a quadratic correction.
// Q8 inputs, Q20 tangent/F. Keep the pivot stationary on both cameras.
static inline int tilt7(int u,int p,int k){
    int e=(u*k)>>14;
    return u+p+(((u+p)*(e+((e*e)>>14))+8192)>>14);
}
// Isolate the per-ray transform from cold camera setup.
static FAST int projectMesh7(const Section *m,int s,int last,int h0,int factor,int p,int k,int eye){
    int end=hillEnd,after;
    int any=eye;
    after=-(HILL_NEAR*eye)>>4;
    for(int r=(HILL_NEAR-4);r>=3;r-=r>HILL_FINE?4:1){
        int lift=0;
        if(r<end){
            const HillRay *h=hillRay+r;
            int dy=point7(m,s+h->p,last)-h0;
            int u=(((r+1)*factor+128)>>8)-((dy*h->gain+4096)>>13);
            int y=tilt7(u,p,k);
            lift=clamp(((r+1)*256-y+8)>>4,-288,256);
        }
        lift-=(r*eye)>>4;
        // A grade transition can still fold adjacent depths. Bound
        // screen-space spacing at each sampled interval, including the
        // four-row spans above HILL_FINE. hillBend must see ordered rays.
        if(r<end){
            int span=r>=HILL_FINE?4:1;
            if(lift<after-9*span)lift=after-9*span;
            if(lift>after+19*span)lift=after+19*span;
        }
        any|=lift;
        i16 *out=hillLift+r;
        out[0]=(i16)lift;
        if(r>=HILL_FINE){
            int step=after-lift;
            out[1]=(i16)(lift+(step>>2));out[2]=(i16)(lift+(step>>1));out[3]=(i16)(lift+((3*step)>>2));
        }
        after=lift;
    }
    return any;
}
static HILL_ROM void hillLifts(void){
    int end=hillEnd,eye=frontView?0:(hillLook*(hillRace1?HILL_SINK*256/HILL_FOOT:HILL_EYE))>>12;
    if(eye!=hillEye){
        hillEye=eye;
        // 65536/(1+eye) as a series: no division helper in Thumb code.
        hillEyeInv=65536-256*eye+eye*eye-((eye*eye*eye*(256-eye))>>16);
        for(int r=HILL_NEAR-3;r<=HILL_ROWS;r++)hillLift[r]=(i16)(-(r*eye)>>4);
    }
    const Section *m=mesh;
    int s=clamp(car.s>>4,0,ROAD_END*256),last=ROAD_END*256-s;
    m+=s>>8; s&=255; last+=s;
    int h0=point7(m,s,last);
    int local=point7(m,s+8*256,last)-h0;
    int mean=point7(m,s+32*256,last)-h0;
    // Follow the local tangent. Preserve a fraction of the long grade
    // in view instead of cancelling it with the camera on a steady slope.
    int pitch=(local*(frontView?135:113)+64)>>7;
    int reveal=(mean*(frontView?50:61)+256)>>9;
    if(hillView>=4)reveal+=reveal>>1;
    int p=clamp(pitch-reveal,-5632,5632);
    int k=(p*(frontView?234:329)+512)>>10;
    int ref=(end+1)*256;
    int plane=tilt7(ref,-p,-k)+(((point7(m,s+hillRay[end].p,last)-h0)*hillRay[end].gain+4096)>>13);
    int factor=(plane*(frontView?1456:1598)+128)>>8;
    // Rows 0 and 1 are never visible (road begins at r=3).
    // Put the contact row and the normalised horizontal pitch term there.
    // w=(1+tan(pitch)*screenY/F)/(1+tan(pitch)*anchorY/F).
    int ka=(ref*k)>>14;
    hillLift[0]=(i16)end;
    hillLift[1]=(i16)(k-((k*(ka-((ka*ka)>>14)))>>14));
    int any=projectMesh7(m,s,last,h0,factor,p,k,eye);
    // Skip only the identity mapping, never an uphill or downhill row.
    if(!any && !flatW5){
        for(int r=3;r<=HILL_ROWS;r++)hillRow[HILL_UP+r]=(i16)(r*256);
        hillTop=3;
    }
    flatW5=!any;
}
// Walk the display lines: the stretched near road from the bottom up, in
// place, then the bent road above it from a copy.
static FAST void hillBend(Scan *row,int bottom){
    static int was;
    int end=hillEnd,eye=hillEye;
    HillPix *a=hillPix+(end-2);
    for(int r=end;r>=3;r--,a--){
        const Scan *o=row+r;
        a->pa=o->pa|(o->y<<14); // y is a whole texel <<8, below 1024 texels
        a->x=o->x;
    }
    int last=16*end-hillLift[end],line=(last-1)&~15;
    if(eye|was){
        was=eye;
        int inv=hillEyeInv,at=bottom*inv;
        i16 *map=hillRow+HILL_UP+bottom;
        for(int y=bottom;y>line>>4;y--,at-=inv){
            const Scan *n=row+(at>>16);
            int part=(at>>8)&255;
            Scan *o=row+y;
            u32 tex=n->y;
            *map--=(i16)(at>>8);
            o->pa=n->pa+(((int)(n[1].pa-n->pa)*part)>>8);
            o->x=n->x+(((int)(n[1].x-n->x)*part)>>8);
            o->y=tex;
        }
    }
    a=hillPix+(end-2);
    unsigned pa1=a->pa&0x3fffff;
    int x1=a->x;
    for(int r=end-1;r>=3;r--){
        int y=16*r-hillLift[r];
        a--;
        unsigned word=a->pa,pa=word&0x3fffff;
        int x=a->x;
        if(line>=y){
            int gap=last-y,inv=gap<64?hillInv[gap]:64;
            int dpa=(int)(pa1-pa),dx=x1-x;
            Scan *o=row+(line>>4);
            i16 *map=hillRow+HILL_UP+(line>>4);
            do{
                int part=((line-y)*inv)>>4;
                if(part>255)part=255;
                *map--=(i16)(r*256+part);
                o->pa=pa+((dpa*part)>>8);
                o->x=(u32)(x+((dx*part)>>8));
                o->y=(word>>22)<<8;
                o--;
                line-=16;
            }while(line>=y);
        }
        if(y<last)last=y;
        pa1=pa;x1=x;
    }
    hillTop=(line>>4)+1;
}
static HILL_ROM int hillPitch1(void){return hillRace1?0:(hillLook*HILL_PITCH+2048)>>12;}
// Lower the panorama with the road when its far end drops, so the gap shows
// the finished shoulder. Lines keep skyRows[] when the road is level or higher.
static HILL_ROM void hillSky(void){
    int drop=clamp(hillTop-3,0,HILL_DROP);
    hillLook+=((frontView?0:(drop<10?drop:10)*410)-hillLook)>>4;
    // Anchor the rigid player at the same rear contact ray as the road.
    // This is in the near field. It follows the eye, never the far crest.
    hillSink=(-hillLift[HILL_FOOT-1]+8)>>4;
    carY+=hillSink; // project() has just set it from the horizon
    hillDrop=drop;hillSkyRows=skyLookup[frontView][drop];
    if(drop!=hillBankDrop[bank]){hillBankDrop[bank]=(u8)drop;skyLines33[bank]=0;}
}
static HILL_ROM void hillApply(Scan *row){
    // Reproject every change of camera or track position. Never let the
    // texture DMA budget determine which profile anchors this frame.
    static int station;
    if(row){
        if(hillEnd>3){
            if(!flatW5)hillBend(row,158-horizon);
            for(int y=-HILL_UP;y<hillTop;y++){row[y].pa=row[y].x=row[y].y=0;hillRow[y+HILL_UP]=0;}
        }
        hillSky();
        return;
    }
    int view=hillMakeView();
    if(hillMode1(hills34)==HILLS_OFF1){
        if(hillView!=view){hillTables();hillTop=3;}
        return;
    }
    // While stopped, both pitch smoothing and exposure can still settle.
    if(hillView==view && car.s==station && !hillLook && !hillEye && !hillKept){
        hillKept=1;
        return;
    }
    hillKept=0;station=car.s;
    if(hillView!=view)hillTables();
    hillLifts();
}
static FAST int hillShift(int r){ // Q8 flat row to whole pixels
    int k=(r>>8); if((unsigned)(k-3)>HILL_ROWS-4)k=k<3?3:HILL_ROWS-1;
    int a=hillLift[k];
    return (a+(((hillLift[k+1]-a)*(r&255))>>8)+8)>>4;
}
// Strictly ordered projected depths make a second crest search redundant.
static FAST int hillCar(int r){
    if(r>=hillEnd*256)return -((r*hillEye)>>8);
    if(r<768)r=768;
    int i=r>>8,a=hillLift[i];
    return a*16+(((hillLift[i+1]-a)*(r&255))>>4);
}
#endif
