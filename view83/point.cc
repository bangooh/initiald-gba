// Same car transform for both cameras. For each visible surface sample,
// invert its camera ray with 1/z and project the 3D point into the 9m map.
// Use the original material only on occluded surfaces or at depth breaks.
#include <cmath>
#include <cstdint>
extern "C" int warp9(uint8_t* frame,float* depth,const uint8_t* tex,const float* depth9,double cx,double eye,double ground,int b){
 const int s=4; const double F=112.8542099,D=4.599998474;
 int n=0;
 for(int j=0;j<80*s;j++)for(int i=0;i<128*s;i++){
   int p=j*128*s+i;
   if(depth[p]<=0)continue;
   double d=1./depth[p],z=9+d-D;
   double x=((i+.5)/s-cx)*d/F;
   double y=eye-((j+.5)/s+1)*d/F;
   int u=std::floor((64+1.75*F*256/221*x/z)*b);
   int v=std::floor((10+1.75*F*(1.68+ground-y)/z)*b);
   if(u<0||u>=128*b||v<0||v>=80*b)continue;
   int t=v*128*b+u;
   if(!tex[t]||std::abs(1./depth9[t]-z)>.012)continue;
   frame[p]=tex[t];n++;
 }
 return n;
}
