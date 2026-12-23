// GDS-0033 menu importer. Each output rectangle is row-major GBA BGR555.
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
#include <zlib.h>

namespace {
using Bytes = std::vector<uint8_t>;
using std::string;
using std::runtime_error;

Bytes read(const string &file) {
    std::ifstream f(file, std::ios::binary);
    if (!f) throw runtime_error("Cannot open " + file);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}

unsigned u16(const Bytes &b, size_t p) {
    return b.at(p) | (unsigned(b.at(p+1))<<8);
}

unsigned u32(const Bytes &b, size_t p) {
    return u16(b,p) | (u16(b,p+2)<<16);
}

struct Bank {
    Bytes table, data;
    Bank(const string &folder, const string &name, unsigned long size,
         unsigned tableCrc, unsigned dataCrc) {
        const string base=folder+"/"+name+"/"+name+"_tex.";
        table=read(base+"tbl");
        const Bytes packed=read(base+"bin.nz");
        if (crc32(0,table.data(),table.size())!=tableCrc || packed.size()<=32 ||
            string(packed.begin(),packed.begin()+5)!="NMZIP" || u32(packed,28)!=size)
            throw runtime_error("Unexpected GDS-0033 texture bank "+name);
        data.resize(size);
        if (uncompress(data.data(),&size,packed.data()+32,packed.size()-32)!=Z_OK ||
            size!=data.size() || crc32(0,data.data(),size)!=dataCrc)
            throw runtime_error("Invalid GDS-0033 texture data "+name);
    }
};

// PowerVR rectangular twiddled textures are sequences of Morton-ordered squares.
unsigned spread(unsigned a) {
    a=(a | a<<8)&0x00ff00ffu;
    a=(a | a<<4)&0x0f0f0f0fu;
    a=(a | a<<2)&0x33333333u;
    return (a | a<<1)&0x55555555u;
}

struct Rgba { double r,g,b,a; };
struct Surface {
    const Bytes &data;
    int w,h,format;
    unsigned offset;
    Surface(const Bank &bank, unsigned id):data(bank.data),w(u16(bank.table,id*16)),
        h(u16(bank.table,id*16+2)),format(bank.table.at(id*16+4)),
        offset(u32(bank.table,id*16+8)) {
        if (!h || w<h || (format!=1 && format!=2) || offset+2*w*h>data.size())
            throw runtime_error("Invalid menu surface");
    }
    Rgba operator()(int x,int y) const {
        // V runs from zero to -1 on the original selection quads.
        unsigned i=(x/h)*h*h + 2*spread(x%h) + spread(h-1-y);
        unsigned c=u16(data,offset+2*i);
        if (format==1) return {(c>>11)/31.,((c>>5)&63)/63.,(c&31)/31.,1.};
        return {((c>>8)&15)/15.,((c>>4)&15)/15.,(c&15)/15.,(c>>12)/15.};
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
    if (argc!=3) throw runtime_error("Usage: menu_art HOSTFS/model output.bin");
    const Bank common(argv[1],"v3sS00common",643072,0xe8f59bf2,0xfbfe133f);
    const Bank maker(argv[1],"v3sS04maker",409600,0x228818d5,0xd4e40f86);
    const Bank course(argv[1],"v3sK00common",3584000,0x443ad3a9,0x820b3894);
    const Bank time(argv[1],"v3sT04time",204800,0x257835f2,0x394f62ec);
    std::ofstream out(argv[2],std::ios::binary);
    if (!out) throw runtime_error("Cannot open output");
    draw(out,{common,9},240,160); // S00 common chunk 46, car lineup
    draw(out,{common,3},240,24);  // S00 common chunk 20, blue strip
    toyota(out,{maker,7});        // S04 maker chunk 6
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
