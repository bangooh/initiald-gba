// SPSD codec 3, native GDS-0033 planar stereo.  Emit signed PCM16LE planes.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
int main() {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    constexpr int scale[8]={230,230,230,230,307,409,512,614};
    std::vector<unsigned char> data;
    for (int c; (c=std::getchar())!=EOF; ) {
        if(data.size()>=8*1024*1024) return 2;
        data.push_back(static_cast<unsigned char>(c));
    }
    if(data.empty() || (data.size() & 1) || std::ferror(stdin)) return 3;
    std::vector<unsigned char> pcm(data.size()*4);
    unsigned cursor=0;
    for(unsigned channel=0; channel<2; ++channel){
        int history=0, step=127;
        for(size_t i=data.size()*channel/2; i<data.size()*(channel+1)/2; ++i){
            for(int code:{int(data[i]&15),int(data[i]>>4)}){
                int amp=std::min(32767, ((2*(code&7)+1)*step)/8);
                // Floor division on negative feedback is significant.
                history=std::clamp((history*254-(history<0?255:0))/256+
                                   ((code&8)?-amp:amp), -32768,32767);
                step=std::clamp((step*scale[code&7])/256,127,24576);
                auto sample=static_cast<std::uint16_t>(history);
                pcm[cursor++]=sample&255;
                pcm[cursor++]=sample>>8;
            }
        }
    }
    return std::fwrite(pcm.data(),1,pcm.size(),stdout)==pcm.size()?0:4;
}
