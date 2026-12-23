// PC HUD to Tour time-attack panels and signals.
#include "native.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
using RGBA=array<unsigned char,4>;
struct Surface : pc::Image {
    Surface(const string& root,const string& name,unsigned index,unsigned width,unsigned height):
        pc::Image(pc::Textures(root+"/"+name).get(index)){
        if(w!=width||h!=height)throw runtime_error("Wrong texture dimensions in "+name);
    }
    // Source quads wrap V downward from zero. Sample in screen order.
    RGBA at(int x,int y)const{return pixels.at((h-1-y)*w+x);}
};
static void emit(ostream& o,int r,int g,int b){
    int c=(r*31+127)/255|((g*31+127)/255)<<5|((b*31+127)/255)<<10;
    o.put(char(c&255));o.put(char(c>>8));
}
static void panel(ofstream& out,const Surface& s,int w,int h){
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int r=0,g=0,b=0,n=0;
        for(unsigned j=y*s.h/h;j<(y+1)*s.h/h;j++)
            for(unsigned i=x*s.w/w;i<(x+1)*s.w/w;i++){
                auto p=s.at(i,j);
                r+=p[0];g+=p[1];b+=p[2];n++;
            }
        emit(out,r/n,g/n,b/n);
    }
}
// The GBA countdown reserves palette entries 4 through 15.
static constexpr int ink[][3]={{6,5,11},{255,255,255},{72,12,10},{133,21,7},
    {185,23,0},{225,41,0},{255,64,0},{255,97,0},{255,135,0},{255,166,0},
    {255,200,54},{255,228,158}};
static int nearest(int r,int g,int b){
    int id=0,d=1000000;
    for(int i=0;i<12;++i){
        int x=ink[i][0]-r,y=ink[i][1]-g,z=ink[i][2]-b,v=x*x+y*y+z*z;
        if(v<d){d=v;id=i;}
    }
    return id+4;
}
static void signal(ofstream& out,const Surface& s,int x0,int y0,int sw,int tw,int th,int w,int h){
    // 64 reserved 4bpp tiles per signal. Visible rectangle is centered in the tilemap.
    array<unsigned char,2048> tiles{};
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int a=0,r=0,g=0,b=0,white=0;
        for(int j=0;j<5;j++)for(int i=0;i<5;i++){
            auto p=s.at(x0+(x*10+2*i+1)*sw/(10*w),y0+(y*10+2*j+1)*64/(10*h));
            a+=p[3];r+=p[0]*p[3];g+=p[1]*p[3];b+=p[2]*p[3];
            white+=p[2]>210&&p[3]>128;
        }
        if(a<25*68)continue;
        int c=white>=6?5:nearest(r/a,g/a,b/a);
        int u=(tw*8-w)/2+x,v=(th*8-h)/2+y;
        auto k=((v/8)*tw+u/8)*32+(v%8)*4+(u%8)/2;
        tiles.at(k)|=c<<((u&1)*4);
    }
    out.write(reinterpret_cast<const char*>(tiles.data()),tiles.size());
}
int main(int argc,char**argv)try{
    if(argc==4 && string(argv[3])=="timeout"){
        Surface timeout(argv[1],"hud/game2d",49,512,64);
        ofstream out(argv[2],ios::binary);
        signal(out,timeout,0,0,506,16,4,128,17);
        return out?0:1;
    }
    if(argc!=3)throw runtime_error("Usage: pack_ta ASSETS target.bin");
    string root=argv[1];
    Surface digits(root,"hud/game2d",37,256,128),finish(root,"hud/game2d",47,512,64);
    ofstream out(argv[2],ios::binary);
    for(const auto& c:ink)emit(out,c[0],c[1],c[2]);
    // Source game2d chunks 2,1,0. Sample their scale response at eight ages.
    const int start[]={155,52,0},span[]={101,101,50};
    for(int k=0;k<3;k++)for(int j=0;j<8;j++){
        double scale=j?2.-(60./61.)*pow(59./61.,8*j-1):1.;
        int h=int(18.*scale+.5);
        signal(out,digits,start[k],0,span[k],10,6,(h*span[k]+32)/64,h);
    }
    signal(out,digits,0,64,228,12,4,94,27);
    signal(out,finish,0,0,392,14,4,112,19);
    panel(out,Surface(root,"time_attack/lecture",2,512,64),240,24);
    panel(out,Surface(root,"results/v3sT13rankin",17,512,64),240,24);
    if(!out.flush()||out.tellp()!=24+26*2048+2*240*24*2)throw runtime_error("Wrong TA bank size");
    return 0;
}catch(const exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
