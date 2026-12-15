#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include "server.h"
#include "client.h"
#include "gxm/pack.h"
#include "tr_vita_face.h"
#include "pad.h"

_Static_assert( sizeof( void * ) == 4 && sizeof( qboolean ) == 4, "PC module ABI" );

// The ABI probe does not link the engine's memory file implementation.
unsigned char *FS_VitaBeginLevel( fileHandle_t h, unsigned *available ) {
	(void)h;
	*available = 0;
	return NULL;
}

// The module ABI probe links the client without the renderer.
void R_VitaBeginWorld( const refdef_t *view, const byte *areas ) { (void)view; (void)areas; }
int RB_VitaFinishWorld( void ) { return 0; }

extern int *snd_p, snd_linear_count;
extern short *snd_out;
extern void S_WriteLinearBlastStereo16( void );

static int report( const char *message, int result ) {
	int fd = sceIoOpen( "ux0:data/avprobe01.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666 );
	if ( fd < 0 )
		return 1;
	int len = strlen( message );
	int written = sceIoWrite( fd, message, len );
	sceIoClose( fd );
	return written == len ? result : 1;
}

static int platform_checks( void ) {
	int start = Sys_Milliseconds();
	Sys_Sleep( 3 );
	if ( Sys_Milliseconds() <= start )
		return report( "Clock did not advance\n", 5 );
	if ( strcmp( Sys_DefaultBasePath(), VITA_DATA_DIR ) ||
	     strcmp( Com_GetMyGamesPath(), VITA_DATA_DIR "/" ) )
		return report( "Invalid data root\n", 6 );
	int count;
	char **files = Sys_ListFiles( "app0:sce_sys", ".SFO", &count );
	int valid = count == 1 && !strcmp( files[0], "param.sfo" ) && !files[1];
	Sys_FreeFileList( files );
	if ( !valid )
		return report( "SFO lookup failed\n", 7 );
	files = Sys_ListFiles( "app0:sce_sys/*.sfo", "", &count );
	valid = count == 1 && !strcmp( files[0], "param.sfo" ) && !files[1];
	Sys_FreeFileList( files );
	if ( !valid )
		return report( "Save pattern lookup failed\n", 18 );
	files = Sys_ListFiles( "app0:", "/", &count );
	valid = 0;
	for ( int i = 0; i < count; ++i )
		valid |= !strcmp( files[i], "sce_sys" );
	Sys_FreeFileList( files );
	if ( !valid )
		return report( "Directory lookup failed\n", 8 );
	return 0;
}

static int engine_checks( void ) {
	int axis[2];
	if ( vita_stick( 128, 104, 16256, axis ) != 0 || axis[0] || axis[1] ||
	     vita_stick( 128, 0, 16256, axis ) != 1 || axis[0] || axis[1] != -16256 ||
	     vita_stick( 255, 255, 32767, axis ) != 1 || axis[0] != axis[1] || axis[0] != 23170 ||
	     vita_stick( 192, 128, 16256, axis ) >= .65f || axis[0] <= 0 || axis[1] )
		return report( "Vita stick mapping failed\n", 17 );
	uint32_t inputs[35];
	uint16_t indices[36];
	uint32_t rebased[36];
	for ( unsigned n = 1; n <= 35; ++n ) {
		for ( unsigned i = 0; i < n; ++i ) inputs[i] = i * 31;
		rebased[n] = 0xfedcbau;
		R_VitaFaceIndices( rebased, inputs, n, 137 );
		if ( rebased[n] != 0xfedcbau ) return report( "ARM face tail failed\n", 18 );
		for ( unsigned i = 0; i < n; ++i )
			if ( rebased[i] != inputs[i] + 137 ) return report( "ARM face index failed\n", 19 );
		indices[n] = 0xabcd;
		stream_indices( indices, inputs, n );
		if ( indices[n] != 0xabcd || highest_index( inputs, n ) != (n - 1) * 31 )
			return report( "ARM index tail failed\n", 13 );
		for ( unsigned i = 0; i < n; ++i )
			if ( indices[i] != inputs[i] ) return report( "ARM index copy failed\n", 14 );
		inputs[n / 2] = UINT32_MAX;
		if ( highest_index( inputs, n ) != UINT32_MAX ) return report( "ARM index bound failed\n", 15 );
	}
	uint8_t attrib[192];
	float face[9][8], pos[9][4], normal[9][4], uv[9][2][2];
	unsigned char colors[9][4];
	int lights[9];
	for ( unsigned i = 0; i < sizeof( face ); ++i ) ((unsigned char *)face)[i] = i * 117;
	const float faceAxis[3] = { -0.5f, 0.6f, -0.75f };
	for ( unsigned pass = 0; pass < 4; ++pass ) {
		memset( normal, 0, sizeof( normal ) );
		memset( lights, 0, sizeof( lights ) );
		R_VitaFaceVertices( 9, face[0], pass & 1 ? faceAxis : NULL, pos, normal, uv, colors,
		                    pass & 2 ? NULL : lights, 17 );
		for ( unsigned j = 0; j < 9; ++j ) {
			if ( memcmp( pos[j], face[j], 12 ) || memcmp( uv[j], &face[j][3], 16 ) ||
			     memcmp( colors[j], &face[j][7], 4 ) || lights[j] != (pass & 2 ? 0 : 17) ||
			     (pass & 1 ? memcmp( normal[j], faceAxis, 12 ) : normal[j][0] != 0) )
				return report( "ARM face attributes failed\n", 20 );
		}
	}
	Vertex out[9];
	uint8_t paint[9*PAINT_BYTES+1];
	for ( unsigned i = 0; i < sizeof(attrib); ++i ) attrib[i] = 1 + i * 7;
	for ( unsigned mask = 0; mask < 16; ++mask ) {
		unsigned ps = mask & 1 ? 16 : 12, cs = mask & 2 ? 4 : 0;
		unsigned us = mask & 4 ? 8 : 0, ls = mask & 8 ? 16 : 0;
		stream_vertices( out, 9, attrib, ps, ps == 16, attrib+1, cs, attrib+2, us, attrib+4, ls );
		paint[9*PAINT_BYTES] = 0xad;
		stream_paint( paint, 9, attrib, ps, ps == 16, attrib+1, cs, attrib+2, us );
		for ( unsigned i = 0; i < 9; ++i )
			if ( memcmp( paint + PAINT_BYTES*i, &out[i], PAINT_BYTES ) || paint[9*PAINT_BYTES] != 0xad )
				return report( "ARM paint layout failed\n", 21 );
		stream_paint( paint, 9, attrib, ps, ps == 16, attrib+4, 4, attrib+2, 16 );
		for ( unsigned i = 0; i < 9; ++i )
			if ( memcmp( paint + PAINT_BYTES*i, attrib + i*ps, 12 ) ||
			     memcmp( paint + PAINT_BYTES*i + 12, attrib + 4 + i*4, 4 ) ||
			     memcmp( paint + PAINT_BYTES*i + 16, attrib + 2 + i*16, 8 ) || paint[9*PAINT_BYTES] != 0xad )
				return report( "ARM paint attributes failed\n", 22 );
		for ( unsigned i = 0; i < 9; ++i )
			if ( memcmp( out[i].xyz, attrib + i*ps, 12 ) || memcmp( out[i].rgba, attrib+1 + i*cs, 4 ) ||
				 memcmp( out[i].uv[0], attrib+2 + i*us, 8 ) || memcmp( out[i].uv[1], attrib+4 + i*ls, 8 ) )
				return report( "ARM vertex layout failed\n", 16 );
	}
	vec3_t lo = { -1, -1, -1 }, hi = { 1, 1, 1 };
	cplane_t plane = { { -1, 2, -3 }, -6 };
	if ( BoxOnPlaneSide( lo, hi, &plane ) != 1 )
		return report( "Plane minimum failed\n", 9 );
	plane.dist = 6;
	if ( BoxOnPlaneSide( lo, hi, &plane ) != 3 )
		return report( "Plane boundary failed\n", 10 );
	plane.dist = 7;
	if ( BoxOnPlaneSide( lo, hi, &plane ) != 2 || !( fabsf( Q_rsqrt( 4 ) - 0.5f ) < 0.001f ) )
		return report( "ARM math failed\n", 11 );
	int samples[] = { -9000000, 9000000, -257, 512 };
	short output[4] = { 0 }, expected[] = { -32768, 32767, -2, 2 };
	snd_p = samples;
	snd_out = output;
	snd_linear_count = 4;
	S_WriteLinearBlastStereo16();
	snd_p = NULL;
	snd_out = NULL;
	snd_linear_count = 0;
	if ( memcmp( output, expected, sizeof( expected ) ) )
		return report( "Stereo conversion failed\n", 12 );
	return 0;
}

int main( void ) {
	static game_import_t imports;
	Sys_Mkdir( "ux0:data" );
	report( "Entered main\n", 0 );
	int result = platform_checks();
	if ( !result )
		result = engine_checks();
	if ( result )
		return result;
	// Inspect the tables only: Init needs a populated engine and game data.
	for ( int i = 0; i < 2; ++i ) {
		game_export_t *g = Sys_GetGameAPI( &imports );
		clientGameExport_t *cg = Sys_GetCGameAPI();
		if ( !g || g->apiversion != GAME_API_VERSION || !g->Init || !g->RunFrame ||
		     !g->Shutdown || !g->SpawnEntities || g->gentitySize < sizeof( gentity_t ) )
			return report( "Invalid game exports\n", 2 );
		if ( !cg || !cg->CG_Init || !cg->CG_Shutdown || !cg->CG_DrawActiveFrame || !cg->CG_Draw2D )
			return report( "Invalid client exports\n", 3 );
		if ( Sys_GetGameAPI( &imports ) || Sys_GetCGameAPI() )
			return report( "Duplicate module load\n", 4 );
		Sys_UnloadCGame();
		Sys_UnloadGame();
	}
	return report( "PASS: clock, files, math, PCM, game and client exports (two cycles)\n", 0 );
}
