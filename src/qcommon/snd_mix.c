// snd_mix.c -- portable code to mix sounds for snd_dma.c

#include "snd_local.h"

#define	PAINTBUFFER_SIZE		1024

static portable_samplepair_t paintbuffer[PAINTBUFFER_SIZE];
static int snd_vol;

int*     snd_p;
int      snd_linear_count;
short*   snd_out;

#ifdef ALICE_VITA
#include "vita_pcm.h"
#include "snd_vita_window.h"

_Static_assert( VITA_PCM_VOICES >= MAX_CHANNELS, "Window must fit all sound channels" );
static VitaPcmWindow pending;

void VitaDiscardWindow( void ) {
	pending.length = 0;
}

// Must be called before invalidating registered PCM. No new windows are
// queued while the engine is walking the registration list.
void VitaFlushWindow( void ) {
	VitaPcmFlush( &pending, (int16_t *)dma.buffer, dma.samples / 2 );
}

void VitaConsumeWindow( int pos, int frames ) {
	VitaPcmConsume( &pending, (int16_t *)dma.buffer, dma.samples / 2, pos, frames );
}

static int VitaQueueWindow( int start, int end ) {
	VitaPcmSource sources[VITA_PCM_VOICES];
	unsigned count = 0;
	if ( s_testsound->integer || s_rawend || dma.channels != 2 || dma.samplebits != 16 ||
	     dma.samples != 32768 || end <= start || !dma.buffer || dma.speed <= 0 ) goto immediate;
	for ( int i = 0; i < MAX_CHANNELS; ++i ) {
		channel_t *ch = &s_channels[i];
		const sfx_t *s = ch->sfx;
		if ( !s || (!ch->leftvol && !ch->rightvol) ) continue;
		if ( count == VITA_PCM_VOICES || s->soundLength <= 0 ) goto immediate;
		int offset = ch->loopSound ? start % s->soundLength : start - ch->startSample;
		if ( offset >= s->soundLength ) continue;
		int natLen = s->nativeLength > 0 ? s->nativeLength : s->soundLength;
		uint32_t natRate = s->nativeRate > 0 ? (uint32_t)s->nativeRate : (uint32_t)dma.speed;
		sources[count++] = (VitaPcmSource){
			s->data, offset, s->soundLength, natLen, natRate, (uint32_t)dma.speed,
			s->width, ch->loopSound, ch->leftvol * snd_vol, ch->rightvol * snd_vol
		};
	}
	return VitaPcmReplace( &pending, (int16_t *)dma.buffer, dma.samples / 2,
	                       SNDDMA_GetDMAPos() / 2, start, end - start, sources, count );
immediate:
	VitaFlushWindow();
	return 0;
}

static void VitaPaintChannelResampled( channel_t *ch, const sfx_t *sc, int count,
                                       int sampleOffset, int bufferOffset ) {
	VitaPcmSource src = {
		sc->data,
		sampleOffset,
		sc->soundLength,
		sc->nativeLength > 0 ? sc->nativeLength : sc->soundLength,
		sc->nativeRate > 0 ? (uint32_t)sc->nativeRate : (uint32_t)dma.speed,
		(uint32_t)dma.speed,
		sc->width,
		ch->loopSound,
		ch->leftvol * snd_vol,
		ch->rightvol * snd_vol
	};
	VitaPcmMixResampled( (int32_t *)&paintbuffer[bufferOffset], &src,
	                     (unsigned)sampleOffset, (unsigned)count );
}

_Static_assert( sizeof(portable_samplepair_t) == 2 * sizeof(int), "Vita stereo layout" );
void S_WriteLinearBlastStereo16( void ) {
	int i = VitaStore16( snd_out, snd_p, snd_linear_count );
	for ( ; i < snd_linear_count; ++i ) {
		int sample = snd_p[i] >> 8;
		snd_out[i] = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
	}
}
#else
__declspec( naked ) void S_WriteLinearBlastStereo16 (void)
{
	__asm {

 push edi
 push ebx
 mov ecx,ds:dword ptr[snd_linear_count]
 mov ebx,ds:dword ptr[snd_p]
 mov edi,ds:dword ptr[snd_out]
LWLBLoopTop:
 mov eax,ds:dword ptr[-8+ebx+ecx*4]
 sar eax,8
 cmp eax,07FFFh
 jg LClampHigh
 cmp eax,0FFFF8000h
 jnl LClampDone
 mov eax,0FFFF8000h
 jmp LClampDone
LClampHigh:
 mov eax,07FFFh
LClampDone:
 mov edx,ds:dword ptr[-4+ebx+ecx*4]
 sar edx,8
 cmp edx,07FFFh
 jg LClampHigh2
 cmp edx,0FFFF8000h
 jnl LClampDone2
 mov edx,0FFFF8000h
 jmp LClampDone2
LClampHigh2:
 mov edx,07FFFh
LClampDone2:
 shl edx,16
 and eax,0FFFFh
 or edx,eax
 mov ds:dword ptr[-4+edi+ecx*2],edx
 sub ecx,2
 jnz LWLBLoopTop
 pop ebx
 pop edi
 ret
	}
}

