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
static FAST __attribute__((minsize)) void cutBanks(void){
    const u8 *p=banks+bankOffset[courseId];
    int last[2]={15,15},lh[2]={0,0},lw[2]={0,0};
    for(int j=0;j<32;j++)crest[j]=stone[j]=0;
    int m=car.s>>12;
    // Convert the road's screen-space origin into the fixed BG1 coordinates.
    int rowOrigin=768+(skyBase()-horizon-4)*256;
    // R64. The former 20 -> 12 m interval could miss a short rock face
    // between samples, then project it a second time at the nearer ray.
    // Add 16 m, retaining the original samples and far-field budget.
    for(int d=36;d>=4;d-=d>20?8:4){
        int r=depth[d*4+12][frontView?2:0];
        if(r<768)r=768;
        int j=horizon+1+(r>>8)-VERGE_TOP;
        if(j+VERGE_TOP>=159)continue;
        int sc=visualScale[j]+(((visualScale[j+1]-visualScale[j])*(r&255))>>8);
        int cx=visualX[j]+(((visualX[j+1]-visualX[j])*(r&255))>>8);
        int at=clamp(m+d,0,ROAD_END);
        const Edge *e=edges+at;
        const u8 *b=p+((at&~1)*2);
        int f=at==ROAD_END?0:((car.s>>5)+d*128)&255;
        int scale=(sc*(frontView?256:228)+128)>>8;
        for(int side=0;side<2;side++,b+=2){
            int offset=side?e->r+6144:-e->l-6144;
            int x=(cx+((offset*sc)>>12)+(((samplePan&7)+4)<<8))>>11;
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
            // Clip in screen space after interpolation. A high bank entirely
            // outside the view must not be folded into either edge column.
            if(n>1 && !((k<0&&x<0)||(k>31&&x>31))){
                static const u16 recip[256]={4096,4096,2048,1365,1024,819,683,585,512,455,410,372,341,315,293,273,256,241,228,216,205,195,186,178,171,164,158,152,146,141,137,132,128,124,120,117,114,111,108,105,102,100,98,95,93,91,89,87,85,84,82,80,79,77,76,74,73,72,71,69,68,67,66,65,64,63,62,61,60,59,59,58,57,56,55,55,54,53,53,52,51,51,50,49,49,48,48,47,47,46,46,45,45,44,44,43,43,42,42,41,41,41,40,40,39,39,39,38,38,38,37,37,37,36,36,36,35,35,35,34,34,34,34,33,33,33,33,32,32,32,32,31,31,31,31,30,30,30,30,29,29,29,29,29,28,28,28,28,28,27,27,27,27,27,27,26,26,26,26,26,26,25,25,25,25,25,25,25,24,24,24,24,24,24,24,23,23,23,23,23,23,23,23,22,22,22,22,22,22,22,22,21,21,21,21,21,21,21,21,21,20,20,20,20,20,20,20,20,20,20,20,19,19,19,19,19,19,19,19,19,19,19,18,18,18,18,18,18,18,18,18,18,18,18,18,17,17,17,17,17,17,17,17,17,17,17,17,17,17,16,16,16,16,16,16,16};
                int step=x>k?1:-1;
                int inv=recip[n<256?n:255];
                int dw=((wh-lw[side])*inv)>>4,dh=((hh-lh[side])*inv)>>4;
                int start=clamp(k+step,0,31);
                int skip=(start-k)*step;
                int a=(lw[side]<<8)+skip*dw,c=(lh[side]<<8)+skip*dh;
                int stop=clamp(x,-1,32);
                for(k=start;k!=stop && (unsigned)k<32;k+=step,a+=dw,c+=dh){
                    if(stone[k]<(a>>8))stone[k]=a>>8;
                    if(crest[k]<(c>>8))crest[k]=c>>8;
                }
            }
            if((unsigned)x<32){
                if(stone[x]<wh)stone[x]=wh;
                if(crest[x]<hh)crest[x]=hh;
            }
            last[side]=x;lw[side]=wh;lh[side]=hh;
        }
    }
}
