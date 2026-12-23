// Myogi, dry daytime. 19 source instances advance together regardless
// of visibility. The flight follows world coordinates, not camera pan.
#include "../build/tour/flock_period.h"
extern const i16 flockCam[][6],flight[900][19][4],flockScale[];
extern const u8 flockTiles[];
static int flockTick;
static void flockAdvance(void){
    if(courseId>=2 || night)return;
    if(++flockTick==900)flockTick=0;
}
static __attribute__((noinline)) void flockDraw(void){
    int s=car.s;
    if(s>=FLOCK_LAP)s-=FLOCK_LAP;
    if(s>=FLOCK_LAP)s-=FLOCK_LAP;
    if(courseId&1)s=FLOCK_LAP-s;
    if(s<800*4096 || s>=1232*4096)return;
    const i16 *p=flockCam[(s>>13)-400];
    int a[6],f=s&8191;
    for(int j=0;j<6;j++)a[j]=p[j]+(((flockCam[(s>>13)-399][j]-p[j])*f+4096)>>13);
    int sign=(courseId&1)?-1:1;
    int dx=sign*a[3],dy=sign*a[4],dz=sign*a[5];
    int back=frontView?0:300;
    int eye=frontView?78:166;
    const i16 (*birds)[4]=flight[flockTick];
    for(int j=0;j<19 && items<128;j++){
        int x=birds[j][0]-a[0],z=birds[j][2]-a[2];
        int along=(dx*x+dz*z)>>10;
        int range=along+back;
        if(range<512 || range>=120*64)continue;
        int side=((dx*z-dz*x)>>10)-(mapLateral>>6);
        int sc=flockScale[(range+8)>>4];
        int height=birds[j][1]-a[1]-eye-((along*dy)>>10);
        int u=120-mapCam+((side*sc+8192)>>14);
        int y=horizon-((height*sc+8192)>>14);
        if(u<0 || u>=240 || y<0 || y>=horizon+1)continue;
        // Clip distant birds to the visible opening above the bank.
        int q=u+(pan&7),k=q>>3;
        int surface=skyEdge[k]*8+(skyEdge[k+1]-skyEdge[k])*(q&7);
        if(y+1>=((surface*skyBase())>>9))continue;
        int size=clamp((sc*3+512)>>10,1,6);
        Obj *o=obj+items++;
        o->a=(y-4)&255;
        o->b=(u-4)&511;
        int tile=birds[j][3]*6+size-1;
        o->c=(320+((BATTLE||ghost31Available())?birdRemap[tile]:tile))|0x3c00;
    }
}
