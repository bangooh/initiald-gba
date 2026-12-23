// Build 60 water levels and six splash combinations from GD cupwater geometry.
// R75 uses 25 regular 8x8 cells of the existing HUD tilemap.
#include "../hud/gd.h"
#include <cstdio>
#include <map>
#include <iomanip>
#include <set>

namespace {
using namespace gd;
using Canvas = std::array<RGBA,120*120>;
using Palette = std::array<std::array<int,3>,16>;
using Frame = std::array<unsigned char,40*40>;
using Tile = std::array<uint32_t,8>;

struct Vertex { float x, y, z, u, v; };
using Polygon = std::vector<Vertex>;
struct Face { unsigned texture; Vertex a,b,c; };
using Group = std::vector<Face>;

float edge(Vertex a,Vertex b,float x,float y) {
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

Group readGroup(const Bytes& geo, const Bytes& offsets, unsigned id) {
    auto base=word(offsets,4*id);
    auto end=base+word(geo,base+24);
    if(end>geo.size()||base+96>end)throw runtime_error("Invalid cup mesh size");
    std::array<Group,3> parts;
    unsigned mat=UINT32_MAX, count=0;
    for(size_t pos=base+96;pos<end;) {
        auto tag=(word(geo,pos)>>8)&15;
        if(tag==5) {
            if(word(geo,pos+12)!=0xffffffffu)throw runtime_error("Bad cup material");
            mat=word(geo,pos+36);
            pos+=64;
            continue;
        }
        if(tag!=7||mat>=7||++count>3||word(geo,pos+24)!=10)throw runtime_error("Bad cup vertex format");
        unsigned cull=(word(geo,pos+4)>>27)&3,n=word(geo,pos+28);
        pos+=32;
        if(pos+n*24ull>end)throw runtime_error("Truncated cup vertices");
        Vertex root{}, a{}, b{};
        unsigned run=0;
        for(unsigned i=0; i<n; ++i,pos+=24) {
            auto flags=word(geo,pos);
            Vertex c{scalar(geo,pos+4),scalar(geo,pos+8),scalar(geo,pos+12),
                     scalar(geo,pos+16),scalar(geo,pos+20)};
            if(!run)root=c;
            if(run>=2) {
                bool fan=((flags>>29)&3)==2;
                Vertex left=fan?root:a, right=b;
                if(!fan && run%2)std::swap(left,right);
                float area=edge(left,right,c.x,c.y);
                if(area!=0 && !(cull==2 && area>0) && !(cull==3 && area<0))
                    parts[count-1].push_back({mat,left,right,c});
            }
            a=b;
            b=c;
            run=flags>>31 ? 0 : run+1;
        }
    }
    Group result;
    // Draw the back panel first, then the front wall and rim.
    for(int ix:{2,0,1})result.insert(result.end(),parts[ix].begin(),parts[ix].end());
    if(result.empty())throw runtime_error("Empty cup group");
    return result;
}

Polygon clip(const Polygon& src,float z,bool above) {
    Polygon dst;
    if (src.empty())return dst;
    auto a=src.back();
    auto inside=[=](Vertex v){return above?v.z>=z:v.z<=z;};
    for(auto b:src) {
        if(inside(a)!=inside(b)) {
            float t=(z-a.z)/(b.z-a.z);
            auto interp=[=](float p,float q){return p+(q-p)*t;};
            dst.push_back({interp(a.x,b.x),interp(a.y,b.y),z,interp(a.u,b.u),interp(a.v,b.v)});
        }
        if(inside(b))dst.push_back(b);
        a=b;
    }
    return dst;
}

Vertex project(Vertex v,bool surround) {
    float k=surround?1.f:.533330023f;
    float d=surround?.76800001f-v.z:1.5f-k*(v.z+1.5f);
    float scale=surround?76.8f:150.f;
    float x=320.f+scale*(k*v.x-(surround?2.57249999f:1.190000057f))/d;
    float y=240.f-scale*(k*v.y-(surround?1.7529f:.776499927f))/d;
    v.x=((x-70.f)/100.f)*100.f+70.f;
    v.y=((y-408.f)/100.f)*100.f+408.f;
    return v;
}

void blend(RGBA& dst,const RGBA& src) {
    unsigned a=src[3],b=dst[3],out=a+(b*(255-a)+127)/255;
    if(!a)return;
    for (int k=0;k<3;++k) {
        unsigned color=a*src[k]+(b*(255-a)*dst[k]+127)/255;
        dst[k]=uint8_t(std::min(255u,(color+out/2)/out));
    }
    dst[3]=out;
}

void paint(Canvas& canvas, const Image& tex, Vertex a, Vertex b, Vertex c) {
    float area=edge(a,b,c.x,c.y);
    if(std::abs(area)<1e-7f)return;
    if(area<0) {std::swap(b,c);area=-area;}
    auto low=[](float x){return int(std::floor(x));};
    auto high=[](float x){return int(std::ceil(x));};
    int x0=std::max(2,low(std::min({a.x,b.x,c.x})));
    int x1=std::min(122,high(std::max({a.x,b.x,c.x})));
    int y0=std::max(358,low(std::min({a.y,b.y,c.y})));
    int y1=std::min(478,high(std::max({a.y,b.y,c.y})));
    auto test=[](float d,Vertex a,Vertex b) {
        return d>0||(d==0&&(a.y>b.y||(a.y==b.y&&a.x<b.x)));
    };
    auto wrap=[](float t,unsigned length) {
        return std::min(length-1,unsigned((t-std::floor(t))*length));
    };
    for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x) {
        float X=x+.5f,Y=y+.5f;
        float s=edge(b,c,X,Y),t=edge(c,a,X,Y),u=edge(a,b,X,Y);
        if(!test(s,b,c)||!test(t,c,a)||!test(u,a,b))continue;
        s/=area;t/=area;u/=area;
        auto tx=wrap(s*a.u+t*b.u+u*c.u,tex.w);
        auto ty=wrap(s*a.v+t*b.v+u*c.v,tex.h);
        blend(canvas[(y-358)*120+x-2],tex.pixels[ty*tex.w+tx]);
    }
}

Image surround(const Textures& bank) {
    size_t pos=6*16;
    if(word(bank.table,pos)!=0x00100010||bank.table.at(pos+4)!=0)
        throw runtime_error("Unexpected cup frame format");
    auto base=word(bank.table,pos+8);
    Image tex{16,16,std::vector<RGBA>(256)};
    for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++) {
        size_t j=base+2*(2*spread(x)+spread(y));
        unsigned color=bank.data.at(j)|(bank.data.at(j+1)<<8);
        auto five=[](unsigned k){return uint8_t(((k&31)<<3)|((k&31)>>2));};
        tex.pixels[16*y+x]={five(color>>10),five(color>>5),five(color),uint8_t((color>>15)*255)};
    }
    return tex;
}

