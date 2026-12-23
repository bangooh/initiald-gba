#include <cmath>
#include <algorithm>
using namespace std;
extern "C" void draw(float *p, int n,unsigned char *tex,int w,int h,unsigned char *o,float *z,int W,int H){
 for(int j=0;j<n;j++,p+=15){
  float u[3],v[3],r[3],x[3],y[3];
  if(min({p[2],p[7],p[12]})<.15) continue;
  for(int i=0;i<3;i++){auto a=p+5*i;r[i]=1/a[2];x[i]=W*.5f+W*.53f*a[0]*r[i];y[i]=H*.48f-W*.53f*a[1]*r[i];u[i]=a[3]*r[i];v[i]=a[4]*r[i];}
  float d=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0]);if(abs(d)<.01)continue;
  int l=max(0,int(floor(*min_element(x,x+3)))),b=min(W-1,int(ceil(*max_element(x,x+3))));
  int a=max(0,int(floor(*min_element(y,y+3)))),e=min(H-1,int(ceil(*max_element(y,y+3))));
  for(int row=a;row<=e;row++)for(int col=l;col<=b;col++){
   float xx=col+.5f-x[0],yy=row+.5f-y[0],s=(xx*(y[2]-y[0])-yy*(x[2]-x[0]))/d,t=(yy*(x[1]-x[0])-xx*(y[1]-y[0]))/d,g=1-s-t;
   if(min({s,t,g})<-.00001)continue;
   float depth=r[0]*g+r[1]*s+r[2]*t;int pos=row*W+col;if(depth<=z[pos])continue;
   float U=(u[0]*g+u[1]*s+u[2]*t)/depth,V=(v[0]*g+v[1]*s+v[2]*t)/depth;
   int ix=int((U-floor(U))*w)%w,iy=int((V-floor(V))*h)%h;
   auto c=tex+4*(iy*w+ix);if(c[3]<115)continue;
   z[pos]=depth;
   for(int k=0;k<3;k++)o[3*pos+k]=c[k];
  }
 }
}
