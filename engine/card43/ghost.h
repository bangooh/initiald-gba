// GBA cache for two recent driver/course/weather keys. The high-resolution
// in-session trajectory is never replaced until another key is requested.
// The cache only borrows the bitmap menu staging area, outside timed RUN.
// 200 bytes per entry, 61 regular positions plus the actual finish.
// For each: 14 bits station in metres, 6 bits quarter-metre lateral,
// 4 bits signed heading at 11.25 degrees. No wheel/lock capture here.
static int pageGhost43(int side,u8 *data,int save){
    for(int i=19;i>=0;i--){
        int index=side*20+i,slot=index/8,row=26+(index&7);
        if(save)putRow43(slot,row,data+10*i);
        else if(!readRow43(slot,row,data+10*i))return 0;
    }
    return 1;
}
static int validGhost43(int side,u8 *p){
    return pageGhost43(side,p,0)&&p[0]&&p[0]<=180&&p[1]<35&&
           p[2]<carsInfo20[p[1]].colors&&driverWord(p+4)>=3000&&
           driverWord(p+4)<=108000&&(hashRows43(p,198)&65535)==(unsigned)(p[198]|p[199]<<8);
}
// A ghost belongs to the driver encoded in its key. Its 20 rows span
// multiple slots, independent of the owner's slot. Delete only that owner's
// keys and preserve rows borrowed from this slot by any other driver.
static __attribute__((noinline)) void clearProfiles43(unsigned slot){
    if(slot>=5)return;
    ghost31Forget(slot);
    unsigned previousCourse43=courseId;
    unsigned restore=0;
    for(unsigned side=0;side<2;side++){
        u8 *p=objectImage+side*200;
        if(!validGhost43(side,p))continue;
        unsigned start=20*side;
        if((p[0]-1u)/36==slot){
            // A key inside the erased slot is already cleared by clearDriver.
            if(start/8!=slot){
                p[0]=0;
                putRow43(start/8,26+(start&7),p);
            }
        }else restore|=1u<<side;
    }
    for(courseId=0;courseId<18;courseId++)clearDriver(slot);
    courseId=previousCourse43;
    for(unsigned i=0;i<8;i++){
        unsigned index=slot*8+i;
        if(restore&(1u<<(index/20)))
            putRow43(slot,26+i,objectImage+10*index);
    }
}
static __attribute__((noinline)) void saveGhost43(void){
    GhostState31 *g=&ghost31;
    if(!g->saved||g->frames!=(unsigned)car.frames||g->frames<3000||
       g->finish6000!=precise28(car.frames,crossing28.lag[3])||
       g->saved!=1u+driverIndex*36+courseId*2+!!ROAD_WET)return;
    u8 *p=objectImage;
    int oldest=-1,newest=-1,seq=0;
    for(int i=0;i<2;i++)if(validGhost43(i,p)){
        if(newest<0||(signed char)(p[3]-seq)>0){newest=i;seq=p[3];}
        if(p[0]==g->saved){
            if(driverWord(p+8)<=g->finish6000)return;
            oldest=i;
        }
    }
    if(oldest<0)oldest=newest==0;
    p[0]=g->saved;p[1]=g->model;p[2]=g->paint;p[3]=seq+1;
    driverPutWord(p+4,g->frames);driverPutWord(p+8,g->finish6000);
    unsigned interval=(g->frames-2)/61+1;
    g->key=g->saved;
    for(unsigned i=0;i<=61;i++){
        unsigned frame=1+interval*i;
        if(frame>g->frames)frame=g->frames;
        GhostPose31 v;
        if(!ghost31At(frame<<8,&v)){g->key=0;return;}
        unsigned s=(v.s+2048)>>12;
        int x=(v.x+512)>>10;
        int a=(v.body+46080+1440)/2880-16;
        unsigned word=s|((clamp(x,-32,31)&63)<<14)|((clamp(a,-8,7)&15)<<20);
        for(int j=0;j<3;j++)p[12+i*3+j]=word>>(8*j);
    }
    g->key=0;
    unsigned h=hashRows43(p,198);p[198]=h;p[199]=h>>8;
    pageGhost43(oldest,p,1);
}
static __attribute__((noinline)) void restoreGhost43(void){
    if(mode19!=ATTACK||timedMode!=LIMIT_DRIVE||draft.section)return;
    GhostState31 *g=&ghost31;
    unsigned key=1+driverIndex*36+courseId*2+!!ROAD_WET;
    if(g->saved==key)return;
    u8 *p=objectImage;
    for(int k=0;k<2;k++){
        if(!validGhost43(k,p)||p[0]!=key)continue;
        unsigned frames=driverWord(p+4);
        unsigned interval=(frames-2)/61+1,n=1+(frames-2)/interval;
        g->saved=0;
        for(unsigned i=0;i<=n;i++){
            const u8 *b=p+12+3*i;
            unsigned v=b[0]|b[1]<<8|b[2]<<16;
            int x=(int)((v>>14&63)^32)-32,a=(int)((v>>20)^8)-8;
            int s=i==n?ROAD_END:(int)(v&16383u);
            ghost31Pack(g->data+i*5,s*4096,x*1024,a*2880,0,0);
        }
        g->frames=frames;g->interval=interval;g->count=n;
        g->variable=0;g->finish6000=driverWord(p+8);g->model=p[1];g->paint=p[2];
        g->saved=key;
        return;
    }
}