unsigned char quantize(const Canvas& canvas,const Palette& pal,int x,int y) {
    int alpha=0;
    std::array<int,3> c{};
    for(int j=0;j<3;j++)for(int i=0;i<3;i++) {
        auto p=canvas[(3*y+j)*120+3*x+i];
        int w=p[3]*(i==1?3:1)*(j==1?2:1);
        alpha+=w;
        for(int k=0;k<3;k++)c[k]+=w*p[k];
    }
    if((alpha+10)/20<80)return 0;
    for(int& value:c)value=(value+alpha/2)/alpha;
    int best=INT32_MAX,index=0;
    for(int i=1;i<16;i++)if(i!=4) {
        int distance=0;
        for(int k=0;k<3;k++)distance+=(c[k]-pal[i][k])*(c[k]-pal[i][k]);
        if(distance<best){best=distance;index=i;}
    }
    return uint8_t(index);
}

struct Packed {
    std::vector<Tile> tiles;
    std::map<Tile,unsigned> ids;
    std::vector<std::array<unsigned,25>> pages;
    void add(const Frame& frame){
        std::array<unsigned,25> page{};
        for(int cell=0;cell<25;cell++){
            Tile t{};
            for(int y=0;y<8;y++)for(int x=0;x<8;x++){
                unsigned i=frame[((cell/5)*8+y)*40+cell%5*8+x];
                t[y]|=std::uint32_t(i)<<(4*x);
            }
            auto [it,added]=ids.emplace(t,unsigned(tiles.size()));
            if(added)tiles.push_back(t);
            page[cell]=it->second;
        }
        pages.push_back(page);
    }
    void save(const string& path)const{
        if(tiles.size()>256||pages.size()!=66)throw runtime_error("Cup page budget");
        std::ofstream h(path);
        h<<"// Generated by cup34/bake.cpp from the supplied Native cupwater artwork.\n"
         <<"static const unsigned cupTiles34["<<tiles.size()<<"][8]={\n";
        for(const auto& tile:tiles){
            h<<"    {";
            for(auto word:tile)h<<"0x"<<std::hex<<std::setw(8)<<std::setfill('0')<<word<<"u,";
            h<<"},\n";
        }
        h<<std::dec<<"};\nstatic const unsigned char cupPages34[66][25]={\n";
        for(const auto& page:pages){
            h<<"    {";
            for(auto id:page)h<<id<<",";
            h<<"},\n";
        }
        h<<"};\n";
        h.close();
        if(!h.good())throw runtime_error("Error writing cup header");
    }
};
}

