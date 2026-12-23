#include <algorithm>
#include <cmath>
#include <cstdint>
using namespace std;
using byte8=uint8_t;
// Render the extracted draw list at 4x. Preserve the distinction between
// shaded paint, glass, lamp overlays and baked colors through quantization.
extern "C" void raster(const float *p,const uint32_t *runs,int count,const byte8 *texture,const byte8 *lookup,
                       int W,int H,float *depth,byte8 *out,int S) {
 for(int j=0;j<count;j++,runs+=6){
  int n=runs[0],offset=runs[1],w=runs[2],h=runs[3],kind=runs[4],color=runs[5];
  for(int i=0;i<n;i++,p+=24){
    float u[3],v[3],x[3],y[3],d[3],a[3],b[3],c[3];
    for(int k=0;k<3;k++){
      auto t=p+k*8;
      x[k]=t[0]*S;y[k]=t[1]*S;d[k]=1/t[2];
      u[k]=t[3]*d[k];v[k]=t[4]*d[k];a[k]=t[5];b[k]=t[6];c[k]=t[7];
    }
    float det=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0]);
    if(abs(det)<.005f)continue;
    float inv=1/det;
    int left=max(0,int(floor(min({x[0],x[1],x[2]})))),right=min(W-1,int(ceil(max({x[0],x[1],x[2]}))));
    int top=max(0,int(floor(min({y[0],y[1],y[2]})))),bottom=min(H-1,int(ceil(max({y[0],y[1],y[2]}))));
    for(int row=top;row<=bottom;row++)for(int col=left;col<=right;col++){
      float dx=col+.5f-x[0],dy=row+.5f-y[0];
      float s=(dx*(y[2]-y[0])-dy*(x[2]-x[0]))*inv,t=(dy*(x[1]-x[0])-dx*(y[1]-y[0]))*inv,g=1-s-t;
      if(min({s,t,g})<-.0001f)continue;
      float z=d[0]*g+d[1]*s+d[2]*t;
      int pix=row*W+col;
      if(z+(kind==3?.0007f:0)<depth[pix])continue;
      float nx=a[0]*g+a[1]*s+a[2]*t,ny=b[0]*g+b[1]*s+b[2]*t,nz=c[0]*g+c[1]*s+c[2]*t;
      float k=1/sqrtf(max(.01f,nx*nx+ny*ny+nz*nz));
      nx*=k;ny*=k;nz*=k;
      if(nz>.05f){nx=-nx;ny=-ny;nz=-nz;}
      int r=(color>>16)&255,green=(color>>8)&255,blue=color&255,alpha=255;
      if(w){
        float U=(u[0]*g+u[1]*s+u[2]*t)/z,V=(v[0]*g+v[1]*s+v[2]*t)/z;
        int ix=int((U-floorf(U))*w)%w,iy=int((V-floorf(V))*h)%h;
        auto tex=texture+offset+4*(iy*w+ix);
        r=tex[0];green=tex[1];blue=tex[2];alpha=tex[3];
        if(kind!=2 && alpha<(kind==3?52:108))continue;
      }
      int index;
      float light=ny*.81f-nz*.5f-nx*.27f;
      if(kind==1) {
        index=light>.91f?9:light>.72f?8:light>.51f?10:light>.33f?11:light>.10f?12:light>-.14f?13:light>-.39f?14:15;
        if(light>.91f && ny>.96f)index=8;
      }else if(kind==2) {
        float streak=col*1.f/W+row*.30f/H+nx*.12f;
        index=light>.59f?18:light>.29f?17:16;
        if(streak>.382f && streak<.422f)index+=2;
        if(streak>.444f && streak<.465f)index+=1;
        if(w && alpha>200 && r+blue+green<80)index=1;
      }else if(kind==3) {
        if(r<green*1.1f || r<64) continue;
        index=green>95?39:(r>180 && alpha>108)?29:30;
      }else if(kind==4 && r>70 && r>green*1.4f && r>blue*1.3f) {
        index=green>68&&green>blue*1.7f?27:r>160?29:r>112?30:31;
      }else{
        if(!w){
          float intensity=max(.34f,.54f+.5f*light);
          float spec=max(0.f,(light-.84f)*250);
          r=min(255,int(r*intensity+spec));green=min(255,int(green*intensity+spec));blue=min(255,int(blue*intensity+spec));
        }
        index=lookup[(r>>3)*1024+(green>>3)*32+(blue>>3)];
      }
      depth[pix]=z;out[pix]=index;
    }
  }
 }
}
// The center samples break ties. Coverage near the silhouette votes
// separately so that tiny details don't open holes inside the car.
extern "C" void reduce(const byte8 *src,byte8 *dst,int W,int H,int S){
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   int hist[48]={0},best=0;
   for(int j=0;j<S;j++)for(int i=0;i<S;i++){
     int index=src[((y*S+j)*W+x)*S+i];
     hist[index]+=1+int(j>0&&j<S-1&&i>0&&i<S-1);
     if(index&&hist[index]>hist[best])best=index;
   }
   if(hist[0]>(S*S+(S-2)*(S-2))/2)best=0;
   else if(!best)for(int i=1;i<48;i++)if(hist[i]&&(!best||hist[i]>hist[best]))best=i;
   dst[y*W+x]=best;
 }
}
