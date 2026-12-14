#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include "server.h"
#include "client.h"

_Static_assert( sizeof( void * ) == 4 && sizeof( qboolean ) == 4, "PC module ABI" );

static int report( const char *message, int result ) {
	sceIoMkdir( "ux0:data", 0777 );
	int fd = sceIoOpen( "ux0:data/avprobe01.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666 );
	if ( fd < 0 )
		return 1;
	int len = strlen( message );
	int written = sceIoWrite( fd, message, len );
	sceIoClose( fd );
	return written == len ? result : 1;
}

int main( void ) {
	static game_import_t imports;
	report( "Entered main\n", 0 );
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
	return report( "PASS: game and client export tables, two cycles\n", 0 );
}
