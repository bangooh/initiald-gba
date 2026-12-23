#ifndef REAR57_H
#define REAR57_H
// Rescale only X. The frontmost 32-column slice gives the rear the
// additional room. Keep the source pixel, height and vertical shear at
// every source column. Only commit after all scenery has been submitted.
static struct Width57 { int start,count,model,pose,mx,ratio; } width57;
static int loan57, saved57[4];
static void queueWidth57(int start,int stop,int model,int pose,int mx,int amount){
    int view=clamp(mag(pose-26)-9,0,10);
    int ratio=(view*amount+5)/10; // 2560 denotes another 100 percent
    if(ratio>0)width57=(struct Width57){start,stop-start,model,pose,mx,ratio};
}
static inline void releaseWidth57(void){
    for(int i=0;i<4;++i)obj[loan57*4+i].d=saved57[i];
    loan57=0;
}
static inline void assign57(int index,int pa,int pd,int pc){
    Obj *m=obj+4*index;
    m[0].d=pa;m[1].d=0;
    int slope=div45(mag(pc)*pa+(pd>>1),pd);
    m[2].d=pc<0?-slope:slope;
    m[3].d=pd;
}
// Distance past a sprite centre including the asymmetric last sample.
// A source coordinate at the far right is an excluded edge.
static inline int end57(int distance,int pa,int right){
    unsigned n=mag(distance)*256;
    if((distance<0)==right)return distance<0?-radius45(n,pa):radius45(n,pa);
    int rounded=n?1+radius45(n-1,pa):0;
    return distance<0?-rounded:rounded;
}
// Most graphics end inside the outer 32-column slice. When they spill
// into an 8-column strip, include its independently rounded origin.
static __attribute__((noinline)) int edge57(int extent,int pa,int right,int half){
    if(extent<=48 || !half)return end57(extent-32,pa,right);
    return end57(16,pa,right)+end57(half,pa,!right)+end57(extent-48-half,pa,right);
}
static inline int frontError57(int scale,int f,int right,int half,int want){
    return mag(end57(16,scale,!right)+edge57(f,scale,right,half)-want);
}
static __attribute__((noinline)) unsigned usedMatrices57(void){
    unsigned used=0;
    for(int i=0;i<items;i++)if(obj[i].a&256)used|=1u<<((obj[i].b>>9)&31);
    return used;
}
static __attribute__((noinline)) void applyWidth57(void){
    struct Width57 p=width57;
    const Layout46 *image=&layout46[p.model][p.pose];
    const Parts46 *parts=parts46+image->key;
    int center=parts->rect[0].x*8+48;
    int side=p.pose<26?1:-1;
    int t=side>0?image->x1+1-center:center-image->x0;
    int f=image->x1+1-image->x0-t;
    int nose=f-16,rear=t+16;
    int pd=obj[127].d,pc=(i16)obj[126].d;
    if(pd>1664 || nose<10 || rear<20 || loan57)return;
    // Fade limit for short front slices. Never take more than 1/4.
    int gain=clamp(p.ratio*rear,0,nose*640);
    int extra=div45(gain*2+rear,rear*2);
    // Rounded inverse ratio, without a software division for every frame.
    // d is even for full strength, 2560 + 256 = 2816.
    int d=2560+extra;
    int pa=(d&1)?(pd*2560+d/2)/d:pd-(int)div45((pd*(extra>>1)+((d-2)>>2)),(d>>1));
    int left=(nose*2560-gain+64)>>7;
    int front=div45(pd*nose*20+left/2,left);
    if(pa==pd||pa<128)return;
    unsigned used=usedMatrices57();
    int slot=1;
    while(slot<31&&(used&(1u<<slot)))slot++;
    if(slot==31)return;
    int span0=radius45(4096,pd)+1+radius45(4095,pd);
    int a=radius45(4096,pa),b=1+radius45(4095,pa);
    int span=a+b;
    // Place the outer rear edge on the same sampled pixel as in R56.
    // Budget the remaining horizontal samples for the leading piece.
    int fh=0,th=0;
    if(f>48 || t>48)for(int i=3;i<parts->count;i++){
        Rect46 r=parts->rect[i];
        int at=(r.x*8+r.w*4-center)*side;
        if(at>48)th=r.w*4;
        if(at< -48)fh=r.w*4;
    }
    int delta=span0-span+edge57(t,pd,side>0,th)-edge57(t,pa,side>0,th);
    int budget=span0+edge57(f,pd,side<0,fh)+delta-(side>0?a:b);
    if(budget>2 && nose>=16){
        int error=frontError57(front,f,side<0,fh,budget);
        if(error){
            int aim=div45((nose*256+budget/2)*16,budget*16);
            int high=pd+(pd>>1);
            int candidate=clamp(aim,pd,high);
            int err=frontError57(candidate,f,side<0,fh,budget);
            if(err<error){front=candidate;error=err;}
            if(error && fh && nose>32){
                candidate=clamp(div45((8192+budget/2)*16,budget*16),pd,high);
                if(frontError57(candidate,f,side<0,fh,budget)<error)front=candidate;
            }
        }
    }
    int af=radius45(4096,front),bf=1+radius45(4095,front);
    int leading=side>0?-a-bf:b+af;
    int mx=p.mx+side*delta;
    // One frame only. The RAM coefficients are restored after OAM DMA.
    loan57=slot;
    for(int i=0;i<4;i++)saved57[i]=obj[slot*4+i].d;
    assign57(slot,front,pd,pc);
    assign57(31,pa,pd,pc);
    for(int j=0;j<p.count;j++){
        Obj *o=obj+p.start+j;
        if(((o->b>>9)&31)==0){ assign57(0,pa,pd,(i16)obj[2].d);break; }
    }
    unsigned tile=384;
    int j=0;
    for(int i=0;i<parts->count&&j<p.count;i++){
        Rect46 r=parts->rect[i];
        Obj *o=obj+p.start+j;
        if((o->c&1023)==tile){
            int w=r.w*8,x=r.x*8+w/2-center;
            int first=x*side< -16;
            int dx=first?leading:(i-1)*span;
            if(i>=3){
                int k=first?front:pa;
                int c=first?leading:side*span;
                if(r.x*8==center+48)dx=c+1+radius45(4095,k)+radius45(w*128,k);
                else if(r.x*8+w==center-48)dx=c-radius45(4096,k)-1-radius45(w*128-1,k);
                else dx=rnd(x*(k<=2048?(int)div45(65536,k):65536/k),8);
            }
            int m=first?slot:((o->b>>9)&31);
            o->b=(o->b&0xc000)|(m<<9)|((mx+dx-(o->a&512?w:w/2))&511);
            j++;
        }
        tile+=r.w*r.h*2;
        if(tile==512)tile=240;
    }
}
#endif
