#include "q_shared.h"
#include "qcommon.h"

#define	MAX_LIP_INFOS		64
#define	MAX_LIP_AMPLITUDES	512

typedef struct {
	char	name[MAX_QPATH];
	float	length;
	int		number_of_amplitudes;
	byte	amplitudes[MAX_LIP_AMPLITUDES];
} lip_info_t;

static lip_info_t	lip_infos[MAX_LIP_INFOS];
static int			num_lip_infos;
static int			current_lip_info;

#ifdef ALICE_VITA
// Ambient voices (e.g. card guards) frequently have no lip sidecar.
// Cache misses separately. Never advance the positive ring, whose rows
// can still be in use by live speech. Only reuse within this sound load.
extern int s_registrationSequence;
typedef struct {
	char path[MAX_QPATH];
	int registration;
} vita_lip_miss_t;

static vita_lip_miss_t *VitaLipSlot( const char *path ) {
	static vita_lip_miss_t table[128];
	unsigned hash = 5381;
	for ( const unsigned char *p = (const unsigned char *)path; *p; ++p )
		hash = ( hash * 33u ) ^ *p;
	return &table[hash & 127u];
}
#endif

int load_lip_info( const char *name ) {
	int			index;
	lip_info_t	*info;
	const char	*text;
	byte		*buf;
	char		filename[256];
	char		token[MAX_TOKEN_CHARS];
	int			i;

	if ( strlen( name ) < 4 || strlen( name ) >= MAX_QPATH ) {
		return -1;
	}

	info = &lip_infos[current_lip_info];
	index = current_lip_info;

	memcpy( filename, name, strlen( name ) - 4 );
	filename[strlen( name ) - 4] = 0;
	strcat( filename, ".lip" );

#ifdef ALICE_VITA
	vita_lip_miss_t *miss = VitaLipSlot( filename );
	if ( miss->registration == s_registrationSequence && !strcmp( miss->path, filename ) )
		return -1;
#endif
	FS_ReadFileEx( filename, ( void ** )&buf, qtrue );
	if ( !buf ) {
#ifdef ALICE_VITA
		// The four-byte extension replaces exactly four bytes of name.
		strcpy( miss->path, filename );
		miss->registration = s_registrationSequence;
#endif
		return -1;
	}
	text = ( const char * )buf;

	strcpy( info->name, name );
	strcpy( token, COM_GetToken( &text, qtrue ) );
	info->length = atof( token );
	strcpy( token, COM_GetToken( &text, qtrue ) );
	info->number_of_amplitudes = atoi( token );
	if ( info->number_of_amplitudes > MAX_LIP_AMPLITUDES ) {
		Com_DPrintf( "Too many lip sync amplitudes in %s\n", name );
		info->name[0] = 0;
		return -1;
	}

	for ( i = 0; i < info->number_of_amplitudes; i++ ) {
		strcpy( token, COM_GetToken( &text, qtrue ) );
		info->amplitudes[i] = atoi( token );
	}

	FS_FreeFile( buf );

	current_lip_info++;
	if ( current_lip_info >= MAX_LIP_INFOS ) {
		current_lip_info = 0;
	}
	if ( num_lip_infos < MAX_LIP_INFOS ) {
		num_lip_infos++;
	}

	return index;
}

float get_lip_length( const char *name ) {
	int		i;
	int		index;

	for ( i = 0; i < num_lip_infos; i++ ) {
		if ( !Q_stricmp( name, lip_infos[i].name ) ) {
			return lip_infos[i].length;
		}
	}

	index = load_lip_info( name );
	if ( index != -1 ) {
		return lip_infos[index].length;
	}
	return -1;
}

byte *get_lip_amplitudes( const char *name, int *number_of_amplitudes ) {
	int		i;
	int		index;

	for ( i = 0; i < num_lip_infos; i++ ) {
		if ( !Q_stricmp( name, lip_infos[i].name ) ) {
			*number_of_amplitudes = lip_infos[i].number_of_amplitudes;
			return lip_infos[i].amplitudes;
		}
	}

	index = load_lip_info( name );
	if ( index != -1 ) {
		*number_of_amplitudes = lip_infos[index].number_of_amplitudes;
		return lip_infos[index].amplitudes;
	}
	*number_of_amplitudes = 0;
	return NULL;
}
