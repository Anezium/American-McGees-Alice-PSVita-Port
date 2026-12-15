// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "../third_party/minimp3/minimp3.h"

// The compressed bytes are owned by the caller. The audio thread owns all
// decoder state and never calls the engine filesystem or zone allocator.
typedef struct {
    mp3dec_t decoder;
    const uint8_t *data;
    int bytes, offset, rate, channels, pos, count, loop;
    int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    int16_t a[2], b[2];
    unsigned phase;
    int primed, last, ended;
} MusicDecoder;

void music_begin(MusicDecoder *d, const uint8_t *data, int bytes, int loop);
int music_decode(MusicDecoder *d, int16_t *stereo, int frames);
