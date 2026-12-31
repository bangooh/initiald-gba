// Offline only. Use the user's Native assembly and slot maps unchanged.
#include "original_car_material_rebuild.h"
#include "original_car_render_frame.h"
#include "tune22/tune.h"
#include <cstdlib>
#include <set>
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <stdexcept>
using namespace idas3::original;
int main(int argc,char **argv){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=4&&argc!=5)return 1;
    const bool courses=argc==5;
    const int id=std::atoi(argv[1]);
    if(id<0||id>=35)return 1;
    const auto dir=std::filesystem::path(argv[2]);
    const auto parts=OriginalCarParts::load(dir/"assembly_parts.bin");
    const auto layout=OriginalCarMaterialRebuild::load(dir/"material_layout.bin",id);
    const auto trig=OriginalFscaTable::load(argv[3]);
    std::set<std::pair<unsigned,unsigned>> picks{{0,0}};
    // Derive every reachable replacement from the same shop rules as the GBA.
    // Include special flags, driven by engine upgrades on some cars.
    const auto take=[&](const Tune22& t){
        for(unsigned s=0;s<8;s++)if(t.parts[s])picks.emplace(s,t.parts[s]);
        if(t.mask)picks.emplace(9,t.mask);
        if(t.special)picks.emplace(10,t.special);
    };
    std::vector<Tune22> finished,stages;
    for(int package=0;package<tuneCount22(id);package++){
        Tune22 t{};t.package=package;
        for(int k=0;k<tuneSteps22(id,package);k++){
            auto o=tuneBasic22(id,package,k);t.step=k;
            tuneOne22(&t,id,o);take(t);stages.push_back(t);
        }
        finished.push_back(t);
    }
    for(unsigned i=0;i<tuneModels22[id].extras;i++){
        auto o=tuneExtra22[tuneModels22[id].extra+i];if(o.value)picks.emplace(o.slot,o.value);
    }
    auto write=[&](unsigned slot,unsigned v,const Tune22& t){
        OriginalCarAssemblyInput in;
        in.appearance=OriginalCarAppearanceConfig(id);in.overlayLayers=0;
        for(unsigned k=0;k<8;k++)
            applyOriginalCarAppearanceCall(in.appearance,0x0c0287a0,k,t.parts[k]);
        applyOriginalCarAppearanceCall(in.appearance,0x0c0287a0,9,t.mask);
        applyOriginalCarAppearanceCall(in.appearance,0x0c028720,t.special&1);
        applyOriginalCarAppearanceCall(in.appearance,0x0c028760,(t.special>>1)&1);
        in.visibility=originalCarVisibility(in.appearance);
        in.wheelOffsets=originalCarWheelOffsets(in.appearance);
        OriginalCarRenderContext context;
        context.semanticChunks=layout.semanticChunks();
        context.carChunkCount=layout.chunks().size();
        auto commands=originalCarAssemblyCommands(in,parts);
        const auto geo=originalCarRenderFrame(commands,context,trig).geometry(OriginalCarRenderBank::car);
        unsigned meta[]={slot,v,unsigned(geo.instances.size()),in.appearance.word};
        std::fwrite(meta,4,4,stdout);
        if(courses){
            std::fwrite(t.parts,1,8,stdout);
            std::fwrite(&t.mask,1,1,stdout);std::fwrite(&t.special,1,1,stdout);
        }
        for(auto& instance:geo.instances){
            std::fwrite(&instance.chunk,4,1,stdout);
            std::fwrite(instance.transform.data(),4,16,stdout);
        }
    };
    if(courses){
        write(0,0,Tune22{});
        std::set<unsigned> seen{0};
        auto key=[](const Tune22& t){
            unsigned n=(unsigned(t.mask)<<24)|(unsigned(t.special)<<27);
            for(unsigned i=0;i<8;i++)n|=unsigned(t.parts[i])<<(i*3);
            return n;
        };
        for(unsigned j=0;j<finished.size();j++){
            write(11,j+1,finished[j]);seen.insert(key(finished[j]));
        }
        unsigned index=0;
        for(const auto& t:stages)if(seen.insert(key(t)).second)write(12,++index,t);
    }else for(auto [slot,v]:picks){
        Tune22 t{};
        if(slot==10)t.special=v;
        else if(slot==9)t.mask=v;
        else if(slot<8)t.parts[slot]=v;
        else throw std::runtime_error("Invalid part slot");
        write(slot,v,t);
    }
}
