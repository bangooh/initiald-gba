// Independent 44-sample packets. Seed (s8), step (u8), 44 signed residuals.
// Q4 predictor is completely reset at each packet, including on a loop seek.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cmath>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
using namespace std;
int main(){
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    int16_t x[44]; int last=0;
    while(fread(x,2,44,stdin)==44){
        int seed=clamp(int(round(last/16.)),-127,127),peak=1;
        for(int i=0;i<44;i++){
            int s=i?x[i-1]:seed*16;
            peak=max(peak,abs(x[i]-s+(s>>3)));
        }
        int best=0x7fffffff,scale=1;
        for(int k:{19,22,24,26,28,30,32,34,36,39}){
            int step=clamp((peak*k+128)/256,1,255),pred=seed*16,cost=0;
            for(int i=0;i<44;i++){
                pred-=pred>>3;
                int d=x[i]-pred;
                pred+=step*clamp((d+(d<0?-step/2:step/2))/step,-8,7);
                int e=x[i]-pred;
                cost+=e*e;
            }
            if(cost<best){best=cost;scale=step;}
        }
        putchar(seed&255);putchar(scale);
        int pred=seed*16,b=0;
        for(int i=0;i<44;i++){
            pred-=pred>>3;
            int d=x[i]-pred;
            int q=clamp((d+(d<0?-scale/2:scale/2))/scale,-8,7);
            pred+=q*scale;
            if(i&1)putchar(b|((q&15)<<4));
            else b=q&15;
        }
        last=x[43];
    }
    return ferror(stdin)||ferror(stdout);
}
