#include "server.h"
#include "client.h"

extern game_export_t *GetGameAPI( game_import_t *imports );
extern clientGameExport_t *GetCGameAPI( void );

static game_export_t *game;
static clientGameExport_t *cgame;

void *Sys_GetGameAPI( void *imports ) {
	if ( !imports || game )
		return NULL;
	game = GetGameAPI( imports );
	return game;
}

void *Sys_GetCGameAPI( void ) {
	if ( cgame )
		return NULL;
	cgame = GetCGameAPI();
	return cgame;
}

// The engine calls the module shutdown hooks first. Static storage persists.
void Sys_UnloadGame( void ) {
	game = NULL;
}

void Sys_UnloadCGame( void ) {
	cgame = NULL;
}
