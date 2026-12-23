// Draw the three authored ending quads at native size. Preserve the bare
// background to replace the original antialiased byline with GBA text.
#include "raster.h"
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    gd::HUD ending(argv[1]);
    gd::Pixels clean(640 * 480, 0xff000000u);
    ending.drawLayer(clean, 0);
    gd::Pixels frame = clean;
    ending.drawLayer(frame, 1);
    ending.drawLayer(frame, 2);
    for (const auto* layer : {&frame, &clean})
        for (auto p : *layer) {
            std::putchar((p >> 16) & 255);
            std::putchar((p >> 8) & 255);
            std::putchar(p & 255);
        }
    return std::ferror(stdout) != 0;
}
