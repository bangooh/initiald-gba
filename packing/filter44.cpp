// Resample 44100 Hz menu music with the four-lane fused multiply-add order
// used by R75. FFmpeg supplies the filter coefficients at conversion time.
#include <cmath>
#include <cstdio>
#include <cstdint>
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
    constexpr int up = 438, down = 1225, taps = 144, left = taps/2-1;
    std::vector<float> filter(up*taps);
    std::uint32_t size;
    if (std::fread(&size, 4, 1, stdin) != 1 || size < taps || size > 8*1024*1024 ||
        std::fread(filter.data(), 4, filter.size(), stdin) != filter.size()) return 2;
    std::vector<float> pcm(size+taps);
    float* first = pcm.data()+left;
    if (std::fread(first, 4, size, stdin) != size || std::getchar() != EOF) return 3;
    // swresample's input reflection excludes the first and includes the last frame.
    for (int j = 1; j <= left; ++j) first[-j] = first[j];
    for (int j = 0; j < taps-left; ++j) first[size+j] = first[size-1-j];
    std::vector<float> out((std::uint64_t(size)*up+down-1)/down);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float* frame = pcm.data()+std::uint64_t(i)*down/up;
        const float* weights = filter.data()+(i%up)*taps;
        float sums[4]{};
        for (int j = 0; j < taps; ++j)
            sums[j%4] = std::fma(frame[j], weights[j], sums[j%4]);
        out[i] = (sums[0]+sums[1]) + (sums[2]+sums[3]);
    }
    return std::fwrite(out.data(), 4, out.size(), stdout) == out.size() ? 0 : 4;
}
