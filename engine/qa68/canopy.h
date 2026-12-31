// R68. Requested height to sprite height, shared by both cameras.
static const u8 treeMip68[65]={
    0,1,2,3,4,5,6,8,8,8,9,11,13,14,16,16,
    16,16,16,18,19,20,21,23,24,25,26,27,29,30,32,32,
    32,32,32,32,34,34,36,38,38,40,42,42,44,44,46,46,
    48,50,50,52,52,54,54,56,56,58,58,60,60,62,62,64,
    64,
};
// One hardware-scaled texture with a fixed trunk contact. GBA OBJ
// affine sampling is centred, so the lower extent is a ceiling.
// Entries hold the inverse scale and extents for full and half images.
static const u8 whole68[][3]={
    {252,33,17},
    {249,33,17},
    {245,34,17},
    {241,34,17},
    {237,35,18},
    {235,35,18},
    {231,36,18},
    {228,36,18},
    {224,37,19},
    {222,37,19},
    {218,38,19},
    {216,38,19},
    {213,39,20},
    {211,39,20},
    {207,40,20},
    {205,40,20},
    {202,41,21},
    {200,41,21},
    {197,42,21},
    {196,42,21},
    {193,43,22},
    {191,43,22},
    {188,44,22},
    {187,44,22},
    {184,45,23},
    {183,45,23},
    {180,46,23},
    {179,46,23},
    {176,47,24},
    {175,47,24},
    {172,48,24},
    {171,48,24},
    {169,49,25},
    {168,49,25},
    {165,50,25},
    {164,50,25},
    {162,51,26},
    {161,51,26},
    {159,52,26},
    {158,52,26},
    {156,53,27},
    {155,53,27},
    {153,54,27},
    {152,54,27},
    {150,55,28},
    {149,55,28},
    {148,56,28},
    {147,56,28},
};
// Reserve a single full drawing per tree. Select at first entry only,
// never based on a fresh density test in the middle of a pass.
typedef struct{
    u32 stamp;
    u8 slot,index,first,thin;
    u8 inv,mirror,m,pad;
    u16 a,b,c;
    i16 oldX,oldY;
} TreeRequest68;
static u32 history68[128];
static TreeRequest68 requests68[12];
static int queued68;
static void relocateTrees68(int begin,int end,int count){
    for(int k=0;k<stretchCount70;k++){
        Stretch70 *s=stretch70+k;
        if(s->slot>=begin && s->slot<end)s->slot+=count;
    }
    for(int j=0;j<queued68;j++){
        TreeRequest68 *q=requests68+j;
        if(q->slot>=begin && q->slot<end)q->slot+=count;
    }
}
static __attribute__((noinline)) void closeTree68(int type,int x,int foot,int height,int flip,int record){
    int thin=signShapes[type][0].w==32,half=thin?16:32;
    if(x<=-half || x>=240+half || items>=116)return;
    // Native-size case. Move the whole drawing while its foot is under
    // the road. Once the road would expose the base, keep it in contact.
    int base=foot;
    if(foot>(horizon+10+hillDrop)){
        int projected=foot-(height-64);
        base=projected<(horizon+10+hillDrop)?(horizon+10+hillDrop):projected;
    }
    int slot=items;
    shape(type,x,base,64,flip);
    if(items==slot)return;
    unsigned index=record&127;
    u32 stamp=((unsigned)(u16)frame<<16)|((unsigned)courseId<<11)
             |((unsigned)frontView<<10)|((unsigned)record>>7<<1);
    u32 prev=history68[index];
    int first=(prev&~1u)!=stamp-65536;
    history68[index]=stamp;
    if((!first&&!(prev&1))||queued68>=12)return;
    int h=height>112?112:height;
    if(height>112 && foot>(horizon+9+hillDrop)){
        int shift=foot-(height-112);
        foot=shift<(horizon+9+hillDrop)?(horizon+9+hillDrop):shift;
    }
    const u8 *p=whole68[h-65];
    int origin=foot-p[1]-64;
    // At the 8-bit Y wrap the upper half has already left the screen.
    int lower=origin < -96;
    if(lower)origin=foot-p[2]-32;
    TreeRequest68 *q=requests68+queued68++;
    q->slot=slot;q->index=index;q->stamp=stamp;
    q->first=first;q->thin=thin;q->inv=p[0];q->mirror=flip;
    q->a=(origin&255)|768|(lower?(thin?0:0x4000):(thin?0x8000:0));
    q->b=((x-2*half-flip)&511)|(lower&&thin?0x8000:0xc000);
    q->c=signShapes[type]->attr+(lower?half:0);
}
static __attribute__((noinline)) void restoreTrees68(void){
    for(int j=0;j<queued68;j++){
        TreeRequest68 *q=requests68+j;
        if(q->m){Obj *m=obj+4*q->m;m[0].d=q->oldX;m[3].d=q->oldY;}
    }
    queued68=0;
}
