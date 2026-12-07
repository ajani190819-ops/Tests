/* Production playback math mechanically extracted from the embedded C#.
   No Windows endpoints, audio hardware, microphone or game process. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "lighting_playback_subject.h"
int main(int argc, char **argv) {
    assert(argc == 2);
    if (!strcmp(argv[1], "formats")) {
        for (int ch = 1; ch <= 32; ch++) {
            assert(Format(3, ch, 48000, 32, 4 * ch));
            for (int bits = 16; bits <= 32; bits += 8)
                assert(Format(1, ch, 96000, bits, ch * (bits / 8)));
        }
        assert(Format(1, 1, 8000, 16, 2));
        assert(Format(3, 32, 384000, 32, 128));
        assert(!Format(3, 0, 48000, 32, 0));
        assert(!Format(3, 33, 48000, 32, 132));
        assert(!Format(1, 2, 7999, 16, 4));
        assert(!Format(1, 2, 384001, 16, 4));
        assert(!Format(3, 2, 48000, 24, 6));
        assert(!Format(1, 2, 48000, 8, 2));
        assert(!Format(3, 2, 48000, 32, 6));
        assert(!Format(1, 2, 48000, 24, 8));
        assert(!Format(2, 2, 48000, 16, 4));
        assert(!Format(0xfffe, 2, 48000, 32, 8)); /* must resolve subtype first */
    } else if (!strcmp(argv[1], "merge")) {
        assert(fabs(Merge(0.2f, 0.8f) - 0.8) < 1e-6);
        assert(Merge(0.8f, 0.2f) == 0.8f);
        assert(Merge(0.8f, 0.8f) == 0.8f); /* mirrored output is not doubled */
        assert(Merge(0.8f, 0.0f) == 0.8f); /* quiet output cannot dilute */
        float low = Merge(Merge(0, 0.6f), 0.1f);
        float high = Merge(Merge(0, 0.1f), 0.7f);
        assert(low == 0.6f && high == 0.7f); /* both endpoint spectra contribute */
    } else if (!strcmp(argv[1], "bounds")) {
        assert(Merge(0.3f, -1.0f) == 0.3f);
        assert(Merge(0.3f, NAN) == 0.3f);
        assert(Merge(0.3f, INFINITY) == 0.3f);
        assert(Merge(0.3f, -INFINITY) == 0.3f);
        assert(Merge(0.3f, 2.0f) == 1.0f);
    } else if (!strcmp(argv[1], "pcm24")) {
        assert(Pcm24(0) == 0);
        assert(Pcm24(0x800000) == -1.0);
        assert(Pcm24(0x7fffff) == 1.0 - 1.0 / 8388608.0);
        assert(Pcm24(0x400000) == 0.5);
        assert(Pcm24(0xc00000) == -0.5);
        assert(Pcm24(0xffffff) == -1.0 / 8388608.0);
    } else assert(false);
    puts("playback production math passed");
    return 0;
}
