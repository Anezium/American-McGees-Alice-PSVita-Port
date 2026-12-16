#include "snd_local.h"

typedef struct {
	int			format;
	int			rate;
	int			width;
	int			channels;
	int			samples;
	int			dataofs;		// chunk starts this many bytes from file start
} wavinfo_t;

byte	*data_p;
static	byte 	*iff_end;
static	byte 	*last_chunk;
static	byte 	*iff_data;
static	int 	iff_chunk_len;

static unsigned short GetLittleShort(void)
{
	unsigned short val = 0;
	val = *data_p;
	val = val + (*(data_p+1)<<8);
	data_p += 2;
	return val;
}

static int GetLittleLong(void)
{
	int val = 0;
	val = *data_p;
	val = val + (*(data_p+1)<<8);
	val = val + (*(data_p+2)<<16);
	val = val + (*(data_p+3)<<24);
	data_p += 4;
	return val;
}

void FindNextChunk(char *name)
{
	while (1)
	{
		data_p=last_chunk;

		if (data_p >= iff_end)
		{	// didn't find the chunk
			data_p = NULL;
			return;
		}

		data_p += 4;
		iff_chunk_len = GetLittleLong();
		if (iff_chunk_len < 0)
		{
			data_p = NULL;
			return;
		}
		data_p -= 8;
		last_chunk = data_p + 8 + ( (iff_chunk_len + 1) & ~1 );
		if (!strncmp((char *)data_p, name, 4))
			return;
	}
}

void FindChunk(char *name)
{
	last_chunk = iff_data;
	FindNextChunk (name);
}

void DumpChunks(void)
{
	char	str[5];

	str[4] = 0;
	data_p=iff_data;
	do
	{
		memcpy (str, data_p, 4);
		data_p += 4;
		iff_chunk_len = GetLittleLong();
		Com_Printf ("0x%x : %s (%d)\n", (int)(data_p - 4), str, iff_chunk_len);
		data_p += (iff_chunk_len + 1) & ~1;
	} while (data_p < iff_end);
}

/*
============
GetWavinfo
============
*/
wavinfo_t GetWavinfo (char *name, byte *wav, int wavlength)
{
	wavinfo_t	info;
	int		samples;

	memset (&info, 0, sizeof(info));

	if (!wav)
		return info;

	iff_data = wav;
	iff_end = wav + wavlength;

// find "RIFF" chunk
	FindChunk("RIFF");
	if (!(data_p && !strncmp((char *)data_p+8, "WAVE", 4)))
	{
		Com_Printf("Missing RIFF/WAVE chunks\n");
		return info;
	}

// get "fmt " chunk
	iff_data = data_p + 12;
// DumpChunks ();

	FindChunk("fmt ");
	if (!data_p)
	{
		Com_Printf("Missing fmt chunk\n");
		return info;
	}
	data_p += 8;
	info.format = (short)GetLittleShort();
	info.channels = (short)GetLittleShort();
	info.rate = GetLittleLong();
	data_p += 4+2;
	info.width = (short)GetLittleShort() / 8;

	if (info.format != 1)
	{
		Com_Printf("Microsoft PCM format only\n");
		return info;
	}

	if (info.width < 1)
	{
		Com_Printf("Bad sample width\n");
		return info;
	}

// find data chunk
	FindChunk("data");
	if (!data_p)
	{
		Com_Printf("Missing data chunk\n");
		return info;
	}

	data_p += 4;
	samples = GetLittleLong () / info.width;

	if (info.samples)
	{
		if (samples < info.samples)
			Com_Error (ERR_DROP, "Sound %s has a bad loop length", name);
	}
	else
		info.samples = samples;

	info.dataofs = data_p - wav;

	return info;
}

