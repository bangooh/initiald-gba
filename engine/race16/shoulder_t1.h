// ID81T1. A 0x4000 rise selects a verge object. Its base is on the
// projected road, independent of the BG1 bank and wall silhouette.
// Keep these cold paths in ROM to avoid filling the fast code area.
enum { VERGE_RISE_T1 = 0x4000 };
// Return clearance in Q8 pixels, positive outwards. The road rasterizer
// wrote the two shoulders at flat rows. Sample them at the visible depth.
static inline int marginT4(int x,int flat,int right){
    int i=horizon+1+(flat>>8)-64;
    const int *p=verge[right]+i;
    int edge=p[0];
    if((flat&255) && i<95)edge+=((p[1]-edge)*(flat&255))>>8;
    int d=(x*256)-edge;
    return right?d:-d;
}
static inline int rootT4(int *x,int r,int *foot,int right){
    int y=*foot-horizon-1;
    if(y<hillTop || *foot>=160)return 0x400;
    const i16 *z=hillRow+HILL_UP+y;
    int flat=*z;
    // A flat row increases towards the player. A crest can skip many
    // rows at once. A single rounded contact must not trigger that rule.
    if(flat>r+256 && (y==hillTop || z[-1]>=r))return 0xc00;
    int clear=marginT4(*x,flat,right);
    if(clear>=256)return 0x400;
    // When rounding on a bend puts the stem over asphalt, prefer keeping
    // the original X over sliding along a rapidly changing road edge.
    if(y>hillTop && marginT4(*x,z[-1],right)>=256){--*foot;return 0x400;}
    // Re-test occlusion on the proposed lower scanline before moving.
    if(*foot<159 && (flat<r || z[1]<=r+256) &&
       marginT4(*x,z[1],right)>=256){++*foot;return 0x400;}
    int need=(511-clear)>>8;
    // At a crest expose the trunk behind the silhouette until a single
    // pixel of clearance is enough. Do not drag it across the shoulder.
    if(need>3 || (y==hillTop && need>1))return 0xc00;
    *x+=right?need:-need;
    return 0x400;
}
static HILL_ROM void shoulderT1(int type,int x,int r,int height,int flip,int record,int right,int low,int ink){
    if(height<4)return;
    // Carry both the below-grade offset and the road profile in Q8.
    int foot=((low?low:((horizon+1)<<8)+r)+128-hillCar(r))>>8;
    int layer=0xc00;
    if(height<=64)height=treeMip68[height];
    if(!low){
        // Keep both the anchor and the sampled stem clear of the inner edge.
        // The leftmost/rightmost point can differ after flipping or a mip change.
        int h=height>64?64:height;
        int dx=stem9[stemRow9[(type-TREE_FIRST70)*2+flip]][h];
        int inward=(right?dx<0:dx>0)?dx:0;
        x+=inward;
        layer=rootT4(&x,r,&foot,right);
        x-=inward;
        // Match the last sampled opaque row, including the native sprite fallback.
        if(height==8||height==16||height==32||height>=64)++foot;
    }
    int slot=items,request=queued68;
    int stretch=height>32&&signShapes[type][0].h==32;
    if(stretch)tall70(type,x,foot,height>64?64:height,flip);
    else if(height>64)closeTree68(type,x,foot,height>112?112:height,flip,record);
    else shape(type,x,foot,height,flip);
    if(items==slot)return;
    // closeTree68 assumes the trunk is hidden by the road on the
    // native fallback. Keep both native and queued versions grounded.
    Obj *o=obj+slot;
    if(!low&&!stretch&&height>64)o->a=(o->a&~255)|((foot-64)&255);
    // Apply the same depth result to normal and deferred affine draws.
    // This mask also protects any native-scale fallback bound
    // to a matrix request that cannot be granted this refresh.
    if(stretch)forest9.fallback|=slots10[type*5];
    o->c=(o->c&1023)|layer|ink;
    if(queued68>request){
        TreeRequest68 *q=requests68+request;
        q->c=(q->c&1023)|layer|ink;
    }
}
