// SPDX-License-Identifier: GPL-2.0-only
#include "audio_mix.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

enum {
	TEST_CHAN_BODY = 5,
	TEST_CHAN_DIALOG = 6,
	TEST_CHAN_DIALOG_SECONDARY = 7,
	TEST_CHAN_MENU = 9,
	TEST_LEVEL_WIDE = 30000
};

int main( void ) {
	// Master volume respects requested volume, info fallback, and [0, 1] clamp.
	assert( vita_audio_master_vol( -1.0f, 1.0f ) == 255 );
	assert( vita_audio_master_vol( -1.0f, 0.5f ) == 128 );
	assert( vita_audio_master_vol( 0.6f, 1.0f ) == 153 );
	assert( vita_audio_master_vol( 0.0f, 1.0f ) == 0 );
	assert( vita_audio_master_vol( 2.0f, 1.0f ) == 255 );
	assert( vita_audio_master_vol( NAN, 1.0f ) == 0 );

	// Minimum distance respects requested mindist, info fallback, and default 160.
	assert( vita_audio_min_dist( -1.0f, 100.0f ) == 100.0f );
	assert( vita_audio_min_dist( -1.0f, 0.0f ) == 160.0f );
	assert( vita_audio_min_dist( 384.0f, 160.0f ) == 384.0f );
	assert( vita_audio_min_dist( 30101.0f, 160.0f ) == 30101.0f );

	// Character dialog, menu, localsound, and level-wide cues stay at listener.
	assert( vita_audio_is_local( 0, TEST_CHAN_DIALOG, 30101.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 1 );
	assert( vita_audio_is_local( 0, TEST_CHAN_DIALOG, -1.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 1 );
	assert( vita_audio_is_local( 0, TEST_CHAN_DIALOG_SECONDARY, 160.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 1 );
	assert( vita_audio_is_local( 0, TEST_CHAN_MENU, -1.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 1 );
	assert( vita_audio_is_local( 0, TEST_CHAN_BODY, 30000.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 1 );
	assert( vita_audio_is_local( 1, TEST_CHAN_BODY, 160.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 1 );
	assert( vita_audio_is_local( 0, TEST_CHAN_BODY, 384.0f,
	                             TEST_CHAN_MENU, TEST_CHAN_DIALOG, TEST_CHAN_DIALOG_SECONDARY,
	                             (float)TEST_LEVEL_WIDE ) == 0 );

	// Inverse-distance rolloff and Miles initial start-range window.
	assert( vita_audio_attenuation( 0.0f, 160.0f ) == 1.0f );
	assert( vita_audio_attenuation( 160.0f, 160.0f ) == 1.0f );
	assert( fabsf( vita_audio_attenuation( 320.0f, 160.0f ) - 0.5f ) < 1e-6f );
	assert( fabsf( vita_audio_attenuation( 640.0f, 160.0f ) - 0.25f ) < 1e-6f );
	assert( vita_audio_attenuation( 160.0f * 64.0f, 160.0f ) == 0.0f );
	assert( vita_audio_within_start_range( 160.0f * 15.9f, 160.0f ) == 1 );
	assert( vita_audio_within_start_range( 160.0f * 16.0f, 160.0f ) == 0 );

	// Stereo spatialization: centered source stays full volume (no 0.3x dip).
	const float listener[3] = { 0.0f, 0.0f, 0.0f };
	const float left_axis[3] = { 0.0f, 1.0f, 0.0f };
	int l = 0, r = 0;
	float dist = -1.0f;

	const float front_near[3] = { 100.0f, 0.0f, 0.0f };
	vita_audio_spatialize( front_near, listener, left_axis, 255.0f, 160.0f, 0.3f, 1, &l, &r, &dist );
	assert( l == 255 && r == 255 && fabsf( dist - 100.0f ) < 1e-4f );

	// Zero-distance source must not divide by zero or attenuate.
	vita_audio_spatialize( listener, listener, left_axis, 255.0f, 160.0f, 0.3f, 1, &l, &r, &dist );
	assert( l == 255 && r == 255 && dist == 0.0f );

	// Hard right (negative Y because axis[1] points left): near ear 255, far ear 0.3 * 255 = 77.
	const float hard_right[3] = { 0.0f, -100.0f, 0.0f };
	vita_audio_spatialize( hard_right, listener, left_axis, 255.0f, 160.0f, 0.3f, 1, &l, &r, NULL );
	assert( r == 255 && l == 77 );

	// Hard left (positive Y): left 255, right 77.
	const float hard_left[3] = { 0.0f, 100.0f, 0.0f };
	vita_audio_spatialize( hard_left, listener, left_axis, 255.0f, 160.0f, 0.3f, 1, &l, &r, NULL );
	assert( l == 255 && r == 77 );

	// Full separation (0.0) and mono separation (1.0) bounds.
	vita_audio_spatialize( hard_right, listener, left_axis, 255.0f, 160.0f, 0.0f, 1, &l, &r, NULL );
	assert( r == 255 && l == 0 );
	vita_audio_spatialize( hard_right, listener, left_axis, 255.0f, 160.0f, 1.0f, 1, &l, &r, NULL );
	assert( r == 255 && l == 255 );

	// Mono output ignores stereo panning.
	vita_audio_spatialize( hard_left, listener, left_axis, 255.0f, 160.0f, 0.3f, 0, &l, &r, NULL );
	assert( l == 255 && r == 255 );

	// Distance attenuation combined with front centering.
	const float front_far[3] = { 320.0f, 0.0f, 0.0f };
	vita_audio_spatialize( front_far, listener, left_axis, 255.0f, 160.0f, 0.3f, 1, &l, &r, &dist );
	assert( l == 128 && r == 128 && fabsf( dist - 320.0f ) < 1e-4f );

	// Beyond 64 * mindist becomes silent.
	const float out_of_range[3] = { 160.0f * 64.0f, 0.0f, 0.0f };
	vita_audio_spatialize( out_of_range, listener, left_axis, 255.0f, 160.0f, 0.3f, 1, &l, &r, NULL );
	assert( l == 0 && r == 0 );

	puts( "PASS: Vita audio volume, dialog locality, rolloff and stereo balance" );
	return 0;
}