/*
================
ResampleSfx

resample / decimate to the current source rate
================
*/
void ResampleSfx (sfx_t *sfx, int inrate, int inwidth, byte *data)
{
	int		outcount;
	int		srcsample;
	float	stepscale;
	int		i;
	int		sample, samplefrac, fracstep;

	stepscale = (float)inrate / dma.speed;	// this is usually 0.5, 1, or 2

	outcount = sfx->soundLength / stepscale;
	sfx->soundLength = outcount;

	if (s_loadas8bit->integer)
		sfx->width = 1;
	else
		sfx->width = inwidth;

	if (stepscale == 1 && inwidth == 1 && sfx->width == 1)
	{
		for (i=0 ; i<outcount ; i++)
			((signed char *)sfx->data)[i]
			= (int)( (unsigned char)(data[i]) - 128);
	}
	else
	{
		samplefrac = 0;
		fracstep = stepscale*256;
		for (i=0 ; i<outcount ; i++)
		{
			srcsample = samplefrac >> 8;
			samplefrac += fracstep;
			if (inwidth == 2)
				sample = LittleShort ( ((short *)data)[srcsample] );
			else
				sample = (int)( (unsigned char)(data[srcsample]) - 128) << 8;
			if (sfx->width == 2)
				((short *)sfx->data)[i] = sample;
			else
				((signed char *)sfx->data)[i] = sample >> 8;
		}
	}
}

typedef struct {
	char	riff[ 4 ];
	int		riffSize;
	char	wave[ 4 ];
	char	fmt[ 4 ];
	int		fmtSize;
	short	format;
	short	channels;
	int		rate;
	int		bytesPerSec;
	short	blockAlign;
	short	bitsPerSample;
	char	data[ 4 ];
	int		dataSize;
} wavheader_t;

void ResampleWAV( sfx_t *sfx, wavinfo_t *info )
{
	byte		*oldData;
	byte		*src;
	wavheader_t	*hdr;
	byte		*dst;
	int			i;
	int			dataSize;

	oldData = ( byte * )sfx->data;
	src = oldData + info->dataofs;
	sfx->width = 1;
	{
		int size = sfx->soundLength + info->dataofs;

		hdr = ( wavheader_t * )Z_TagMalloc( size, TAG_SOUND );
	}
	memcpy( hdr, oldData, info->dataofs );
	hdr->bytesPerSec = hdr->rate;
	hdr->bitsPerSample = 8;
	hdr->blockAlign = 1;
	sfx->data = hdr;
	dataSize = hdr->dataSize;
	hdr->riffSize += dataSize / 2 - dataSize;
	hdr->dataSize = dataSize / 2;
	i = 0;
	dst = ( byte * )sfx->data + info->dataofs;
	for ( ; i < info->samples; i++ ) {
		dst[i] = ( ( ( unsigned short * )src )[i] >> 8 ) - 128;
	}
	Z_Free( oldData );
}

qboolean S_LoadMP3( const char *name, sfx_t *sfx )
{
	fileHandle_t	f;
	int				len;
	void			*buffer;

	if ( USE_MILES ) {
		len = FS_FOpenFileRead( name, &f, qfalse, qtrue );
		if ( len <= 0 ) {
			if ( f ) {
				FS_FCloseFile( f );
			}
			return qfalse;
		}

		buffer = Z_TagMalloc( len, TAG_SOUND );
		sfx->data = buffer;
		sfx->soundLength = len;
		sfx->width = 1;
		FS_Read( buffer, len, f );
		FS_FCloseFile( f );
		return qtrue;
	}

	return qfalse;
}

