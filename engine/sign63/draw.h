// R65. Project each sign face and its support on the same camera ray.
// A station stores the lateral position in Q8. Heights are in metres Q6.
typedef struct { i16 side; u16 first,count; } Station63;
typedef struct { i16 top,bottom; u16 small,large,span; } Panel63;
#include "data.h"
#include "tiny64.h"
_Static_assert(sizeof(mini64)/2 == sizeof(listPanel63)/sizeof(Panel63),"panel lookup");

static __attribute__((noinline)) void emitBoard63(int record,int d){
    if(d<704 || items>=112)return;
    const Station63 *s=listStation63+boardIndex63[courseId][record];
    if(!s->count)return; // a shared front and rear plate uses only the original station
    const Panel63 *first=listPanel63+s->first;
    int ray=d;
    // Hold the furthest valid row while the first one-pixel marks arrive.
    if(d<768)d=768;
    int j=horizon+1+(d>>8)-VERGE_TOP;
    if((unsigned)j>=159-VERGE_TOP)return;
    int sx=visualScale[j]+(((visualScale[j+1]-visualScale[j])*(d&255))>>8);
    int cx=visualX[j]+(((visualX[j+1]-visualX[j])*(d&255))>>8);
    int x=(cx+((s->side*sx)>>8)+128)>>8;
    if((unsigned)(x+8)>=256)return;
    int sy=frontView?sx:((sx*228+128)>>8);
    int baseQ8=((horizon+1-hillShift(d))<<8)+d;
    int foot=(baseQ8+128)>>8;
    int roof=(baseQ8+128-((first->top*sy)>>6))>>8;
    // Cull in continuous projection space. Rounding the two endpoints
    // independently used to toggle the entire stack for several frames.
    if(first->top*sy < 2*64*256 || roof>=160)return;
    int mount=roof+1;
    // All faces are submitted in source order. Quantising the spacing
    // must not decide which panel or which subsequent panel survives.
    for(int k=0;k<s->count && items<113;k++){
        const Panel63 *p=first+k;
        int up=baseQ8-((p->top*sy)>>6);
        int down=baseQ8-((p->bottom*sy)>>6);
        int y=(up+down+256)>>9;
        if(!k)mount=y;
        if(y>=168)break;
        if(y< -8)continue;
        int target=(p->span*sy+8192)>>14;
        // A material-64 directional plate is a narrow rectangle under
        // the round signs. Preserve the same pole and camera projection.
        if(p->small&0xf000){
            if(target<3)continue;
            int big=target>8,w=big?16:8;
            if(x<=-w/2||x>=240+w/2||y<=-4||y>=164)continue;
            int rate=clamp((w-target)*(big?2:4),0,15);
            Obj *o=obj+items++;
            o->a=((y-4)&255)|(rate?256:0)|(big?0x4000:0);
            o->b=((x-w/2)&511)|(rate<<9);
            o->c=big?p->large:p->small;
            continue;
        }
        int big=target>8 && p->large;
        int w=big?16:8;
        if(x<=-w/2||x>=240+w/2||y<=-w/2||y>=160+w/2)continue;
        int rate=clamp((w-target)*(big?2:4),0,15);
        int dx=0,tile=big?p->large:p->small;
        if(target<=4){
            if(target<=1 || ray<736){
                tile=962;rate=0;
            }else{
                tile=mini64[s->first+k];
                dx=target>2;rate=target==2?15:target==3?9:0;
            }
        }
        Obj *o=obj+items++;
        o->a=((y-w/2-dx)&255)|(rate?256:0);
        o->b=((x-w/2-dx)&511)|(rate<<9)|(big?0x4000:0);
        o->c=0x9400|tile;
    }
    // Place continuous strips behind the faces. Last strip ends at the
    // projected ground even when the full length is greater than 32 pixels.
    if((unsigned)x>=240)return;
    if(ray<736)return;
    int start=clamp(mount,0,160),end=foot<160?foot:160;
    int length=end-start;
    if(length<=0)return;
    if(length<8){
        // The mast is covered by the upper face at its top. Keep the last
        // opaque row at foot-1, including where a small diamond narrows.
        int h=length,rate=0,top=end-8,tile=744;
        if(h<=2){rate=15;top=end-7;}
        else if(h==3){rate=9;top=end-7;}
        else if(h>=5){
            tile=736;
            rate=h==5?15:h==6?9:4;
            top=end-(h==7?8:7);
        }
        Obj *o=obj+items++;
        o->a=(top&255)|(rate?256:0);
        o->b=((x-4)&511)|(rate<<9);
        o->c=0x9400|tile;
        return;
    }
    int tile=sx<3584?736:740;
    int n=end-start>=32?32:end-start>=16?16:8;
    for(int y=start;y<end && items<116;y+=n){
        // The mast has identical 8-pixel rows throughout its 32-pixel
        // tile strip. Fit the tail with the shortest legal OBJ and anchor
        // its last opaque row at end-1. Keep the same slots and order.
        if(y+n>end)n=end-y<=8?8:end-y<=16?16:n;
        int top=y+n>end?end-n:y;
        if(top<roof)top=roof;
        Obj *o=obj+items++;
        o->a=(top&255)|(n>8?0x8000:0);
        o->b=((x-4)&511)|(n==32?0x4000:0);
        o->c=0x9400|tile;
    }
}

static void relocateTrees68(int begin,int end,int count);

// In an overlapping transparent OBJ box, an earlier tree can mask the
// post even though it is on a lower priority plane. Keep each Akagi
// assembly in front of the preceding run of priority-3 scenery.
// Preserve the affine matrix word of every slot and every other order.
static __attribute__((noinline)) void board63(int record,int d){
    int first=items;
    emitBoard63(record,d);
    for(int j=first;j<items;j++)protectTile10(obj[j].c);
    if((unsigned)(courseId-4)>=2 || items-first<2)return;
    int left=first;
    while(left>0 && ((obj[left-1].c>>10)&3)==3)left--;
    if(left==first)return;
    // The complete sign is inserted here, moving [left,first) to the right.
    // Keep deferred whole-tree transforms bound to the original tree.
    relocateTrees68(left,first,items-first);
    for(int i=first;i<items;++i,++left){
        u16 a=obj[i].a,b=obj[i].b,c=obj[i].c;
        for(int j=i;j>left;--j){
            obj[j].a=obj[j-1].a;
            obj[j].b=obj[j-1].b;
            obj[j].c=obj[j-1].c;
        }
        obj[left].a=a;obj[left].b=b;obj[left].c=c;
    }
}
