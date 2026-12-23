// GDS-0033 host-side readers for the texture and polygon subsets used in Tour's HUD.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <zlib.h>

namespace gd {
using Bytes=std::vector<uint8_t>;
using RGBA=std::array<uint8_t,4>;
using std::string;
using std::runtime_error;

inline uint32_t word(const Bytes& b,size_t k) {
    return b.at(k)|(uint32_t(b.at(k+1))<<8)|(uint32_t(b.at(k+2))<<16)|(uint32_t(b.at(k+3))<<24);
}
inline float scalar(const Bytes& b,size_t k) {
    auto bits=word(b,k);
    float v;
    static_assert(sizeof(v)==sizeof(bits));
    std::memcpy(&v,&bits,sizeof(v));
    if(!std::isfinite(v)||std::abs(v)>16)throw runtime_error("Bad polygon coordinate");
    return v;
}
inline Bytes read(const string& path){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0||f.tellg()>32*1024*1024)throw runtime_error("Missing or invalid GD file "+path);
    Bytes b(size_t(f.tellg()));
    f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(b.data()),b.size()))throw runtime_error("Truncated GD file "+path);
    return b;
}
inline Bytes inflateBank(const string& name) {
    auto b=read(name+".bin.nz");
    if(b.size()<=32||std::memcmp(b.data(),"NMZIP",5))throw runtime_error("Bad NMZIP "+name);
    uLongf n=word(b,28);
    if(!n||n>32*1024*1024)throw runtime_error("Invalid decompressed size "+name);
    Bytes data(n);
    if(uncompress(data.data(),&n,b.data()+32,b.size()-32)!=Z_OK||n!=data.size())
        throw runtime_error("Decompression failed for "+name);
    return data;
}

inline unsigned spread(unsigned x){
    unsigned a=0;
    for(unsigned i=0;i<10;++i)a|=((x>>i)&1)<<(2*i);
    return a;
}
struct Image {
    unsigned w,h;
    std::vector<RGBA> pixels;
};
struct Textures {
    Bytes table,data;
    explicit Textures(const string& stem):table(read(stem+"_tex.tbl")),data(inflateBank(stem+"_tex")){}
    Image get(unsigned i,const Bytes& program={},int painting=-1)const{
        size_t entry=size_t(i)*16;
        unsigned wh=word(table,entry),w=wh&65535,h=wh>>16,s=std::min(w,h);
        unsigned fmt=table.at(entry+4);
        size_t base=word(table,entry+8);
        if(!s||w>1024||h>1024||(w&(w-1))||(h&(h-1))||(fmt!=1&&fmt!=2&&fmt!=7))
            throw runtime_error("Unsupported HUD texture");
        size_t palette=0;
        if(fmt==7) {
            if(painting<0||painting>11)throw runtime_error("Invalid loading screen ID");
            constexpr size_t origin=0x0c020000;
            size_t id=word(program,0x0c28b8f8-origin+4*painting);
            auto ptr=word(program,0x0c33b898-origin+4*id);
            if(ptr<origin||ptr-origin+1024>program.size())throw runtime_error("Loading palette out of range");
            palette=ptr-origin;
        }
        Image image{w,h,std::vector<RGBA>(w*h)};
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
            // Twiddled rectangular PVR texture: adjacent square Morton tiles.
            unsigned t=((y/s)*(w/s)+x/s)*s*s+2*spread(x%s)+spread(y%s);
            auto& p=image.pixels[y*w+x];
            if(fmt==7){
                auto c=word(program,palette+4*data.at(base+t));
                p={uint8_t(c>>16),uint8_t(c>>8),uint8_t(c),uint8_t(c>>24)};
            }else{
                unsigned c=data.at(base+2*t)|(data.at(base+2*t+1)<<8);
                if(fmt==2){
                    auto nibble=[](unsigned n){return uint8_t((n&15)*17);};
                    p={nibble(c>>8),nibble(c>>4),nibble(c),nibble(c>>12)};
                }else{
                    auto five=[](unsigned n){return uint8_t(((n&31)<<3)|((n&31)>>2));};
                    auto g=(c>>5)&63;
                    p={five(c>>11),uint8_t((g<<2)|(g>>4)),five(c),255};
                }
            }
        }
        return image;
    }
};
} // namespace gd
