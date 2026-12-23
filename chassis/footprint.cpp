// GBA OBJ generator. Units below are millimetres, +s is forward. The
// supplied design notes specify the envelope, not the corner coordinates.
// Rotate the source axes for a 64x32, 8bpp OBJ. Palette zero is transparent.
#include <cstdio>
#include <cstdlib>
#include <algorithm>
static int pixel(int x,int y,int slope){
    // Over an affine screen interval, inverse depth varies linearly.
    // Width follows that depth. Recover longitudinal texture position
    // with its inverse so that the far end is shorter as well as narrower.
    int row=x*2+1, z=(10-slope)*128+slope*row;
    const int s=2430-4860*row*10/z;
    const int u=std::abs((2*y-31)*35*1280/z);
    const int edge=std::min(2010-std::abs(s),810-u-
       std::max(0,s-1580)*9/20-std::max(0,-s-1760)/3);
    if(edge<0){
        int d=std::min(2430-std::abs(s),1120-u-std::max(0,std::abs(s)-1650)/3);
        if(d<30)return 0;
        return d<140?48:d<215?64:80;
    }
    if(edge<64)return 208;
    return 96+16*((2010-s)*7/4021);
}
int main(){
    for(int slope=0;slope<=7;slope++){
      std::puts("{");
      for(int by=0;by<4;by++)for(int bx=0;bx<8;bx++){
        for(int i=0;i<64;i++)std::printf("%d,",pixel(8*bx+(i&7),8*by+(i>>3),slope));
        std::puts("");
      }
      std::puts("},");
    }
}
