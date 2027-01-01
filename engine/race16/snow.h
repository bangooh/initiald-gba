// WetWeather::build, snow mode, stride four. Wrapped phases stay anchored
// to the original world, not to the screen. Per-lens camera offsets in Q8.
extern const u16 snowCam[2][3780][6],snowSeeds[64][6],snowInv[];
extern const u8 snowTiles[];
static int snowTick;
static inline void snowDot(int x,int y,int tile){
    Obj *o=obj+items++;
    o->a=(y-4)&255;o->b=(x-4)&511;o->c=0xd400|(320+tile);
}
static __attribute__((noinline)) void powder(void){
    if(frontView || car.v<3*256 || state!=RUN)return;
    int speed=car.v>>8,d=(angle-192)&255;
    int rx=carX-((sines[d]*41)>>8);
    int ry=carY+((sines[(d+64)&255]*25)>>8);
    // Two contact points every three ticks. Only the first few deposits
    // remain in the chase lens before they leave below the rear bumper.
    for(int age=car.frames%3;age<car.frames && age<15 && items<126;age+=3){
        int y=ry+((age*speed*9)>>8);
        if(y>163)break;
        int w=clamp(3+(speed>>5)+(age>>2),2,8);
        for(int side=-1;side<=1;side+=2){
            int x=rx+side*(24+age)-((sines[d]*age)>>7);
            if(x>=0 && x<240)snowDot(x,y,32+8*(2-age/5)+w-1);
        }
    }
}
static FAST void snowField(int dx,int dy,int dz,int sx,int sy,int sz,int phase1,int phase2,unsigned t,int budget){
    for(int i=0;i<budget && items<128;i++){
        const u16 *seed=snowSeeds[i];
        int x=(i16)(sx+seed[0]+((sines[(phase1+seed[3])&255]*1311)>>8));
        int z=(i16)(sz+seed[2]+((sines[(phase2+64+seed[3])&255]*1092)>>8));
        x=(x*20)>>8;z=(z*24)>>8;
        int along=(x*dx+z*dz)>>10;
        int range=along;
        if(range<180 || range>4092)continue;
        int side=(z*dx-x*dz)>>10;
        int sc=snowInv[(range+4)>>3];
        int u=120-mapCam+((side*sc+32768)>>16);
        if((unsigned)u>=240)continue;
        int y=(i16)(sy+seed[1]-((t*seed[4])>>8));
        int height=((y*10)>>8)-((along*dy)>>10);
        int v=horizon-((height*sc+32768)>>16);
        if((unsigned)v>=160)continue;
        int size=clamp((sc*seed[5]+262144)>>19,1,8);
        int density=clamp((range-154)/96,0,3);
        snowDot(u,v,density*8+size-1);
    }
}
static __attribute__((noinline)) void snowDraw(void){
    powder();
    int cam[6],f=car.s&8191;
    const u16 *a=snowCam[courseId-16][car.s>>13],*b=snowCam[courseId-16][(car.s>>13)+1];
    for(int j=0;j<6;j++)cam[j]=(i16)a[j]+(((i16)(b[j]-a[j])*f+4096)>>13);
    int dx=cam[3],dy=cam[4],dz=cam[5],back=frontView?0:1180;
    int bx=(frontView?312:652)-(dy*back>>10);
    // Centre the wrapping volume at the actual eye, including the chase offset.
    int lateral=mapLateral>>4;
    int ox=(-dx*back-dz*lateral)>>10,oz=(-dz*back+dx*lateral)>>10;
    cam[0]+=ox*256/20;cam[1]+=bx*256/10;cam[2]+=oz*256/24;
    unsigned t=snowTick;
    // Subtract eye and add the wrap's negative half-span before narrowing.
    int sx=32768-cam[0]+(int)((t*100663u)>>12);
    int sy=32768-cam[1];
    int sz=32768-cam[2]+(int)((t*33554u)>>12);
    int phase1=(t*31153u)>>16,phase2=(t*22251u)>>16;
    // In a link race only, reserve the serial slot after an expensive
    // upload. Retain the entire tyre spray and the same world-space seeds.
    // A light frame or either solo camera always uses all 64 candidates.
    // If the road and both bodies are already close to VBlank, draw
    // only the first group of flakes. The snow clock and wheel spray
    // still advance normally, with the same world-space samples.
    int budget=64;
    if(vs29.active){
        int line=LINE;
        if(line>=119 && line<160)budget=line>=146?10:line>=138?20:32;
    }
    snowField(dx,dy,dz,sx,sy,sz,phase1,phase2,t,budget);
}
