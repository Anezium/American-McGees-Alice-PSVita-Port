// SPDX-License-Identifier: GPL-2.0-only
#define MINIMP3_ONLY_MP3
#define MINIMP3_IMPLEMENTATION
#include "decode.h"

void music_begin(MusicDecoder *d, const uint8_t *data, int bytes, int loop) {
    memset(d, 0, sizeof(*d));
    d->data = data;
    d->bytes = bytes;
    d->loop = loop;
    mp3dec_init(&d->decoder);
}

static int next_sample(MusicDecoder *d, int16_t dst[2]) {
    int rewound = 0;
    while (d->pos >= d->count) {
        if (d->offset >= d->bytes) {
            // A malformed or empty loop must not spin on the audio thread.
            if (!d->loop || rewound || !d->bytes) return 0;
            d->offset = 0;
            mp3dec_init(&d->decoder);
            rewound = 1;
        }
        mp3dec_frame_info_t info = {0};
        int left = d->bytes - d->offset;
        int n = mp3dec_decode_frame(&d->decoder, d->data + d->offset, left, d->pcm, &info);
        if (info.frame_bytes <= 0 || info.frame_bytes > left) {
            d->offset = d->bytes;
            continue;
        }
        d->offset += info.frame_bytes;
        if (!n) continue;
        if (info.layer != 3 || (info.channels != 1 && info.channels != 2) ||
            info.hz <= 0 || info.hz > 48000 || n > MINIMP3_MAX_SAMPLES_PER_FRAME / info.channels)
            return 0;
        d->rate = info.hz;
        d->channels = info.channels;
        d->pos = 0;
        d->count = n;
    }
    int i = d->pos++ * d->channels;
    dst[0] = d->pcm[i];
    dst[1] = d->pcm[i + d->channels - 1];
    return 1;
}

int music_decode(MusicDecoder *d, int16_t *stereo, int frames) {
    if (d->ended || frames <= 0) return 0;
    if (!d->primed) {
        if (!next_sample(d, d->a)) {
            d->ended = 1;
            return 0;
        }
        d->last = !next_sample(d, d->b);
        if (d->last) memcpy(d->b, d->a, sizeof(d->a));
        d->primed = 1;
    }
    // Keep an exact fractional clock across both MP3 and DMA block edges.
    // The convex sum is bounded by 48000 * 32768, even at full scale.
    for (int i = 0; i < frames; ++i) {
        int phase = d->phase;
        for (int c = 0; c < 2; ++c)
            *stereo++ = (d->a[c] * (48000 - phase) + d->b[c] * phase) / 48000;
        d->phase += d->rate;
        if (d->phase >= 48000) {
            if (d->last) {
                d->ended = 1;
                return i + 1;
            }
            d->phase -= 48000;
            memcpy(d->a, d->b, sizeof(d->a));
            d->last = !next_sample(d, d->b);
            if (d->last) memcpy(d->b, d->a, sizeof(d->a));
        }
    }
    return frames;
}
