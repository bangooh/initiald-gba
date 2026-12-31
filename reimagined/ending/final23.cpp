// Let the provided native software rasterizer draw the original three layers.
// Disable optional Unity capture and user skins in this conversion tool.
#include "original_ending.h"
#include "texture_skins.h"
#include "unity_ui_capture.h"
#include <iostream>
#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif
namespace idas3 {
void applyTextureSkin(const std::filesystem::path&,std::span<NativeImage>){}
void unityUiForgetTexture(const NativeImage&){}
bool unityUiTriangle(const std::uint32_t*,int,int,const NativeImage&,UnityUiVertex,UnityUiVertex,UnityUiVertex,float,std::uint32_t,bool,std::uint32_t,bool){return false;}
bool unityUiCopyImage(const std::uint32_t*,int,int,const NativeImage&,float,float,float,float,float){return false;}
}
int main(int argc,char**argv){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=2)return 1;
    using namespace idas3;
    idas3::original::OriginalEnding ending;
    ending.begin(argv[1]);
    ending.timeline.finalCard=true;
    std::vector<std::uint32_t> frame(640*480,0xff000000u);
    ending.paint(frame,640,480);
    // Keep the title lettering, but also return the clean background under the byline.
    const auto dir=std::filesystem::path(argv[1])/"data/original_assets/ending";
    auto model=NativeModel::load(dir/"ending.idasmesh");
    auto bank=NativeTextureBank::load(dir/"textures/textures.idastex");
    SpritePlacement placement;
    placement.invertY=true;placement.authoredHeight=0;placement.scale=100.f;
    std::vector<std::uint32_t> clean(640*480,0xff000000u);
    compositeOriginalMenuChunk(clean,640,480,bank,model.chunks.at(0),placement);
    for(auto* layer:{&frame,&clean})for(auto p:*layer){
        std::cout.put(char(p>>16));
        std::cout.put(char(p>>8));
        std::cout.put(char(p));
    }
}
