// SPDX-License-Identifier: GPL-2.0-only
// Exercise the real lip registry with synthetic, read-only sidecars.
#define ALICE_VITA 1
#include <assert.h>
#include <strings.h>
#include "../src/qcommon/lip.c"

int s_registrationSequence = 1;
static int reads, releases;
static const char *available;
static char script[] = "1.25 2 17 251";

int FS_ReadFileEx( const char *path, void **out, qboolean quiet ) {
	assert( quiet );
	++reads;
	if ( available && !strcmp( path, available ) ) {
		*out = script;
		return sizeof( script ) - 1;
	}
	*out = NULL;
	return -1;
}

void FS_FreeFile( void *block ) {
	assert( block == script );
	++releases;
}

int Q_stricmp( const char *a, const char *b ) { return strcasecmp( a, b ); }
void Com_DPrintf( const char *fmt, ... ) { (void)fmt; assert( 0 ); }
const char *COM_GetToken( const char **text, qboolean crossline ) {
	static char token[32];
	int n = 0;
	assert( crossline );
	assert( sscanf( *text, "%31s%n", token, &n ) == 1 );
	*text += n;
	return token;
}

int main( void ) {
	int n = 99;
	assert( get_lip_length( "npc/a.wav" ) == -1 );
	assert( !get_lip_amplitudes( "npc/a.wav", &n ) && !n );
	assert( reads == 1 && !num_lip_infos && !current_lip_info );
	available = "npc/a.lip";
	++s_registrationSequence;
	assert( get_lip_length( "npc/a.wav" ) == 1.25f );
	byte *live = get_lip_amplitudes( "npc/a.wav", &n );
	assert( live && n == 2 && reads == 2 && releases == 1 );
	// Fill the whole negative cache multiple times, with collisions.
	for ( int i = 0; i < 2048; ++i ) {
		char key[MAX_QPATH];
		snprintf( key, sizeof( key ), "guard/%d.wav", i );
		assert( load_lip_info( key ) == -1 );
		assert( !get_lip_amplitudes( key, &n ) && !n );
	}
	assert( reads == 2050 && current_lip_info == 1 && num_lip_infos == 1 );
	assert( get_lip_amplitudes( "npc/a.wav", &n ) == live && n == 2 );
	assert( live[0] == 17 && live[1] == 251 );
	// Miss a name sharing the hash with another real sidecar.
	char path[MAX_QPATH];
	for ( int i = 0; ; ++i ) {
		assert( i < 8192 );
		snprintf( path, sizeof( path ), "guard/shout%d.lip", i );
		if ( VitaLipSlot( path ) == VitaLipSlot( "guard/2047.lip" ) ) break;
	}
	available = path;
	char name[MAX_QPATH];
	strcpy( name, path );
	strcpy( name + strlen( name ) - 4, ".wav" );
	assert( get_lip_length( name ) == 1.25f );
	assert( reads == 2051 && releases == 2 );
	puts( "Lip sidecar misses preserve active dialogue and expire on registration" );
	return 0;
}
