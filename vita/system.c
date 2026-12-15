#include <limits.h>
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "q_shared.h"
#include "qcommon.h"

int Sys_Milliseconds( void ) {
	return (int)( sceKernelGetProcessTimeWide() / 1000 );
}

void Sys_Sleep( int msec ) {
	while ( msec > 0 ) {
		int chunk = msec > 1000 ? 1000 : msec;
		sceKernelDelayThread( chunk * 1000 );
		msec -= chunk;
	}
}

char *Sys_DefaultBasePath( void ) {
	static char base[] = VITA_DATA_DIR;
	return base;
}

char *Sys_DefaultCDPath( void ) {
	static char none[] = "";
	static char shared[] = "ux0:data/alice";
	SceIoStat status;
	// Prefer a standalone installation. The existing port's base archives
	// may be reused without duplicating them, copying files or opening saves.
	if ( sceIoGetstat( VITA_DATA_DIR "/base/pak0.pk3", &status ) < 0 &&
	     sceIoGetstat( "ux0:data/alice/base/pak0.pk3", &status ) >= 0 )
		return shared;
	return none;
}

void Sys_Mkdir( const char *path ) {
	sceIoMkdir( path, 0777 );
}

void Sys_FreeFileList( char **list ) {
	if ( !list )
		return;
	for ( int i = 0; list[i]; ++i )
		free( list[i] );
	free( list );
}

char **Sys_ListFiles( const char *directory, const char *extension, int *numfiles ) {
	// With no explicit extension the PC menu passes a search pattern such
	// as "save/*.ssv". sceIoDopen requires the directory alone.
	char parent[MAX_OSPATH];
	*numfiles = 0;
	if ( !extension || !*extension ) {
		const char *leaf = strrchr( directory, '/' );
		if ( leaf && leaf[1] == '*' && ( !leaf[2] || leaf[2] == '.' ) ) {
			size_t n = leaf - directory;
			if ( !n || n >= sizeof( parent ) )
				return NULL;
			memcpy( parent, directory, n );
			parent[n] = 0;
			extension = leaf + 2;
			directory = parent;
		}
	}
	const int directories = extension && !strcmp( extension, "/" );
	const size_t suffix = directories || !extension ? 0 : strlen( extension );
	char **list = NULL;
	int count = 0, capacity = 0;
	SceIoDirent entry;
	SceUID fd = sceIoDopen( directory );
	if ( fd < 0 )
		return NULL;

	while ( count < 4095 ) {
		memset( &entry, 0, sizeof( entry ) );
		int result = sceIoDread( fd, &entry );
		if ( result < 0 )
			goto failed;
		if ( !result )
			break;
		const char *name = entry.d_name;
		size_t length = strlen( name );
		if ( !strcmp( name, "." ) || !strcmp( name, ".." ) ||
		     directories != SCE_S_ISDIR( entry.d_stat.st_mode ) )
			continue;
		if ( suffix && ( length < suffix || strcasecmp( name + length - suffix, extension ) ) )
			continue;
		if ( count == capacity ) {
			capacity = capacity ? capacity * 2 : 16;
			char **larger = realloc( list, ( capacity + 1 ) * sizeof( *list ) );
			if ( !larger )
				goto failed;
			list = larger;
		}
		list[count] = strdup( name );
		if ( !list[count] )
			goto failed;
		list[++count] = NULL;
	}
	sceIoDclose( fd );
	*numfiles = count;
	return list;

failed:
	sceIoDclose( fd );
	Sys_FreeFileList( list );
	return NULL;
}

// The PC interface also uses synchronous FS_Read and returns bytes, not items.
void Sys_BeginStreamedFile( fileHandle_t file, int readAhead ) {}
void Sys_EndStreamedFile( fileHandle_t file ) {}

int Sys_StreamedRead( void *buffer, int size, int count, fileHandle_t file ) {
	if ( size <= 0 || count <= 0 || size > INT_MAX / count )
		return 0;
	return FS_Read( buffer, size * count, file );
}
