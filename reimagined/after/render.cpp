// Same stereo path as title_v3/render_cues.cpp, sent to stdout so
// intermediate 44.1 kHz banks need no extra storage.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <filesystem>
#include "original_audio_dsp_runtime.h"
#include "original_music_playback.h"
#include "audio_peak_limiter.h"
using namespace idas3;
int main(int argc,char **argv){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    assert(argc==3);
    const auto id=unsigned(std::atoi(argv[2]));assert(id>=33&&id<=38);
    std::filesystem::path root=argv[1];
    const auto cue=static_cast<original::OriginalSelectionMusicCue>(id);
    const auto bank=std::filesystem::path(original::originalMusicCueDescriptor(id).filename).stem();
    OriginalMusicSequence score;
    score.load(root,id);
    const unsigned begin=score.loopStartTick()*44,end=score.loopEndTick()*44;
    OriginalMusicPlayback music(root);
    OriginalAudioDspRuntime dsp(root,[&]{music.clearDspSends();},true);
    dsp.registerBank(0,"PACK20");dsp.registerBank(1,"PACK21");dsp.registerBank(2,bank.string());
    music.setSourceCommandOutput([&](unsigned,std::uint32_t word){
        if((word>>16)==0xa019u)dsp.selectScene(2,(word>>8)&127);
    });
    original::OriginalSelectionMusicState state;
    for(auto event:original::requestOriginalSelectionMusic(state,cue))music.apply(event);
    AudioPeakLimiter limiter;
    int peak=0;
    for(unsigned i=0;i<end;i++){
        if(i%735==0)for(auto event:original::tickOriginalSelectionMusic(state))music.apply(event);
        auto a=music.renderFrame();
        auto wet=dsp.render(a.effects).wet;
        std::array<float,2> pcm{};
        for(unsigned k=0;k<2;k++)pcm[k]=((a.dry[k]/32768.f)*.38f+(wet[k]/32768.f)*.38f)*.60f;
        limiter.process(pcm);
        for(float v:pcm){
            int x=int(std::clamp(v,-1.f,1.f)*32767.f);
            peak=std::max(peak,std::abs(x));
            std::putchar(x&255);std::putchar((x>>8)&255);
        }
    }
    assert(peak&&music.samplePosition()==end&&!std::ferror(stdout));
    std::fprintf(stderr,"%u %u %d\n",begin,end,peak);
}
