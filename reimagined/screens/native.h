// Read the model and RGBA records described by Native/src/native_assets.cpp.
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

namespace pc {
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
    if(!f||f.tellg()<=0||f.tellg()>32*1024*1024)throw runtime_error("Missing or invalid file "+path);
    Bytes b(size_t(f.tellg()));
    f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(b.data()),b.size()))throw runtime_error("Truncated file "+path);
    return b;
}

inline unsigned header(const Bytes& b, const char* magic) {
    if(b.size()<16||std::memcmp(b.data(),magic,8)||word(b,8)!=1||word(b,12)>4096)
        throw runtime_error("Unexpected PC asset format");
    return word(b,12);
}

struct Image {
    unsigned w,h;
    std::vector<RGBA> pixels;
};
struct Textures {
    std::vector<Image> images;
    explicit Textures(const string& folder){
        auto b=read(folder+"/textures/textures.idastex");
        auto n=header(b,"IDAS3T1");
        images.resize(n);
        size_t pos=16;
        for(unsigned i=0;i<n;++i) {
            unsigned id=word(b,pos),w=word(b,pos+4),h=word(b,pos+8),len=word(b,pos+12);
            pos+=16;
            if(id>=n||!images[id].pixels.empty()||!w||!h||w>2048||h>2048||len!=w*h*4||pos+len>b.size())
                throw runtime_error("Invalid texture record in "+folder);
            Image& t=images[id];
            t.w=w;t.h=h;t.pixels.resize(w*h);
            std::memcpy(t.pixels.data(),b.data()+pos,len);
            pos+=len;
        }
        if(pos!=b.size())throw runtime_error("Trailing texture data in "+folder);
    }
    const Image& get(unsigned id)const {return images.at(id);}
};

// Only the textured 24-byte vertex format is used by these HUD layers.
// Keep offsets into the native raw vertex block, which preserves fan and
// strip flags and source UVs. Other layers need no vertex decoding.
struct Batch {
    unsigned texture, alpha, format, count, cull;
    size_t first;
};
struct Mesh {
    Bytes data;
    std::vector<std::vector<Batch>> chunks;
    explicit Mesh(const string& file):data(read(file)){
        auto n=header(data,"IDAS3M1");
        chunks.resize(n);
        size_t pos=16;
        for(unsigned i=0;i<n;++i){
            unsigned count=word(data,pos+12);
            if(word(data,pos)!=i||count>32768)throw runtime_error("Bad mesh chunk");
            pos+=112;
            for(unsigned j=0;j<count;++j){
                unsigned nv=word(data,pos+4),ni=word(data,pos+8),raw=word(data,pos+12);
                size_t start=pos+112+44ull*nv+4ull*ni;
                unsigned format=word(data,pos+40);
                if(start+raw>data.size()||nv!=word(data,pos+44)||(format==10 && raw!=nv*24ull))
                    throw runtime_error("Invalid native mesh batch");
                chunks[i].push_back({word(data,pos+84),word(data,pos+60)>>24,format,nv,
                                     (word(data,pos+20)>>27)&3,start});
                pos=start+raw;
            }
        }
        if(pos!=data.size())throw runtime_error("Trailing mesh data in "+file);
    }
};
}
