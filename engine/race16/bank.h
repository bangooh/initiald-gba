// R60. Use terrain cross-sections at fixed world positions every 2 m.
 // Sample the same camera rays and interpolate adjacent stations in Q8.
 // Rounding the world station first causes near columns to change abruptly.
#include "../build/world/fine.h"
// W4. Keep low slopes 1:1. Compress tall profiles before interpolation,
// rather than clipping distinct perspective samples to the same height.
// Leave 12 texture rows for wire and one for the repeated sky sample.
// For d=max(0, projected-24), 24+round(32*d/(32+d)), saturated at 51.
static const u8 bankHeight4[256]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,
    16,17,18,19,20,21,22,23,24,25,26,27,28,28,29,30,
    30,31,32,32,33,33,34,34,35,35,36,36,36,37,37,37,
    38,38,38,39,39,39,39,40,40,40,40,41,41,41,41,42,
    42,42,42,42,43,43,43,43,43,43,44,44,44,44,44,44,
    44,44,45,45,45,45,45,45,45,45,46,46,46,46,46,46,
    46,46,46,46,47,47,47,47,47,47,47,47,47,47,47,47,
    47,48,48,48,48,48,48,48,48,48,48,48,48,48,48,48,
    48,49,49,49,49,49,49,49,49,49,49,49,49,49,49,49,
    49,49,49,49,49,49,50,50,50,50,50,50,50,50,50,50,
    50,50,50,50,50,50,50,50,50,50,50,50,50,50,50,50,
    50,50,50,51,51,51,51,51,51,51,51,51,51,51,51,51,
    51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,
    51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,
    51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,
    51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,51,
};
// A corner between adjacent rays must survive when the projected
// segment is narrower than one tile. Evaluate the same bounded slope
// as terrainMap at both bracketing grid lines in pixel coordinates.
static __attribute__((noinline)) void peak15(int x,int w,int h){
    int i=x>>3;
    for(int k=0;k<2;k++,i++){
        int d=k?8-(x&7):(x&7);
        int a=w-((5*d+4)>>3),c=h-((3*d+4)>>3);
        if((unsigned)i<32){
            if(a>stone[i])stone[i]=a;
            if(c>crest[i])crest[i]=c;
        }
    }
}
static FAST __attribute__((minsize)) void cutBanks(const u16 *mesh16,int face16){
    const u8 *p=banks+bankOffset[courseId];
    int last[2]={120,120},lh[2]={0,0},lw[2]={0,0};
    for(int j=0;j<32;j++)crest[j]=stone[j]=0;
    int m=car.s>>12;
    // Convert the road's screen-space origin into the fixed BG1 coordinates.
    int rowOrigin=768+(skyBase()-horizon-4)*256;
    // R64. The former 20 -> 12 m interval could miss a short rock face
    // between samples, then project it a second time at the nearer ray.
    // Add 16 m, retaining the original samples and far-field budget.
    for(int d=mesh16?68:36;d>=4;d-=d>36?16:d>20?8:4){
        int r=depth[d*4+12][frontView?2:0];
        int depth16=r; if(r<768)r=768;
        int j=horizon+1+(r>>8)-VERGE_TOP;
        if(j+VERGE_TOP>=159)continue;
        int sc=visualScale[j]+(((visualScale[j+1]-visualScale[j])*(r&255))>>8);
        int cx=visualX[j]+(((visualX[j+1]-visualX[j])*(r&255))>>8);
        if(depth16<768)sc=(sc*depth16*85+32768)>>16;
        int at=clamp(m+d,0,ROAD_END);
        const Edge *e=edges+at;
        const u8 *b=p+((at&~1)*2);
        int f=at==ROAD_END?0:((car.s>>5)+d*128)&255;
        int scale=(sc*(frontView?256:228)+128)>>8;
        for(int side=0;side<2;side++,b+=2){
            int gap=side==face16?(mesh16[d]>>8)<<7:6144;
            int offset=side?e->r+gap:-e->l-gap;
            int x=(cx+((offset*sc)>>12)+((samplePan&7)<<8)+128)>>8;
            int w=b[0]*256+(b[4]-b[0])*f;
            int h=b[1]*256+(b[5]-b[1])*f;
            // Project top and shared seam relative to the opaque BG2 shoulder.
            int wh=w?bankHeight4[clamp(((((w*scale)>>12)-r+rowOrigin)*invSky+131072)>>18,0,255)]:0;
            int hh=h?bankHeight4[clamp(((((h*scale)>>12)-r+rowOrigin)*invSky+131072)>>18,0,255)]:wh;
            if(hh<wh)hh=wh;
            // Account for the two scanlines per texel at the foot of the bank.
            int bias=frontView?1:3;
            if(wh && wh<8)wh=clamp(((wh*5+4)>>3)+bias,wh,8);
            if(hh && hh<8)hh=clamp(((hh*5+4)>>3)+bias,hh,8);
            int k=last[side],n=x>k?x-k:k-x;
            // P15. Intersect the projected segment in whole pixels with
            // BG1 column rays. A sample crossing x+4 no longer shifts
            // every point of the neighbouring intervals by a full tile.
            if(n && !((k<0&&x<0)||(k>248&&x>248))){
                static const u16 recip[512]={
                    65535,65535,32768,21845,16384,13107,10923,9362,8192,7282,6554,5958,5461,5041,4681,4369,
                    4096,3855,3641,3449,3277,3121,2979,2849,2731,2621,2521,2427,2341,2260,2185,2114,
                    2048,1986,1928,1872,1820,1771,1725,1680,1638,1598,1560,1524,1489,1456,1425,1394,
                    1365,1337,1311,1285,1260,1237,1214,1192,1170,1150,1130,1111,1092,1074,1057,1040,
                    1024,1008,993,978,964,950,936,923,910,898,886,874,862,851,840,830,
                    819,809,799,790,780,771,762,753,745,736,728,720,712,705,697,690,
                    683,676,669,662,655,649,643,636,630,624,618,612,607,601,596,590,
                    585,580,575,570,565,560,555,551,546,542,537,533,529,524,520,516,
                    512,508,504,500,496,493,489,485,482,478,475,471,468,465,462,458,
                    455,452,449,446,443,440,437,434,431,428,426,423,420,417,415,412,
                    410,407,405,402,400,397,395,392,390,388,386,383,381,379,377,374,
                    372,370,368,366,364,362,360,358,356,354,352,350,349,347,345,343,
                    341,340,338,336,334,333,331,329,328,326,324,323,321,320,318,317,
                    315,314,312,311,309,308,306,305,303,302,301,299,298,297,295,294,
                    293,291,290,289,287,286,285,284,282,281,280,279,278,277,275,274,
                    273,272,271,270,269,267,266,265,264,263,262,261,260,259,258,257,
                    256,255,254,253,252,251,250,249,248,247,246,245,245,244,243,242,
                    241,240,239,238,237,237,236,235,234,233,232,232,231,230,229,228,
                    228,227,226,225,224,224,223,222,221,221,220,219,218,218,217,216,
                    216,215,214,213,213,212,211,211,210,209,209,208,207,207,206,205,
                    205,204,204,203,202,202,201,200,200,199,199,198,197,197,196,196,
                    195,194,194,193,193,192,192,191,191,190,189,189,188,188,187,187,
                    186,186,185,185,184,184,183,183,182,182,181,181,180,180,179,179,
                    178,178,177,177,176,176,175,175,174,174,173,173,172,172,172,171,
                    171,170,170,169,169,168,168,168,167,167,166,166,165,165,165,164,
                    164,163,163,163,162,162,161,161,161,160,160,159,159,159,158,158,
                    158,157,157,156,156,156,155,155,155,154,154,153,153,153,152,152,
                    152,151,151,151,150,150,150,149,149,149,148,148,148,147,147,147,
                    146,146,146,145,145,145,144,144,144,143,143,143,142,142,142,142,
                    141,141,141,140,140,140,139,139,139,139,138,138,138,137,137,137,
                    137,136,136,136,135,135,135,135,134,134,134,133,133,133,133,132,
                    132,132,132,131,131,131,131,130,130,130,130,129,129,129,129,128,
                };
                int step=x>k?1:-1;
                int inv=n<512?recip[n]:(recip[clamp(n>>3,1,511)]>>3);
                int dw=(wh-lw[side])*inv,dh=(hh-lh[side])*inv;
                int start=clamp((k+(step>0?7:0))>>3,0,31);
                int skip=(start*8-k)*step;
                int a=(lw[side]<<16)+32768+skip*dw,c=(lh[side]<<16)+32768+skip*dh;
                int stop=step>0?(x>>3)+1:((x+7)>>3)-1;
                for(k=start;k!=stop && (unsigned)k<32;k+=step,a+=8*dw,c+=8*dh){
                    if(stone[k]<(a>>16))stone[k]=a>>16;
                    if(crest[k]<(c>>16))crest[k]=c>>16;
                }
            }
            // Extra peak pass on dry-land routes without a mesh pass.
            // Snow and wire routes retain the pixel intersections alone.
            if((0xffccu>>courseId)&1u)peak15(x,wh,hh);
            last[side]=x;lw[side]=wh;lh[side]=hh;
        }
    }
}
