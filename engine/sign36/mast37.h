// ROM only. Summit's 8 car tiles are regular OBJs. Matrices 1..30 hold
// shared shrink factors. Matrix 31 belongs to rival, link and ghost cars.
// The Akina data has a single overhead assembly in either direction.
static __attribute__((noinline)) void mastPart37(int cx,int cy,int tile,int twice){
    int pole=tile==724,plate=tile>=732 || twice==2;
    if(twice==2)twice=1;
    int hw=(pole||plate?4:16)<<twice,hh=(pole?16:4)<<twice;
    if(cx<=-hw||cx>=240+hw||cy<=-hh||cy>=160+hh)return;
    Obj *o=obj+items++;
    o->a=((cy-hh)&255)|(pole?0x8000:plate?0:0x4000)|0x100|(twice<<9);
    o->b=((cx-hw)&511)|(plate?0:0x4000);
    o->c=0x9400|tile;protectTile10(tile);
}
static __attribute__((noinline)) void mast37(int type,int meter,int side,int r){
    if(r<768||items>104)return;
    // Match place(), extending the last road tangent when the base has
    // passed scanline 159. The beam is in the air and may exit earlier.
    int row=horizon+1+(r>>8),frac=r&255;
    if(row>158){frac+=(row-158)*256;row=158;}
    int sx=visualScale[row]+(((visualScale[row+1]-visualScale[row])*frac)>>8);
    int centre=visualX[row]+(((visualX[row+1]-visualX[row])*frac)>>8);
    const Edge *e=edges+meter;
    int pos=(side<0?-e->l:e->r)+(side-(side<0?-42:42))*410;
    int x=(centre+((pos*sx)>>12)+128)>>8;
    int sy=frontView?sx:(sx*228+128)>>8;
    if(sy<256)return;
    int base=horizon+1+((r+128)>>8)-hillShift(r);
    int arm=base-((sy*1907+32768)>>16);  // 7.45 m
    int lower=base-((sy*1421+32768)>>16); // 5.55 m
    int post=x+(side<0?-1:1)*((sx+64)>>7); // 2 m from the assembly centre
    if((post<-20||post>260)&&(x<-64||x>304))return;
    int zx=(393216u+((unsigned)sx>>1))/(unsigned)sx;
    int zy=frontView?zx:(int)((393216u+((unsigned)sy>>1))/(unsigned)sy);
    if(zx<8)zx=8;
    if(zy<8)zy=8;
    int big=zx<64;
    obj[0].d=zx;obj[1].d=0;obj[2].d=0;obj[3].d=zy;
    mastPart37(x,arm,type==30?720:728,zx<240);
    // The doubled 32x8 affine beam only covers +/-32 screen pixels.
    // Duplicate its outer 8x8 face behind it, using the same matrix and
    // source tile, once the end disc extends past that box.
    if(zx<120 && arm>-8 && arm<168){
        int reach=(3072u+((unsigned)zx>>1))/(unsigned)zx;
        mastPart37(x+(type==30?-reach:reach),arm,type==30?720:731,2);
    }
    mastPart37(post,lower,type==30?732:734,zx<192);

    // Each 8x32 pole segment uses its full visible source. The GBA samples
    // relative to the centre of the affine box. Its top and bottom spans
    // can differ by one row. Anchor both ends exactly and overlap in between.
    int span=big?32:16;
    int before=zy<=(4096/span)?(unsigned)span:4096u/(unsigned)zy;
    int after=before+(before*zy<4096 && before<span);
    int width=(255u/(unsigned)zx)+1;
    int bottom=base>160?160:base;
    for(int dx=0;dx<width;dx+=8){
        int col=post-width/2+(dx && dx+8>width?width-8:dx);
        for(int y=bottom;y>0;y-=before+after){
            int anchor=y-after;
            if(arm>0 && anchor-before<=arm)anchor=arm+before;
            mastPart37(col,anchor,724,big);
            if(anchor-before<=arm)break;
        }
    }
}