int main(int argc,char** argv)try {
    if(argc!=4)throw runtime_error("Usage: cup HOSTFS v3Tiles.bin art.h");
    auto source=string(argv[1])+"/model/cupwater/cupwater";
    auto geo=inflateBank(source+"_pol"), table=read(source+"_pol.tbl"), tiles=read(argv[2]);
    Textures bank(source);
    std::vector<Image> textures;
    for(int i=0;i<6;i++)textures.push_back(bank.get(i));
    textures.push_back(surround(bank));
    Palette pal{};
    for(int i=0;i<16;i++) {
        auto c=tiles.at(2*i)+(tiles.at(2*i+1)<<8);
        for(int k=0;k<3;k++)pal[i][k]=(((c>>(5*k))&31)*255+15)/31;
    }
    auto cup=readGroup(geo,table,0);
    float water=readGroup(geo,table,38).front().a.z;
    float splash=readGroup(geo,table,3).front().a.z;
    Packed packed;
    std::set<Frame> seen;
    constexpr unsigned levels[]={54,59,53,5,0,6};
    for(unsigned id=0;id<66;id++) {
        Canvas canvas{};
        auto layer=[&](const Group& group,int band=-1) {
            for(const auto& tri:group) {
                Polygon p{tri.a,tri.b,tri.c};
                if(band==0||band==1)p=clip(p,water,band==1);
                if(band==1||band==2)p=clip(p,splash,band==2);
                for(auto& v:p)v=project(v,tri.texture==6);
                for(size_t j=2;j<p.size();++j)
                    paint(canvas,textures.at(tri.texture),p[0],p[j-1],p[j]);
            }
        };
        layer(readGroup(geo,table,69));
        layer(cup,0);
        layer(readGroup(geo,table,9+(id<60?id:levels[id-60])));
        layer(cup,1);
        if(id>=60)layer(readGroup(geo,table,(id<63?6:3)+id%3));
        layer(cup,2);
        Frame frame{};
        for(int y=0;y<40;y++)for(int x=0;x<40;x++)frame[40*y+x]=quantize(canvas,pal,x,y);
        if(!seen.insert(frame).second)throw runtime_error("Water frame collision");
        packed.add(frame);
    }
    packed.save(argv[3]);
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