#endif

void S_TransferStereo16 (unsigned long *pbuf, int endtime)
{
	int		lpos;
	int		ls_paintedtime;

	snd_p = (int *) paintbuffer;
	ls_paintedtime = s_paintedtime;

	while (ls_paintedtime < endtime)
	{
	// handle recirculating buffer issues
		lpos = ls_paintedtime & ((dma.samples>>1)-1);

		snd_out = (short *) pbuf + (lpos<<1);

		snd_linear_count = (dma.samples>>1) - lpos;
		if (ls_paintedtime + snd_linear_count > endtime)
			snd_linear_count = endtime - ls_paintedtime;

		snd_linear_count <<= 1;

	// write a linear blast of samples
		S_WriteLinearBlastStereo16 ();

		snd_p += snd_linear_count;
		ls_paintedtime += (snd_linear_count>>1);
	}
}

/*
===================
S_TransferPaintBuffer

===================
*/
void S_TransferPaintBuffer(int endtime)
{
	int 	out_idx;
	int 	count;
	int 	out_mask;
	int 	*p;
	int 	step;
	int		val;
	unsigned long *pbuf;

	pbuf = (unsigned long *)dma.buffer;


	if ( s_testsound->integer ) {
		int		i;
		int		count;

		// write a fixed sine wave
		count = (endtime - s_paintedtime);
		for (i=0 ; i<count ; i++)
			paintbuffer[i].left = paintbuffer[i].right = sin((s_paintedtime+i)*0.1)*20000*256;
	}


	if (dma.samplebits == 16 && dma.channels == 2)
	{	// optimized case
		S_TransferStereo16 (pbuf, endtime);
	}
	else
	{	// general case
		p = (int *) paintbuffer;
		count = (endtime - s_paintedtime) * dma.channels;
		out_mask = dma.samples - 1;
		out_idx = s_paintedtime * dma.channels & out_mask;
		step = 3 - dma.channels;

		if (dma.samplebits == 16)
		{
			short *out = (short *) pbuf;
			while (count--)
			{
				val = *p >> 8;
				p+= step;
				if (val > 0x7fff)
					val = 0x7fff;
				else if (val < -32768)
					val = -32768;
				out[out_idx] = val;
				out_idx = (out_idx + 1) & out_mask;
			}
		}
		else if (dma.samplebits == 8)
		{
			unsigned char *out = (unsigned char *) pbuf;
			while (count--)
			{
				val = *p >> 8;
				p+= step;
				if (val > 0x7fff)
					val = 0x7fff;
				else if (val < -32768)
					val = -32768;
				out[out_idx] = (val>>8) + 128;
				out_idx = (out_idx + 1) & out_mask;
			}
		}
	}
}

/*
===============================================================================

CHANNEL MIXING

===============================================================================
*/

void S_PaintChannelFrom8( channel_t *ch, const sfx_t *sc, int count, int sampleOffset, int bufferOffset ) {
	int						data;
	int						leftvol, rightvol;
	int						i;
	signed char				*samples;
	portable_samplepair_t	*samp;

	leftvol = ch->leftvol*snd_vol;
	rightvol = ch->rightvol*snd_vol;
	samples = ( signed char * )sc->data + sampleOffset;
	samp = &paintbuffer[ bufferOffset ];

#ifdef ALICE_VITA
	i = VitaMix8( (int *)samp, samples, count, leftvol, rightvol );
	samples += i;
	samp += i;
	count -= i;
#endif
	while ( count & 3 ) {
		data = *samples;
		samp->left += data * leftvol;
		samp->right += data * rightvol;
		samples++;
		samp++;
		count--;
	}

	for ( i = 0; i < count; i += 4 ) {
		data = samples[i];
		samp[i].left += data * leftvol;
		samp[i].right += data * rightvol;
		data = samples[i+1];
		samp[i+1].left += data * leftvol;
		samp[i+1].right += data * rightvol;
		data = samples[i+2];
		samp[i+2].left += data * leftvol;
		samp[i+2].right += data * rightvol;
		data = samples[i+3];
		samp[i+3].left += data * leftvol;
		samp[i+3].right += data * rightvol;
	}
}

