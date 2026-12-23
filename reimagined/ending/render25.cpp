// The native fallback background is black. Draw each moving layer exactly
// once at the original virtual resolution and retain the full vertical strip.
#include "original_ending.h"
#include "texture_skins.h"
#include "unity_ui_capture.h"
#include <iostream>
#include <fstream>
#include <cmath>
namespace idas3 {
void applyTextureSkin(const std::filesystem::path&,std::span<NativeImage>){}
void unityUiForgetTexture(const NativeImage&){}
bool unityUiTriangle(const std::uint32_t*,int,int,const NativeImage&,UnityUiVertex,UnityUiVertex,UnityUiVertex,float,std::uint32_t,bool,std::uint32_t,bool){return false;}
bool unityUiCopyImage(const std::uint32_t*,int,int,const NativeImage&,float,float,float,float,float){return false;}
}
int main(int argc,char **argv){
    if(argc!=2)return 1;
    using namespace idas3;
    auto root=std::filesystem::path(argv[1]),dir=root/"data/original_assets/ending";
    auto model=NativeModel::load(dir/"ending.idasmesh");
    auto bank=NativeTextureBank::load(dir/"textures/textures.idastex");
    if(model.chunks.size()!=6||bank.sourceSize()!=17)return 2;
    for(unsigned chunk:{3,4}){
        // Zero pad 2/2 pixels at bottom/top for the exact 3:1 reduction.
        int h=chunk==3?4674:2304;
        SpritePlacement p;
        p.invertY=true;p.authoredHeight=0;p.scale=100.f;
        p.offsetY=chunk==3?-480.f:2304.f;
        std::vector<std::uint32_t> rgb(640*h,0xff000000u);
        compositeOriginalMenuChunk(rgb,640,h,bank,model.chunks.at(chunk),p);
        std::ofstream out(root/(chunk==3?"staff.bgra":"photos.bgra"),std::ios::binary);
        out.write((const char*)rgb.data(),rgb.size()*4);
    }
    std::ofstream out(root/"timeline.txt");
    idas3::original::OriginalEndingTimeline line;
    for(int i=0;!line.finished;++i){
        line.step();
        out<<i<<' '<<std::lround(line.creditsY*100.f/3.f)<<' '<<std::lround(-line.photosY*100.f/3.f)
           <<' '<<int(line.alpha*8)<<' '<<line.finalCard<<' '<<line.finished<<'\n';
    }
}
