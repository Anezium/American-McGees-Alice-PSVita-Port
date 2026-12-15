// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
#include <string.h>

enum { THUMB_SIZE = 256, THUMB_BYTES = 18 + 3 * THUMB_SIZE * THUMB_SIZE };

// Match R_SepiaScreenShot, including inclusive source coverage, green on
// ties, integer division before gain and the TGA's bottom-up pixel order.
static inline void Vita_Downsample( const uint32_t *frame, unsigned pitch, unsigned height,
                                    unsigned width, uint8_t *tga ) {
	uint8_t gain[256];
	for ( unsigned i = 0; i < 256; ++i ) {
		float v = i * 2.55f;
		gain[i] = v > 255 ? 255 : (uint8_t)v;
	}
	memset( tga, 0, 18 );
	tga[2] = 2;
	tga[13] = tga[15] = 1;
	tga[16] = 24;
	uint8_t *dst = tga + 18;
	for ( unsigned y = 0; y < THUMB_SIZE; ++y ) {
		unsigned firstY = y * height / THUMB_SIZE;
		unsigned lastY = ((y + 1) * height + THUMB_SIZE - 1) / THUMB_SIZE;
		for ( unsigned x = 0; x < THUMB_SIZE; ++x ) {
			unsigned firstX = x * width / THUMB_SIZE;
			unsigned lastX = ((x + 1) * width + THUMB_SIZE - 1) / THUMB_SIZE;
			unsigned r = 0, g = 0, b = 0;
			for ( unsigned v = firstY; v < lastY; ++v ) {
				const uint32_t *row = frame + (height - 1 - v) * pitch + (pitch - width) / 2;
				for ( unsigned u = firstX; u < lastX; ++u ) {
					uint32_t p = row[u];
					r += p & 255;
					g += (p >> 8) & 255;
					b += (p >> 16) & 255;
				}
			}
			unsigned sum = r > b && r > g ? r : (b > r && b > g ? b : g);
			unsigned count = (lastX - firstX) * (lastY - firstY);
			uint8_t value = gain[sum / count];
			*dst++ = value;
			*dst++ = value;
			*dst++ = value;
		}
	}
}
