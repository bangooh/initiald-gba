// Emit after landmarks to preserve the tree slot and camera history.
// Priority 3 allows BG2 to cover the shaft at its contact with the shoulder.
#include "posts.h"
static __attribute__((noinline)) void drawPosts60(void){
    // Reserve the static strips and the tip tiles for the post renderer.
    forest9.busy|=protect10[765&511]|protect10[769&511]|protect10[775&511]|protect10[776&511]|protect10[918&511]|protect10[922&511]|protect10[925&511]|protect10[928&511];
    const Post60 *list=courseId==12?posts12:posts13;
    int lo=0,hi=(int)((courseId==12?sizeof(posts12):sizeof(posts13))/sizeof(*posts12))-1;
    int stop=car.s+(64<<12);
    int start=car.s+(frontView?4096:-3*4096);
    while(lo<hi){
        int mid=(lo+hi)>>1;
        if(list[mid].station*512<start)lo=mid+1;else hi=mid;
    }
    const Post60 *p=list+lo;
    for(;p->station*512<stop && items<112;p++){
        int gap=p->station*512-car.s;
        int idx=(gap>>10)+12;
        int a=depth[idx][frontView?2:0],b=depth[idx+1][frontView?2:0];
        int d=a+(((b-a)*(gap&1023))>>10);
        if(d<768)continue;
        int row=horizon+1+(d>>8);
        if(row>=159)continue;
        int j=row-VERGE_TOP;
        int sx=visualScale[j]+(((visualScale[j+1]-visualScale[j])*(d&255))>>8);
        int cx=visualX[j]+(((visualX[j+1]-visualX[j])*(d&255))>>8);
        int x=(cx+((p->side*sx)>>8)+128)>>8;
        if((unsigned)(x+1)>=242)continue;
        int sy=frontView?sx:((sx*228+128)>>8);
        int roof=horizon+1+((d+128-((p->top*sy)>>6))>>8)-hillShift(d);
        int u=clamp(x+(pan&7),0,247);
        const u8 *map=edge8[frontView];
        int base=edge58(map,support,u)+1;
        if(base>horizon+4)base=horizon+4;
        base+=hillDrop;
        // Fade into the horizon by growing the upper tip, not by moving the foot.
        if(gap>(46<<12)){
            int reveal=clamp(((64<<12)-gap)>>8,0,288);
            roof=base-(((base-roof)*reveal*57+8192)>>14);
        }
        if(roof<0)roof=0;
        if(roof>=base)continue;
        int w=sx<1100?1:sx<1829?2:3;
        int tile=w==1?765:w==2?769:918;
        // Shorten the last strip at the projected shoulder. The background
        // alone cannot hide the bottom pixels above the road horizon.
        int span=base-roof;
        if(span<8){
            static const u16 tips[]={775,776,922,923,924,925,928};
            Obj *o=obj+items++;
            o->a=roof;o->b=(x-4)&511;o->c=0xdc00|tips[span-1];
            continue;
        }
        int size=span<16?8:span<32?16:32;
        int attrA=size==8?0:0x8000;
        int attrB=(size==32?0x4000:0)|((x-4)&511);
        for(int y=roof;y<base;y+=size){
            int pos=y>base-size?base-size:y;
            Obj *o=obj+items++;
            o->a=attrA|pos;
            o->b=attrB;
            o->c=0xdc00|tile;
        }
    }
}
