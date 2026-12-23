// Rasterize Tour course-clear cards from the GDS-0033 model/conquer banks.
// The only material combinations in these cards are opaque, translucent
// texture, and the untextured shadow behind each foreground layer.
#include "../hud/gd.h"
#include <cstdio>
#include <utility>

namespace {
using namespace gd;
constexpr int W = 240, H = 160;
constexpr float scale = 100.f / 3, origin = (W - 640.f/3) / 2;
struct Point { float x,y,u,v; };
using Target = std::vector<RGBA>;

float edge(Point a, Point b, float x, float y) {
    return (b.x-a.x)*(y-a.y) - (b.y-a.y)*(x-a.x);
}
bool inside(float d, Point a, Point b) {
    return d>0 || (d==0 && (a.y>b.y || (a.y==b.y && a.x<b.x)));
}
int coordinate(float x, int width) {
    return std::clamp(int((x - std::floor(x)) * width), 0, width-1);
}

void triangle(Target& dst, Point a, Point b, Point c, const Image* texture, unsigned alpha) {
    float area=edge(a,b,c.x,c.y);
    if (std::abs(area) < 1e-7f) return;
    if (area<0) {std::swap(b,c); area=-area;}
    int left=std::max(0,int(std::floor(std::min({a.x,b.x,c.x}))));
    int top=std::max(0,int(std::floor(std::min({a.y,b.y,c.y}))));
    int right=std::min(W,int(std::ceil(std::max({a.x,b.x,c.x}))));
    int bottom=std::min(H,int(std::ceil(std::max({a.y,b.y,c.y}))));
    for (int y=top; y<bottom; ++y) for (int x=left; x<right; ++x) {
        float s=edge(b,c,x+.5f,y+.5f),t=edge(c,a,x+.5f,y+.5f),u=edge(a,b,x+.5f,y+.5f);
        if (!inside(s,b,c)||!inside(t,c,a)||!inside(u,a,b)) continue;
        auto& p=dst[y*W+x];
        RGBA sample{};
        if (texture) {
            s/=area;t/=area;u/=area;
            auto tx=coordinate(s*a.u+t*b.u+u*c.u,texture->w);
            auto ty=coordinate(s*a.v+t*b.v+u*c.v,texture->h);
            sample=texture->pixels[ty*texture->w+tx];
        }
        for (int i=0;i<3;i++) p[i]=(alpha*sample[i]+(255-alpha)*p[i]+127)/255;
    }
}

struct Batch {
    unsigned alpha,texture;
    size_t first;
    unsigned count;
    float depth;
};

std::vector<Batch> parse(const Bytes& geo, size_t pos, size_t end) {
    if (end>geo.size()||pos+96>end||word(geo,pos)!=0x100||word(geo,pos+24)!=end-pos)
        throw runtime_error("Invalid course-clear model");
    pos+=96;
    std::vector<Batch> result;
    unsigned color=0, tex=0;
    bool hasMaterial=false;
    while (pos<end) {
        unsigned op=(word(geo,pos)>>8)&15;
        if (op==5) {
            if (pos+64>end || !(word(geo,pos+8)&1)) throw runtime_error("Bad course-clear material");
            color=word(geo,pos+12);
            tex=word(geo,pos+36);
            hasMaterial=true;
            pos+=64;
            continue;
        }
        if (!hasMaterial||op!=7||pos+32>end||word(geo,pos+24)!=10)
            throw runtime_error("Unsupported course-clear draw");
        unsigned count=word(geo,pos+28);
        if (count<3||pos+32+24ull*count>end) throw runtime_error("Invalid course-clear count");
        unsigned mode=word(geo,pos+8), alpha=color>>24;
        if (tex==0xffffffffU ? ((color&0xffffff)||mode!=0x941804c0)
            : ((color&0xffffff)!=0xffffff || tex>=3 ||
               (alpha==255 ? mode!=0x20082476&&mode!=0x20082464 : mode!=0x941824e4)))
            throw runtime_error("Unsupported course-clear blend");
        pos+=32;
        float depth=0;
        for(unsigned i=0;i<count;i++) depth+=scalar(geo,pos+24*i+12);
        result.push_back({alpha,tex,pos,count,depth/count});
        pos+=24*count;
    }
    std::stable_sort(result.begin(),result.end(),[](Batch a,Batch b){return a.depth<b.depth;});
    if(result.empty())throw runtime_error("No course-clear polygons");
    return result;
}

void draw(Target& image, const Batch& batch, const Bytes& geo, const Image* texture) {
    Point first{}, a{}, b{};
    unsigned n=0;
    for(unsigned i=0;i<batch.count;i++) {
        size_t pos=batch.first+24*i;
        unsigned tag=word(geo,pos);
        Point v{scalar(geo,pos+4)*scale+origin,-scalar(geo,pos+8)*scale,
                scalar(geo,pos+16),scalar(geo,pos+20)};
        if(!n)first=v;
        if(n>=2) {
            const bool fan=((tag>>29)&3)==2;
            if(!fan && (n&1)) triangle(image,b,a,v,texture,batch.alpha);
            else triangle(image,fan?first:a,b,v,texture,batch.alpha);
        }
        a=b;
        b=v;
        n=tag>>31 ? 0 : n+1;
    }
}

void card(const string& name, std::ofstream& out) {
    Bytes geo=inflateBank(name+"_pol"), table=read(name+"_pol.tbl");
    Textures bank(name);
    if(table.size()<9*4 || table.size()%4) throw runtime_error("Missing course-clear layers");
    std::array<Image,3> textures={bank.get(0),bank.get(1),bank.get(2)};
    for(unsigned id=0; id<9; ++id) {
        size_t start=word(table,id*4);
        size_t end=(id+1)*4<table.size()?word(table,id*4+4):geo.size();
        auto batches=parse(geo,start,end);
        if(id==1)out.put(batches.back().texture==2);
        for(int background=0;background<=(id>0);++background) {
            auto channel=uint8_t(background?255:0);
            Target image(W*H,{channel,channel,channel,255});
            for (auto b:batches)
                draw(image,b,geo,b.texture==0xffffffffU?nullptr:&textures.at(b.texture));
            out.write(reinterpret_cast<const char*>(image.data()),W*H*4);
        }
    }
}
}

int main(int argc,char** argv) try {
    if(argc!=3)throw std::runtime_error("Usage: conquer HOSTFS output");
    std::ofstream out(argv[2],std::ios::binary);
    for (int course=0;course<9;course++)
        card(std::string(argv[1])+"/model/conquer/conquer0"+std::to_string(course),out);
    out.close();
    if(!out)throw std::runtime_error("Failed writing course-clear frames");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
