// SPDX-License-Identifier: GPL-2.0-only
#include "thumbnail.h"
#include <assert.h>
#include <stdio.h>

enum { W = 960, H = 544, T = 256 };
static uint32_t pixels[H][W];
static unsigned char tga[THUMB_BYTES];
static unsigned char rgb[H][W][3];

static void check( int width ) {
	Vita_Downsample( &pixels[0][0], W, H, width, tga );
	assert( tga[2] == 2 && tga[12] == 0 && tga[13] == 1 );
	assert( tga[14] == 0 && tga[15] == 1 && tga[16] == 24 );
	// Reference path first makes a cropped bottom-up RGB readback.
	for ( int y = 0; y < H; ++y )
		for ( int x = 0; x < width; ++x )
			for ( int c = 0; c < 3; ++c )
				rgb[y][x][c] = pixels[H - 1 - y][(W - width) / 2 + x] >> (c * 8);
	for ( int y = 0; y < T; ++y ) {
		for ( int x = 0; x < T; ++x ) {
			int r = 0, g = 0, b = 0, count = 0;
			for ( int j = y * H / T; j < ((y + 1) * H + T - 1) / T; ++j ) {
				for ( int i = x * width / T; i < ((x + 1) * width + T - 1) / T; ++i ) {
					r += rgb[j][i][0];
					g += rgb[j][i][1];
					b += rgb[j][i][2];
					++count;
				}
			}
			unsigned char v = g / count;
			if ( r > b && r > g ) v = r / count;
			else if ( b > r && b > g ) v = b / count;
			if ( v * 2.55f > 255.0 ) v = 255;
			else v *= 2.55f;
			for ( int c = 0; c < 3; ++c )
				assert( tga[18 + 3 * (y * T + x) + c] == v );
		}
	}
}

int main( void ) {
	unsigned seed = 7503;
	for ( int image = 0; image < 5; ++image ) {
		for ( int y = 0; y < H; ++y ) {
			for ( int x = 0; x < W; ++x ) {
				seed = seed * 1664525u + 1013904223u;
				uint32_t v = seed;
				if ( image == 0 ) v &= 0x7f7f7fu;
				if ( image == 1 ) v = (v & 127) * 0x10001u;
				if ( image == 2 ) v = y * 0x10000u + x;
				if ( image == 3 ) v = (x < 480 ? 0x303030u : 0x11114fu);
				pixels[y][x] = v;
			}
		}
		check( W );
		check( H * 4 / 3 );
	}
	puts( "PASS: ten 256x256 thumbnails match both source crops" );
}
