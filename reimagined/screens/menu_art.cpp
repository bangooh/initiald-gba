// PC menu importer. Each output rectangle is row-major GBA BGR555.
// Transparent pixels are marked with bit 15 for the menu blitter.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
#include "native.h"

namespace {
using std::runtime_error;
struct Rgba { double r,g,b,a; };
struct Surface {
    const pc::Image& texture;
    int w,h;
    bool rgba4444;
    Surface(const pc::Textures& bank, unsigned id, bool alpha=false):
        texture(bank.get(id)),w(texture.w),h(texture.h),rgba4444(alpha){}
    Rgba operator()(int x,int y) const {
        auto p=texture.pixels.at((h-1-y)*w+x);
        // Convert the replicated high bits to the exact original normalized
        // channel values before area sampling, including half-way cases.
        if (rgba4444) return {(p[0]>>4)/15.,(p[1]>>4)/15.,(p[2]>>4)/15.,(p[3]>>4)/15.};
        return {(p[0]>>3)/31.,(p[1]>>2)/63.,(p[2]>>3)/31.,1.};
    }
};

// Integrate each destination pixel's exact source footprint. Weight by alpha
// to preserve the red Toyota wordmark even beside transparent black texels.
void draw(std::ofstream &out, const Surface &s, int width, int height,
          int x0=0,int y0=0,int sw=0,int sh=0,bool fit=false) {
    if (!sw) sw=s.w;
    if (!sh) sh=s.h;
    if (sw+x0>s.w || sh+y0>s.h) throw runtime_error("Invalid source rectangle");
    double sx=double(sw)/width, sy=double(sh)/height;
    if (fit) sx=sy=std::max(sx,sy);
    auto q5=[](double f) { return int(std::fma(std::clamp(f,0.,1.),31.,.5)); };
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        // Match the fused operations used by the original arm64 packer.
        double l=std::fma(x-.5*width,sx,x0+.5*sw);
        double t=std::fma(y-.5*height,sy,y0+.5*sh);
        Rgba sum{};
        for (int j=std::max(y0,int(std::floor(t)));j<std::min(y0+sh,int(std::ceil(t+sy)));j++)
            for (int i=std::max(x0,int(std::floor(l)));i<std::min(x0+sw,int(std::ceil(l+sx)));i++) {
                Rgba c=s(i,j);
                double a=c.a*(std::min(l+sx,i+1.)-std::max(l,double(i)))*
                             (std::min(t+sy,j+1.)-std::max(t,double(j)));
                sum.r=std::fma(c.r,a,sum.r); sum.g=std::fma(c.g,a,sum.g); sum.b=std::fma(c.b,a,sum.b); sum.a+=a;
            }
        unsigned pixel=0x8000;
        if (sum.a>=sx*sy*.35)
            pixel=q5(sum.r/sum.a)|(q5(sum.g/sum.a)<<5)|(q5(sum.b/sum.a)<<10);
        out.put(char(pixel&255)); out.put(char(pixel>>8));
    }
}

void toyota(std::ofstream &out,const Surface &logo) {
    int l=logo.w,r=0,t=logo.h,b=0;
    for (int y=0;y<logo.h;y++) for (int x=0;x<logo.w;x++) if (logo(x,y).a>0) {
        l=std::min(l,x); r=std::max(r,x+1); t=std::min(t,y); b=std::max(b,y+1);
    }
    if (r<=l || b<=t) throw runtime_error("Missing Toyota logo");
    draw(out,logo,80,40,l,t,r-l,b-t,true);
}
} // namespace

int main(int argc,char **argv) try {
    if (argc!=3) throw runtime_error("Usage: menu_art menus/v3 output.bin");
    const std::string root=std::string(argv[1])+"/";
    const pc::Textures common(root+"v3sS00common"),maker(root+"v3sS04maker"),
        course(root+"v3sK00common"),time(root+"v3sT04time");
    std::ofstream out(argv[2],std::ios::binary);
    if (!out) throw runtime_error("Cannot open output");
    draw(out,{common,9},240,160); // S00 common chunk 46, car lineup
    draw(out,{common,3},240,24);  // S00 common chunk 20, blue strip
    toyota(out,{maker,7,true});        // S04 maker chunk 6
    draw(out,{course,5},106,56);  // K00 common chunk 22, Akina photo
    draw(out,{time,1},100,50,0,0,128,64);
    draw(out,{time,1},100,50,128,0,128,64);
    out.flush();
    if (!out || out.tellp()!=2*(240*160+240*24+80*40+106*56+2*100*50))
        throw runtime_error("Incomplete menu art output");
    return 0;
} catch(const std::exception &e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
