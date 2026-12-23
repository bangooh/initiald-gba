// Offline painter for the small 2-D subset of the GD game2d bank used by Tour.
#pragma once
#include "gd.h"
#include <map>

namespace gd {
using Pixels=std::vector<uint32_t>;
class HUD {
    struct Point {float x,y,u,v;};
    Textures textures;
    Bytes offsets,geometry;
    mutable std::map<unsigned,Image> cache;

    static float edge(const Point& p,const Point& q,float x,float y) {
        return (q.x-p.x)*(y-p.y)-(q.y-p.y)*(x-p.x);
    }
    static bool inside(float d,const Point& a,const Point& b){
        return d>0||(d==0&&(a.y>b.y||(a.y==b.y&&a.x<b.x)));
    }
    static unsigned wrap(float x,unsigned extent) {
        return unsigned((x-std::floor(x))*extent)&(extent-1);
    }
    static void fill(Pixels& dst, const Image& img,unsigned alpha,Point a,Point b,Point c){
        float area=edge(a,b,c.x,c.y);
        if(std::abs(area)<1e-7f)return;
        if(area<0){std::swap(b,c);area=-area;}
        int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x}))));
        int x1=std::min(640,int(std::ceil(std::max({a.x,b.x,c.x}))));
        int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y}))));
        int y1=std::min(480,int(std::ceil(std::max({a.y,b.y,c.y}))));
        for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
            const float X=x+.5f,Y=y+.5f;
            float s=edge(b,c,X,Y),t=edge(c,a,X,Y),u=edge(a,b,X,Y);
            if(!inside(s,b,c)||!inside(t,c,a)||!inside(u,a,b))continue;
            s/=area;t/=area;u/=area;
            unsigned tx=wrap(s*a.u+t*b.u+u*c.u,img.w);
            unsigned ty=wrap(s*a.v+t*b.v+u*c.v,img.h);
            auto p=img.pixels[tx+ty*img.w];
            p[3]=(p[3]*alpha+127)/255;
            auto& target=dst[y*640+x];
            auto mix=[&](int k,int bit){
                unsigned back=(target>>bit)&255;
                return ((p[k]*p[3]+(255-p[3])*back+127)/255)<<bit;
            };
            target=mix(3,24)|mix(0,16)|mix(1,8)|mix(2,0);
        }
    }
    void draw(Pixels& dst,unsigned id,float dx,float dy,float co=1,float si=0)const{
        size_t end=word(offsets,4*(id+1)),pos=word(offsets,4*id)+96;
        if(end>geometry.size()||pos>=end)throw runtime_error("Bad HUD polygon offsets");
        std::vector<size_t> batches;
        while(pos<end){
            unsigned n=word(geometry,pos+92);
            if(word(geometry,pos+88)!=10||n<3||pos+96+24ull*n>end)
                throw runtime_error("Unexpected HUD polygon format");
            batches.push_back(pos);
            pos+=96+24*n;
        }
        // The hub, needle and shadow overlap. Resolve their original depths.
        if(id==191)std::stable_sort(batches.begin(),batches.end(),[&](size_t a,size_t b){
            return scalar(geometry,a+108)<scalar(geometry,b+108);
        });
        for(size_t pos:batches){
            unsigned texture=word(geometry,pos+36), alpha=word(geometry,pos+12)>>24;
            unsigned n=word(geometry,pos+92);
            if(!cache.count(texture))cache.emplace(texture,textures.get(texture));
            const auto& img=cache.at(texture);
            pos+=96;
            Point pts[3]{};
            unsigned count=0;
            for(unsigned j=0;j<n;j++,pos+=24){
                auto flags=word(geometry,pos);
                auto x=scalar(geometry,pos+4),y=scalar(geometry,pos+8);
                Point p{100*(dx+(co*x-si*y)),-100*(dy+(si*x+co*y)),
                        scalar(geometry,pos+16),scalar(geometry,pos+20)};
                if(count==0)pts[0]=p;
                if(count>=2){
                    bool fan=((flags>>29)&3)==2;
                    auto first=fan?pts[0]:pts[1];
                    if(!fan&&(count&1))fill(dst,img,alpha,pts[2],first,p);
                    else fill(dst,img,alpha,first,pts[2],p);
                }
                pts[1]=pts[2];pts[2]=p;
                count=(flags>>31)?0:count+1;
            }
        }
    }
public:
    explicit HUD(const string& stem):textures(stem),offsets(read(stem+"_pol.tbl")),
        geometry(inflateBank(stem+"_pol")){}
    // Paint an authored screen layer without the meter's placement transform.
    void drawLayer(Pixels& dst, unsigned id) const {
        if (dst.size() != 640 * 480 || size_t(id) + 1 >= offsets.size() / 4)
            throw runtime_error("Invalid full-screen layer");
        draw(dst, id, 0, 0);
    }
    void seconds(Pixels& dst,int sec)const{
        if(sec>=10)draw(dst,113+sec/10,.32f,-.32f);
        draw(dst,(sec<=5?124:113)+sec%10,sec>=10?.32f+.46f:.55f,-.32f);
    }
    void extension(Pixels& dst)const{draw(dst,4,0,0);}
    void meter(Pixels& dst,unsigned type,int step,float maximum)const{
        draw(dst,187+type,5.52f,-3.91f);
        constexpr double tau=6.2831853071795864769;
        float angle=-float(tau*.7)*(step*(maximum/128.f))/maximum;
        int phase=int(angle*float(65536./tau));
        double p=phase*tau/65536;
        draw(dst,191,5.68f-.16f,-4.07f+.16f,float(std::cos(p)),float(std::sin(p)));
    }
};
}
