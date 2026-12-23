// Import the RGB565 title image from the original adv_newtitle texture bank.
// Run on the host. Typeset the footer at GBA resolution and emit a single Mode 3 frame.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <zlib.h>
using namespace std;
using Bytes = vector<uint8_t>;
using Color = array<double,4>;
static Bytes read_file(const string& path) {
    ifstream f(path,ios::binary);
    if(!f) throw runtime_error("Cannot read " + path);
    return Bytes(istreambuf_iterator<char>(f),istreambuf_iterator<char>());
}
static Bytes unpack(const string& path, unsigned long expected) {
    auto source=read_file(path);
    if(source.size()<32 || string(source.begin(),source.begin()+5)!="NMZIP")
        throw runtime_error("Bad NMZIP header");
    unsigned long size=expected;
    Bytes out(size);
    if(uncompress(out.data(),&size,source.data()+32,source.size()-32)!=Z_OK || size!=expected)
        throw runtime_error("Unexpected payload length");
    return out;
}
static unsigned spread(unsigned a) {
    a=(a | a<<8)&0x00ff00ffu;
    a=(a | a<<4)&0x0f0f0f0fu;
    a=(a | a<<2)&0x33333333u;
    return (a | a<<1)&0x55555555u;
}
static Color texel(const Bytes &b,int x,int y) {
    // Only the baked letters on the logo ribbon are removed. Their original
    // 512x512 bounding box is narrower than the full black ribbon.
    if(x>=194 && x<=309 && y>=175 && y<=186)return {0,0,0,1};
    unsigned addr=(2*spread(x)+spread(y))*2;
    unsigned c=b.at(addr)|(b.at(addr+1)<<8);
    return {(c>>11)/31.,((c>>5)&63)/63.,(c&31)/31.,1.};
}
struct Weight {int p; double w;};
static vector<Weight> sample_axis(double center, double footprint, int low, int high) {
    vector<Weight> taps;
    constexpr double pi=3.14159265358979323846;
    double sum=0;
    for(int i=ceil(center-3*footprint);i<=center+3*footprint;i++){
        double v=pi*(i-center)/footprint;
        double weight=abs(v)<1e-9?1.:sin(v)*sin(v/3)*3/(v*v);
        taps.push_back({clamp(i,low,high),weight});
        sum+=weight;
    }
    for(auto &t:taps)t.w/=sum;
    return taps;
}
static int q5(double c){return int(clamp(c,0.,1.)*31.+.5);}
#include "type74.h"
static void render(const Bytes& data, ofstream& out){
    // Main quad UV v spans -1/16 .. -1. The separate ARGB4444 notice
    // strip is typeset at LCD resolution instead of filtering its glyphs.
    vector<Color> canvas(240*160);
    vector<vector<Weight>> horiz(240);
    for(int x=0;x<240;x++)horiz[x]=sample_axis((x+.5)*(512./240.)-.5,512./240.,0,511);
    for(int y=0;y<160;y++){
        auto vert=sample_axis(479.5-(y+.5)*3.,3.,0,479);
        for(int x=0;x<240;x++){
            auto &dst=canvas[y*240+x];
            for(const auto &a:vert)for(const auto &b:horiz[x]){
                auto pixel=texel(data,b.p,a.p);
                for(int c=0;c<3;c++)dst[c]+=a.w*b.w*pixel[c];
            }
        }
    }
    type74(canvas);
    for(auto p:canvas){
        uint16_t packed=q5(p[0])|(q5(p[1])<<5)|(q5(p[2])<<10);
        out.put(char(packed&255)); out.put(char(packed>>8));
    }
}
int main(int argc,char **argv)try{
    if(argc!=3)throw runtime_error("Usage: pack_title adv_newtitle_directory title.bin");
    string prefix=string(argv[1])+"/adv_newtitle_";
    auto data=unpack(prefix+"tex.bin.nz",557056);
    ofstream out(argv[2],ios::binary);
    render(data,out);
    out.flush();
    if(!out || out.tellp()!=240*160*2)throw runtime_error("Frame output failed");
    return 0;
}catch(const exception &e){fprintf(stderr,"%s\n",e.what());return 1;}
