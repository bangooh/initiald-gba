// Render loading screens using GD geometry, textures and program palettes.
#include "gd.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;

namespace {
using Bytes = vector<uint8_t>;
using Pixel = array<double,4>;
constexpr int width=240, height=160;
// Time Attack maps its random index 0..10 to these IDs. The common mesh
// is indexed by the original ID, not by the packed frame number.
constexpr array<int,11> artwork={0,1,2,3,4,5,6,7,8,10,11};

using gd::word;
using gd::scalar;
struct Quad {int x,y,w,h,sourceHeight;};
struct Bank {
    int side;
    gd::Image texture;
    Bytes mesh,table;
    Bank(const string& name,int size,int count,const Bytes& program,int id):side(size),
        texture(gd::Textures(name).get(0,program,id)),
        mesh(gd::inflateBank(name+"_pol")),table(gd::read(name+"_pol.tbl")){
        if(texture.w!=unsigned(size)||texture.h!=unsigned(size)||table.size()!=4u*count)
            throw runtime_error("Unexpected loading bank: "+name);
    }
    Quad quad(int index) const {
        const size_t base=word(table,index*4),first=base+192;
        const bool logo=side==256;
        if(word(mesh,base+132)!=0||word(mesh,base+184)!=10||word(mesh,base+188)!=4||
           word(mesh,base+168)!=(logo?0x9400246du:0x20082476u))
            throw runtime_error("Unexpected loading mesh batch");
        Quad q{int(lround(100*scalar(mesh,first+4))),int(lround(-100*scalar(mesh,first+8))),
               logo?256:640,logo?128:512,logo?128:512};
        for(int j=0;j<4;++j) {
            size_t v=first+j*24;
            int col=j&1,row=j>>1;
            if(abs(100*scalar(mesh,v+4)-(q.x+col*q.w))>.01 ||
               abs(-100*scalar(mesh,v+8)-(q.y+row*q.h))>.01 ||
               scalar(mesh,v+16)!=col || -scalar(mesh,v+20)*side!=row*q.sourceHeight)
                throw runtime_error("Unexpected loading quad geometry or UV");
        }
        if(q.x<0 || q.y<0 || q.x+q.w>640 || q.y+q.h>(logo?480:512))
            throw runtime_error("Loading quad outside the authored canvas");
        return q;
    }
    Pixel texel(int x,int y) const {
        // Negative V wraps from the bottom of the RGBA image. Filter the
        // premultiplied logo to avoid halos around partially opaque edges.
        const auto& p=texture.pixels[(side-1-y)*side+x];
        double alpha=p[3]/255.;
        return {p[0]*alpha,p[1]*alpha,p[2]*alpha,alpha};
    }
};

struct Tap {int i;double weight;};
using Kernel=vector<Tap>;
vector<Kernel> axis(int pixels,int extent,int origin,int length,int samples) {
    vector<Kernel> result(pixels);
    const double scale=double(samples)/length, footprint=extent*scale/pixels;
    const int last=int(lround(min(length,extent-origin)*scale))-1;
    constexpr double pi=3.14159265358979323846;
    for(int x=0;x<pixels;x++) {
        const double u=((x+.5)*extent/pixels-origin)*scale;
        if(u<0 || u>=samples)continue;
        double sum=0, center=u-.5;
        for(int i=int(ceil(center-3*footprint));i<=center+3*footprint;++i) {
            double z=(i-center)*pi/footprint;
            double w=abs(z)<1e-9?1.:3*sin(z)*sin(z/3)/(z*z);
            result[x].push_back({clamp(i,0,last),w});
            sum+=w;
        }
        for(auto &tap:result[x])tap.weight/=sum;
    }
    return result;
}
void paint(vector<Pixel> &canvas,const Bank &bank,int index) {
    Quad q=bank.quad(index);
    // Keep the original 640x480 viewport, clipping the last 32 background
    // rows. Fit both axes independently as in the full-screen title.
    auto xs=axis(width,640,q.x,q.w,bank.side);
    auto ys=axis(height,480,q.y,q.h,q.sourceHeight);
    for(int y=0;y<height;y++)for(int x=0;x<width;x++) {
        if(xs[x].empty() || ys[y].empty())continue;
        Pixel src{};
        for(auto ty:ys[y])for(auto tx:xs[x]) {
            Pixel p=bank.texel(tx.i,ty.i);
            for(int c=0;c<4;c++)src[c]+=tx.weight*ty.weight*p[c];
        }
        Pixel &dst=canvas[y*width+x];
        for(int c=0;c<3;c++)dst[c]=src[c]+dst[c]*(1.-clamp(src[3],0.,1.));
    }
}
int q5(double c){return int(clamp(c,0.,255.)*(31./255.)+.5);}
}

int main(int argc,char **argv)try {
    if(argc!=4)throw runtime_error("Usage: pack_loading HOSTFS output.bin program.bin");
    auto program=gd::read(argv[3]);
    string base=string(argv[1])+"/model/loading/";
    Bank common(base+"loadcmn",256,13,program,-1);
    Bytes frames;
    frames.reserve(artwork.size()*width*height*2);
    for(int id:artwork) {
        string name=string(id<10?"load0":"load")+to_string(id);
        Bank painting(base+name,512,1,program,id);
        vector<Pixel> canvas(width*height);
        paint(canvas,painting,0);
        paint(canvas,common,id);
        for(const auto &p:canvas) {
            int color=q5(p[0]) | (q5(p[1])<<5) | (q5(p[2])<<10);
            frames.push_back(uint8_t(color));
            frames.push_back(uint8_t(color>>8));
        }
    }
    ofstream out(argv[2],ios::binary);
    out.write(reinterpret_cast<const char*>(frames.data()),frames.size());
    out.close();
    if(!out)throw runtime_error("Cannot write loading frames");
    return 0;
}catch(const exception &e){fprintf(stderr,"%s\n",e.what());return 1;}
