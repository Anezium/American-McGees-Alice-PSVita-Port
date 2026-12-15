// SPDX-License-Identifier: GPL-2.0-only
// Included only for an ARM verification build of the actual channel mixer.
static void VerifyVitaPCM( void ) {
	static int done;
	if ( done ) return;
	done = 1;
	static signed char mono8[PAINTBUFFER_SIZE + 8];
	static short mono16[PAINTBUFFER_SIZE + 8], out[PAINTBUFFER_SIZE * 2 + 4];
	static portable_samplepair_t expected[PAINTBUFFER_SIZE];
	unsigned state = 0x55002u;
	channel_t channel = {0};
	sfx_t effect = {0};
	for ( int i = 0; i < PAINTBUFFER_SIZE + 8; ++i ) {
		state = 1664525u * state + 1013904223u;
		mono16[i] = (short)(state >> 16);
		mono8[i] = (signed char)(state >> 8);
	}
	mono16[3] = -32768;
	mono16[4] = 32767;
	mono8[3] = -128;
	mono8[4] = 127;
	for ( int n = 0; n <= PAINTBUFFER_SIZE; ++n ) {
		int pos = (PAINTBUFFER_SIZE - n) & 7, offset = n & 7;
		channel.leftvol = n & 255;
		channel.rightvol = 255 - channel.leftvol;
		snd_vol = n % 239 ? 256 : 5;
		int l = channel.leftvol * snd_vol, r = channel.rightvol * snd_vol;
		for ( int i = 0; i < PAINTBUFFER_SIZE; ++i ) {
			paintbuffer[i].left = i & 1 ? 9000000 : -9000000;
			paintbuffer[i].right = i & 2 ? 3000000 : -3000000;
			expected[i] = paintbuffer[i];
		}
		effect.data = mono8;
		S_PaintChannelFrom8( &channel, &effect, n, offset, pos );
		effect.data = mono16;
		S_PaintChannelFrom16( &channel, &effect, n, offset, pos );
		for ( int i = 0; i < n; ++i ) {
			int a = mono8[offset+i], b = mono16[offset+i];
			expected[pos+i].left += a*l + ((b*l) >> 8);
			expected[pos+i].right += a*r + ((b*r) >> 8);
		}
		if ( memcmp( paintbuffer, expected, sizeof(expected) ) )
			Com_Error( ERR_FATAL, "PCM accumulation failed at length %d", n );
		snd_p = (int *)(paintbuffer + pos);
		snd_out = out + offset % 4;
		snd_linear_count = 2*n;
		S_WriteLinearBlastStereo16();
		for ( int i = 0; i < 2*n; ++i ) {
			int v = snd_p[i] >> 8;
			if ( snd_out[i] != (v > 32767 ? 32767 : v < -32768 ? -32768 : v) )
				Com_Error( ERR_FATAL, "PCM clamp failed at %d/%d", i, n );
		}
	}
	memset( paintbuffer, 0, sizeof(paintbuffer) );
	snd_p = NULL;
	snd_out = NULL;
	snd_linear_count = 0;
	Com_Printf( "PCM VERIFY: all 1025 block sizes equal\n" );
}
