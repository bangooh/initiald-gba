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
#include "native.h"
using namespace std;
using Color = array<double,4>;
static Color texel(const pc::Image& image,int x,int y) {
    // Mask the original lettering before typesetting the LCD version.
    if(x>=194 && x<=309 && y>=175 && y<=186)return {0,0,0,1};
    auto p=image.pixels.at(y*image.w+x);
    unsigned c=((p[0]>>3)<<11)|((p[1]>>2)<<5)|(p[2]>>3);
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
#include "../../graphics/type74.h"
static void render(const pc::Image& data, ofstream& out){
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
    pc::Textures bank(argv[1]);
    const auto& data=bank.get(0);
    if(data.w!=512||data.h!=512)throw runtime_error("Wrong title dimensions");
    ofstream out(argv[2],ios::binary);
    render(data,out);
    out.flush();
    if(!out || out.tellp()!=240*160*2)throw runtime_error("Frame output failed");
    return 0;
}catch(const exception &e){fprintf(stderr,"%s\n",e.what());return 1;}
