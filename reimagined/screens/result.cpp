// Host-only. Draw the supplied menu layers with Native's original rasterizer.
#include "native_assets.h"
#include "original_time_attack_visit.h"
#include "original_net_password.h"
#include "original_matrix.h"
#include "texture_skins.h"
#include "unity_ui_capture.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <iostream>
#include <bit>
namespace idas3 {
void applyTextureSkin(const std::filesystem::path&,std::span<NativeImage>){}
void unityUiForgetTexture(const NativeImage&){}
bool unityUiTriangle(const std::uint32_t*,int,int,const NativeImage&,UnityUiVertex,UnityUiVertex,UnityUiVertex,float,std::uint32_t,bool,std::uint32_t,bool){return false;}
bool unityUiCopyImage(const std::uint32_t*,int,int,const NativeImage&,float,float,float,float,float){return false;}
}
using namespace idas3;
using namespace idas3::original;
using pixels=std::vector<unsigned>;
struct Bank {NativeModel model; NativeTextureBank textures;};
Bank load(std::string dir,std::string name){
    std::filesystem::path p=std::filesystem::path(dir)/name;
    return {NativeModel::load(p/(name+".idasmesh")),NativeTextureBank::load(p/"textures/textures.idastex")};
}
constexpr int W=240,H=160;
constexpr float fit=1.f/3,left=(W-640*fit)*.5f;
static SpritePlacement placement(float x=0,float y=0){
    SpritePlacement p;p.scale=100*fit;p.invertY=true;p.authoredHeight=0;p.offsetX=left+x*fit;p.offsetY=y*fit;
    p.defaultOriginalUiColors=true;return p;
}
static void send(const pixels& image){
    if(fwrite(image.data(),4,W*H,stdout)!=W*H)throw std::runtime_error("output");
}
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc>1&&std::string(argv[1])=="pulse"){
        for(unsigned tick=0;tick<=2499;tick++)
            putchar(originalNetPasswordHighlight(tick).color&255);
        return 0;
    }
    if(argc>1){
        const auto select=load("name_entry","select");
        pixels back(W*H);
        if(fread(back.data(),4,W*H,stdin)!=W*H)return 2;
        for(int i=0;i<=30;i++){
            pixels frame=back;
            for(const auto &d:originalTimeAttackCountdownDraws(i*80)){
                auto p=placement(d.x,d.y);p.defaultOriginalUiColors=false;
                compositeOriginalMenuChunk(frame,W,H,select.textures,select.model.chunks.at(d.chunk),p);
            }
            send(frame);
        }
        return 0;
    }
    const auto common=load("menus/v3","v3sS00common");
    const auto title=load("results","v3sT14password");
    const auto panel=load("saved_data","password");
    std::filesystem::path sp="saved_data/password_sprite";
    const auto sprites=NativeSpriteBank::load(sp/"original_rip.tbl",sp/"original_rip.bin");
    const auto plaque=NativeTextureBank::load(sp/"textures/textures.idastex");
    struct Layer{NativeModelChunk chunk;const NativeTextureBank* textures;float depth;};std::vector<Layer> layers;
    const auto add=[&](const Bank& bank,unsigned index){for(const auto& batch:bank.model.chunks.at(index).batches){float z=0;for(const auto& v:batch.vertices)z+=v.position.z;
        NativeModelChunk item;item.batches.push_back(batch);layers.push_back({std::move(item),&bank.textures,batch.vertices.empty()?0:z/batch.vertices.size()});}};
    add(common,20);add(title,0);add(title,1);add(panel,0);
    std::stable_sort(layers.begin(),layers.end(),[](const auto& a,const auto& b){return a.depth<b.depth;});
    pixels base(W*H,0xff000000);
    for(const auto& layer:layers)compositeOriginalMenuChunk(base,W,H,*layer.textures,layer.chunk,placement());
    send(base);
    SpritePlacement loc;loc.scale=fit;loc.offsetX=left;
    for(unsigned i=0;i<2;++i){
        const auto& item=sprites.sprites.at(i);
        compositeOriginalSprite(base,W,H,plaque.at(item.texture),item,loc);
    }
    send(base);
    for(unsigned s=0;s<156;s++){
        pixels layer=base;
        float x=25;
        for(unsigned i=0;i<14;++i){
            if(i==3||i==7||i==11)x+=20;
            auto item=panel.model.chunks.at(3);auto glyph=originalNetPasswordGlyph(s<12?s:(i&1)?(s%12):((s/12+i/2-1)%12));
            for(auto& batch:item.batches)for(auto& v:batch.vertices){
                const auto col=int(v.u),row=int(-v.v);v.u=float(glyph%8+col)/8;v.v=1.f-float(glyph/8+row)/8;
            }
            compositeOriginalMenuChunk(layer,W,H,panel.textures,item,placement(x));x+=25;
        }
        send(layer);
    }
    for(unsigned i=0;i<90;i++){
        pixels layer=base;
        auto high=originalNetPasswordHighlight(i);
        auto glow=title.model.chunks.at(2);
        auto matrix=originalIdentityMatrix();
        scaleOriginalMatrix(matrix,{high.scaleX,1.f,1.f});
        constexpr float x=std::bit_cast<float>(0xc04ccccdu),y=std::bit_cast<float>(0x4019999au);
        translateOriginalMatrix(matrix,{x,y,std::bit_cast<float>(0xbe197f63u)});
        for(auto& batch:glow.batches){
            batch.material[3]=batch.material[5]=high.color;
            batch.ich[2]|=0x001000c0u;
            for(auto& v:batch.vertices){
                const auto p=transformOriginalPoint(matrix,{v.position.x,v.position.y,v.position.z});
                v.position={p[0]-x,p[1]-y,p[2]};
            }
        }
        compositeOriginalMenuChunk(layer,W,H,title.textures,glow,placement());
        send(layer);
    }
}
