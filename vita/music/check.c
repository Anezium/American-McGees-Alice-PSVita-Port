// SPDX-License-Identifier: GPL-2.0-only
// Host regression test. The Python runner pipes one local file at a time.
#include "decode.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    static MusicDecoder a, b;
    static unsigned char data[16 << 20];
    static int16_t block[1024], split[1024];
    music_begin(&a, data, 32, 1);
    assert(!music_decode(&a, block, 512));
    int bytes = fread(data, 1, sizeof(data), stdin);
    assert(bytes > 0 && !ferror(stdin) && feof(stdin));
    music_begin(&a, data, bytes, 0);
    music_begin(&b, data, bytes, 0);
    int frames = 0, peak = 0, i = 0;
    for (;;) {
        int n = music_decode(&a, block, 512);
        int cut = (i++ * 39 + 1) % 512;
        int first = music_decode(&b, split, cut);
        int last = music_decode(&b, split + 2 * first, 512 - cut);
        assert(n == first + last && !memcmp(block, split, 4 * n));
        if (!n) break;
        for (int j = 0; j < 2*n; ++j) {
            if (a.channels == 1) assert(block[j] == block[j^1]);
            if (abs(block[j]) > peak) peak = abs(block[j]);
        }
        frames += n;
    }
    assert(a.ended && b.ended && frames > 0 && peak > 0);
    printf("%d Hz, %d channels, %d frames, peak %d\n", a.rate, a.channels, frames, peak);
    if (bytes < 300000) {
        music_begin(&a, data, bytes, 1);
        for (int j = 0; j < frames * 2 + 1024; j += 512)
            assert(music_decode(&a, block, 512) == 512 && !a.ended);
    }
    return 0;
}