void S_PaintChannelFrom16( channel_t *ch, const sfx_t *sc, int count, int sampleOffset, int bufferOffset ) {
	int						data;
	int						leftvol, rightvol;
	int						i;
	short					*samples;
	portable_samplepair_t	*samp;

	leftvol = ch->leftvol*snd_vol;
	rightvol = ch->rightvol*snd_vol;
	samples = ( short * )sc->data + sampleOffset;
	samp = &paintbuffer[ bufferOffset ];

#ifdef ALICE_VITA
	i = VitaMix16( (int *)samp, samples, count, leftvol, rightvol );
	samples += i;
	samp += i;
	count -= i;
#endif
	while ( count & 3 ) {
		data = *samples;
		samp->left += (data * leftvol)>>8;
		samp->right += (data * rightvol)>>8;
		samples++;
		samp++;
		count--;
	}

	for ( i = 0; i < count; i += 4 ) {
		data = samples[i];
		samp[i].left += (data * leftvol)>>8;
		samp[i].right += (data * rightvol)>>8;
		data = samples[i+1];
		samp[i+1].left += (data * leftvol)>>8;
		samp[i+1].right += (data * rightvol)>>8;
		data = samples[i+2];
		samp[i+2].left += (data * leftvol)>>8;
		samp[i+2].right += (data * rightvol)>>8;
		data = samples[i+3];
		samp[i+3].left += (data * leftvol)>>8;
		samp[i+3].right += (data * rightvol)>>8;
	}
}

#ifdef ALICE_VITA_VERIFY_MIX
#include "../../vita/pcm_verify.h"
#endif

/*
===================
S_PaintChannels
===================
*/
void S_PaintChannels( int endtime ) {
	int 	i;
	int 	end;
	channel_t *ch;
	sfx_t	*sc;
	int		ltime, count;
	int		sampleOffset;

#ifdef ALICE_VITA_VERIFY_MIX
	VerifyVitaPCM();
#endif
	snd_vol = s_volume->value*256;
#ifdef ALICE_VITA
	if ( VitaQueueWindow( s_paintedtime, endtime ) ) {
		s_paintedtime = endtime;
		return;
	}
#endif

//Com_Printf ("%i to %i\n", s_paintedtime, endtime);
	while ( s_paintedtime < endtime ) {
		// if paintbuffer is smaller than DMA buffer
		// we may need to fill it multiple times
		end = endtime;
		if ( endtime - s_paintedtime > PAINTBUFFER_SIZE ) {
			end = s_paintedtime + PAINTBUFFER_SIZE;
		}

		// clear the paint buffer to either music or zeros
		if ( s_rawend < s_paintedtime ) {
			if ( s_rawend ) {
				Com_DPrintf( "background sound underrun\n" );
			}
			memset( paintbuffer, 0, (end - s_paintedtime) * sizeof(portable_samplepair_t) );
		} else {
			// copy from the streaming sound source
			int		s;
			int		stop;

			stop = (end < s_rawend) ? end : s_rawend;

			for ( i = s_paintedtime ; i < stop ; i++ ) {
				s = i&(MAX_RAW_SAMPLES-1);
				paintbuffer[i-s_paintedtime] = s_rawsamples[s];
			}
//		if (i != end)
//			Com_Printf ("partial stream\n");
//		else
//			Com_Printf ("full stream\n");
			for ( ; i < end ; i++ ) {
				paintbuffer[i-s_paintedtime].left =
				paintbuffer[i-s_paintedtime].right = 0;
			}
		}

		// paint in the channels.
		ch = s_channels;
		for ( i = 0; i < MAX_CHANNELS ; i++, ch++ ) {
			if ( !ch->sfx || (!ch->leftvol && !ch->rightvol ) ) {
				continue;
			}

			ltime = s_paintedtime;
			sc = ch->sfx;

			do {
				if ( ch->loopSound ) {
					sampleOffset = ltime % sc->soundLength;
				} else {
					sampleOffset = ltime - ch->startSample;
				}

				count = end - ltime;
				if ( sampleOffset + count > sc->soundLength ) {
					count = sc->soundLength - sampleOffset;
				}

				if ( count > 0 ) {
#ifdef ALICE_VITA
					if ( sc->nativeRate && sc->nativeRate != dma.speed ) {
						VitaPaintChannelResampled( ch, sc, count, sampleOffset, ltime - s_paintedtime );
					} else
#endif
					if ( sc->width == 1 ) {
						S_PaintChannelFrom8( ch, sc, count, sampleOffset, ltime - s_paintedtime );
					} else {
						S_PaintChannelFrom16( ch, sc, count, sampleOffset, ltime - s_paintedtime );
					}
					ltime += count;
				}
			} while ( ltime < end && ch->loopSound );
		}

		// transfer out according to DMA format
		S_TransferPaintBuffer( end );
		s_paintedtime = end;
	}
}
