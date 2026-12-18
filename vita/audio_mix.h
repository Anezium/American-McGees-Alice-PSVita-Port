// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <math.h>

enum {
	VITA_AUDIO_DEFAULT_MINDIST = 160,
	VITA_AUDIO_START_MULT = 16,
	VITA_AUDIO_MAX_MULT = 64
};

static inline float vita_audio_clamp( float value, float lo, float hi ) {
	if ( !( value > lo ) ) return lo;
	if ( value > hi ) return hi;
	return value;
}

static inline int vita_audio_master_vol( float requested, float info_volume ) {
	float vol = requested < 0.0f ? info_volume : requested;
	return (int)( vita_audio_clamp( vol, 0.0f, 1.0f ) * 255.0f + 0.5f );
}

static inline float vita_audio_min_dist( float requested, float info_mindist ) {
	float dist = requested < 0.0f ? info_mindist : requested;
	return dist > 0.0f ? dist : (float)VITA_AUDIO_DEFAULT_MINDIST;
}

static inline int vita_audio_is_local( int info_localsound, int entchannel, float min_dist,
                                       int chan_menu, int chan_dialog, int chan_dialog_secondary,
                                       float level_wide_min_dist ) {
	return info_localsound != 0
	    || min_dist >= level_wide_min_dist
	    || entchannel == chan_menu
	    || entchannel == chan_dialog
	    || entchannel == chan_dialog_secondary;
}

// Match Miles 3D / loop inverse-distance rolloff: full level up to mindist,
// mindist / dist beyond it, and silent at 64 * mindist.
static inline float vita_audio_attenuation( float dist, float min_dist ) {
	if ( !( min_dist > 0.0f ) ) min_dist = (float)VITA_AUDIO_DEFAULT_MINDIST;
	if ( !( dist > min_dist ) ) return 1.0f;
	if ( dist >= min_dist * (float)VITA_AUDIO_MAX_MULT ) return 0.0f;
	return min_dist / dist;
}

// Match Miles's initial culling window (max_dist * 0.25 = 16 * mindist) so
// distant off-screen effects do not consume active voice slots.
static inline int vita_audio_within_start_range( float dist, float min_dist ) {
	if ( !( min_dist > 0.0f ) ) min_dist = (float)VITA_AUDIO_DEFAULT_MINDIST;
	return !( dist >= min_dist * (float)VITA_AUDIO_START_MULT );
}

// Balance-law stereo panning matching Miles 2D/3D center gain: a source in
// front of the listener stays at (1.0, 1.0) instead of dipping by s_separation,
// while a source to the side attenuates the opposite ear toward s_separation.
static inline void vita_audio_spatialize_f( const float origin[3], const float listener_origin[3],
                                            const float listener_left[3], float master_vol,
                                            float min_dist, float separation, int stereo,
                                            float *left_vol, float *right_vol, float *out_dist ) {
	float dx = origin[0] - listener_origin[0];
	float dy = origin[1] - listener_origin[1];
	float dz = origin[2] - listener_origin[2];
	float dist = sqrtf( dx * dx + dy * dy + dz * dz );
	if ( out_dist ) *out_dist = dist;

	float att = vita_audio_attenuation( dist, min_dist );
	if ( att <= 0.0f || !( master_vol > 0.0f ) ) {
		*left_vol = 0.0f;
		*right_vol = 0.0f;
		return;
	}

	float lscale = 1.0f, rscale = 1.0f;
	if ( stereo && dist > 1e-4f ) {
		float dot = -( listener_left[0] * dx + listener_left[1] * dy + listener_left[2] * dz ) / dist;
		dot = vita_audio_clamp( dot, -1.0f, 1.0f );
		float spread = 1.0f - vita_audio_clamp( separation, 0.0f, 1.0f );
		if ( dot >= 0.0f ) lscale = 1.0f - spread * dot;
		else rscale = 1.0f + spread * dot;
	}

	float gain = master_vol * att;
	*left_vol = gain * lscale;
	*right_vol = gain * rscale;
}

static inline int vita_audio_round_vol( float v ) {
	int iv = (int)( vita_audio_clamp( v, 0.0f, 255.0f ) + 0.5f );
	return iv < 0 ? 0 : iv > 255 ? 255 : iv;
}

static inline void vita_audio_spatialize( const float origin[3], const float listener_origin[3],
                                          const float listener_left[3], float master_vol,
                                          float min_dist, float separation, int stereo,
                                          int *left_vol, int *right_vol, float *out_dist ) {
	float lf = 0.0f, rf = 0.0f;
	vita_audio_spatialize_f( origin, listener_origin, listener_left, master_vol,
	                         min_dist, separation, stereo, &lf, &rf, out_dist );
	*left_vol = vita_audio_round_vol( lf );
	*right_vol = vita_audio_round_vol( rf );
}