qboolean S_LoadSound( const char *name, sfx_t *sfx )
{
	byte		*data;
	wavinfo_t	info;
	int			size;
	fileHandle_t	f;
#ifndef ALICE_VITA
	float		stepscale;
	int			outcount;
#endif

	// player specific sounds are never directly loaded
	if ( name[0] == '*' ) {
		return qfalse;
	}

	if ( USE_MILES ) {
		CL_UpdateLoadingScreen();
		if ( strstr( name, ".mp3" ) ) {
			return S_LoadMP3( name, sfx );
		}

		size = FS_FOpenFileRead( name, &f, qfalse, qtrue );
		CL_UpdateLoadingScreen();
		if ( size <= 0 ) {
			if ( f ) {
				FS_FCloseFile( f );
			}
			return qfalse;
		}

		sfx->data = Z_TagMalloc( size, TAG_SOUND );
		CL_UpdateLoadingScreen();
		FS_Read( sfx->data, size, f );
		CL_UpdateLoadingScreen();
		FS_FCloseFile( f );
		CL_UpdateLoadingScreen();

		info = GetWavinfo( sfx->soundName, sfx->data, size );
		if ( info.channels != 1 ) {
			Com_Printf( "%s is a stereo wav file\n", sfx->soundName );
			Z_Free( sfx->data );
			sfx->data = NULL;
		} else {
			sfx->soundLength = info.samples;
			sfx->width = info.width;
			if ( s_loadas8bit->integer && info.width == 2 ) {
				ResampleWAV( sfx, &info );
			}

			sfx->duration = ( float )info.samples / info.rate * 1000.0;
			return qtrue;
		}
	} else {
		size = FS_ReadFile( name, ( void ** )&data );
		if ( !data ) {
			return qfalse;
		}

		info = GetWavinfo( sfx->soundName, data, size );
		if ( info.channels != 1 ) {
			Com_Printf( "%s is a stereo wav file\n", sfx->soundName );
			FS_FreeFile( data );
		} else {
#ifdef ALICE_VITA
			int availSamples = ( size > info.dataofs && info.width > 0 )
				? ( size - info.dataofs ) / info.width
				: 0;
			int nativeSamples = info.samples;
			if ( nativeSamples > availSamples ) {
				nativeSamples = availSamples;
			}
			if ( nativeSamples <= 0 || info.rate <= 0 || ( info.width != 1 && info.width != 2 ) ) {
				FS_FreeFile( data );
				return qfalse;
			}
			int outWidth = s_loadas8bit->integer ? 1 : info.width;
			int64_t outSamples = ( (int64_t)nativeSamples * dma.speed + info.rate / 2 ) / info.rate;
			if ( outSamples <= 0 ) outSamples = 1;
			if ( outSamples > 0x7fffffff ) outSamples = 0x7fffffff;

			int nativeBytes = nativeSamples * outWidth;
			sfx->data = Z_TagMalloc( nativeBytes, TAG_SOUND );
			byte *src = data + info.dataofs;
			if ( info.width == 2 && outWidth == 2 ) {
				memcpy( sfx->data, src, nativeBytes );
			} else if ( info.width == 1 && outWidth == 1 ) {
				signed char *dst = (signed char *)sfx->data;
				for ( int i = 0; i < nativeSamples; ++i ) {
					dst[i] = (signed char)( (int)src[i] - 128 );
				}
			} else if ( info.width == 2 && outWidth == 1 ) {
				signed char *dst = (signed char *)sfx->data;
				const short *src16 = (const short *)src;
				for ( int i = 0; i < nativeSamples; ++i ) {
					dst[i] = (signed char)( LittleShort( src16[i] ) >> 8 );
				}
			} else {
				short *dst16 = (short *)sfx->data;
				for ( int i = 0; i < nativeSamples; ++i ) {
					dst16[i] = (short)( ( (int)src[i] - 128 ) << 8 );
				}
			}
			sfx->soundLength = (int)outSamples;
			sfx->width = outWidth;
			sfx->nativeRate = info.rate;
			sfx->nativeLength = nativeSamples;
			sfx->duration = (float)nativeSamples / (float)info.rate * 1000.0f;
			FS_FreeFile( data );

			return qtrue;
#else
			stepscale = ( float )info.rate / dma.speed;
			outcount = info.samples / stepscale;
			if ( !s_loadas8bit->integer ) {
				outcount *= info.width * info.channels;
			} else {
				outcount *= info.channels;
			}

			sfx->soundLength = info.samples;
			sfx->width = info.width;
			sfx->data = Z_TagMalloc( outcount, TAG_SOUND );
			ResampleSfx( sfx, info.rate, sfx->width, data + info.dataofs );
			FS_FreeFile( data );

			return qtrue;
#endif
		}
	}

	return qfalse;
}
