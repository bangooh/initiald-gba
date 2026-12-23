/* PACK20 one-shot 3, mono dry bus, faded release. Supply this header after
   unpackScore and before mixTo24. Decode only while suspending the score. */
#include "length.h"
__asm__(".pushsection .rodata,\"a\"\n.balign 4\n"
        ".global chimeData53\nchimeData53: .incbin \"chime53/chime.bin\"\n.popsection\n");
extern const u32 chimeData53[];
static unsigned char chimeLeft53;
static inline void startChime53(void){ chimeLeft53=CHIME_FRAMES53; }
static inline void mixChime53(i16 *mix){
    unpackScore(mix,chimeData53+(CHIME_FRAMES53-chimeLeft53)*36,6);
    --chimeLeft53;
}
