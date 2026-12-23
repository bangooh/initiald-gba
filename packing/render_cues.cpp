// Render the three authored menu scores using the local Native project.
// Only standard stereo 16-bit samples and sample positions leave this tool.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include "original_audio_dsp_runtime.h"
#include "original_music_playback.h"
#include "audio_peak_limiter.h"

namespace fs = std::filesystem;
using namespace idas3;
constexpr unsigned sampleRate = 44100;

static void little(std::ostream& out, unsigned value, int bytes = 4) {
    for (int i=0; i<bytes; ++i) out.put(char((value >> (8*i)) & 255u));
}

static void render(const fs::path& root, const fs::path& folder, unsigned id,
                   const char* stem, std::ostream& metadata) {
    // The Native DTPK and IDMSEQ1 represent slots and events separately.
    // A timer-B tick advances by 44 samples on the source audio clock.
    OriginalMusicSequence score;
    score.load(root, id);
    const unsigned first = score.loopStartTick()*44;
    const unsigned end = score.loopEndTick()*44;
    const auto cue = static_cast<original::OriginalSelectionMusicCue>(id);
    const auto name = fs::path(original::originalMusicCueDescriptor(id).filename).stem();
    OriginalMusicPlayback music(root);
    OriginalAudioDspRuntime dsp(root,[&]{music.clearDspSends();},true);
    dsp.registerBank(0,"PACK20");
    dsp.registerBank(1,"PACK21");
    dsp.registerBank(2,name.string());
    music.setSourceCommandOutput([&](unsigned, std::uint32_t word){
        if ((word>>16)==0xa019u) dsp.selectScene(2,(word>>8)&127);
    });
    original::OriginalSelectionMusicState state;
    for (auto command:original::requestOriginalSelectionMusic(state,cue)) music.apply(command);
    AudioPeakLimiter limiter;
    std::ofstream wav;
    wav.exceptions(std::ios::failbit|std::ios::badbit);
    wav.open(folder/(std::string(stem)+".wav"),std::ios::binary);
    wav.write("RIFF",4); little(wav,36+4*end); wav.write("WAVEfmt ",8);
    little(wav,16);little(wav,1,2);little(wav,2,2);little(wav,sampleRate);
    little(wav,4*sampleRate);little(wav,4,2);little(wav,16,2);
    wav.write("data",4);little(wav,4*end);
    int peak=0;
    for (unsigned frame=0;frame<end;frame++) {
        if (frame%(sampleRate/60)==0)
            for (auto c:original::tickOriginalSelectionMusic(state)) music.apply(c);
        const auto mix=music.renderFrame();
        // The original PC mixer disables DSP sends for the SELECT lead only.
        std::array<std::int32_t,2> wet{};
        if (cue!=original::OriginalSelectionMusicCue::Select)
            wet=dsp.render(mix.effects).wet;
        std::array<float,2> pcm{};
        for (unsigned c=0;c<2;c++)
            pcm[c]=((mix.dry[c]/32768.f)*.38f+(wet[c]/32768.f)*.38f)*.60f;
        limiter.process(pcm);
        for (float value:pcm) {
            int v=int(std::clamp(value,-1.f,1.f)*32767.f);
            peak=std::max(peak,std::abs(v));
            little(wav,unsigned(v),2);
        }
    }
    wav.close();
    if (!peak || music.samplePosition()!=end) throw std::runtime_error("Silent or incomplete score");
    metadata << "  \"" << stem << "\": {\"rate\": " << sampleRate
             << ", \"loop_start\": " << first << ", \"loop_end\": " << end << "}";
    std::cerr << stem << ": " << end << " stereo frames, loop " << first << ".."
              << end << " (exclusive), peak " << peak << '\n';
}

int main(int argc,char** argv) try {
    if(argc!=3) throw std::runtime_error("Expected Native source root and output directory");
    std::ofstream metadata;
    metadata.exceptions(std::ios::failbit|std::ios::badbit);
    metadata.open(fs::path(argv[2])/"cues.json");
    metadata<<"{\n";
    constexpr const char* names[]={"type","select","result"};
    for(unsigned i=0;i<3;i++){
        if (i) metadata<<",\n";
        render(argv[1],argv[2],i,names[i],metadata);
    }
    metadata<<"\n}\n";
    metadata.close();
    return 0;
} catch(const std::exception& error) {
    std::cerr << "render_cues: " << error.what() << '\n';
    return 1;
}
