/*****************************************************************************
 * name:		files.c
 *
 * desc:		handle based filesystem for Quake III Arena
 *
 * $Archive: /MissionPack/code/qcommon/files.c $
 *
 *****************************************************************************/

#ifdef ALICE_VITA
#include "../../vita/save.h"
#include <psp2/appmgr.h>
#include <psp2/io/devctl.h>
#include <limits.h>
#include <time.h>
#else
#include <windows.h>
#include <io.h>
#include <direct.h>
#endif
#include <errno.h>
#include <sys/stat.h>

#include "q_shared.h"
#include "qcommon.h"
#include "unzip.h"
#ifdef ALICE_VITA
#include "fs_negcache.h"
#include "fs_vita_late.h"
static FsNegCache fs_vitaNegCache;
#endif

#define	MAX_FILE_HANDLES	8
#define	MAX_ZPATH			80
#define	MAX_SEARCH_PATHS	64
#define	FILE_HASH_SIZE		1024

typedef union qfile_gus {
	FILE*		o;
	unzFile		z;
} qfile_gut;

typedef struct qfile_us {
	qfile_gut	file;
	qboolean	unique;
} qfile_ut;

typedef struct {
	qfile_ut	handleFiles;
	qboolean	handleSync;
	int			baseOffset;
	int			fileSize;
	qboolean	zipFile;
	char		name[MAX_ZPATH];
	int			memoryFile;
	byte		*memoryBuffer;
	int			memoryPos;
	int			memoryLength;
	int			memorySize;
} fileHandleData_t;

static	char		fs_gamedir[MAX_OSPATH];	// this will be a single file name with no separators

static fileHandleData_t	fsh[MAX_FILE_HANDLES];

typedef struct fileInPack_s {
	char					name[MAX_ZPATH];		// name of the file
	int						len;
	unz_s					zfi;
	struct	fileInPack_s*	next;					// next file in the hash
} fileInPack_t;

typedef struct {
	char			pakFilename[MAX_OSPATH];	// c:\quake3\baseq3\pak0.pk3
	unzFile			handle;						// handle to zip file
	int				checksum;					// regular checksum
	int				numfiles;					// number of files in pk3
	fileInPack_t*	hashTable[FILE_HASH_SIZE];	// hash table
	fileInPack_t*	buildBuffer;				// buffer with the filenames etc.
} pack_t;

typedef struct {
	char		path[MAX_OSPATH];		// c:\quake3
	char		gamedir[MAX_OSPATH];	// baseq3
} directory_t;

typedef struct searchpath_s {
	struct searchpath_s *next;

	pack_t		*pack;		// only one of pack / dir will be non NULL
	directory_t	*dir;
} searchpath_t;

static	cvar_t		*fs_debug;
static	cvar_t		*fs_basepath;
static	cvar_t		*fs_cdpath;
static	cvar_t		*fs_copyfiles;
static	cvar_t		*fs_restrict;
static	cvar_t		*fs_remasteredmodels;
static	searchpath_t	*fs_searchpaths;
static	cvar_t		*fs_gamedirvar;
static	int			fs_readCount;					// total bytes read
static	int			fs_loadCount;					// total files read
static	int			fs_loadStack;					// total files in memory

cvar_t		*fs_mapdir;
cvar_t		*fs_filedir;

// never load anything from pk3 files that are not present at the server when pure
static	int			fs_numServerPaks;
static	int			fs_serverPaks[MAX_SEARCH_PATHS];				// checksums

static	char		fs_cachedFile[MAX_QPATH];
static	void		*fs_cachedFileBuffer;
static	int			fs_cachedFileLength;

static void FS_ResetMemoryFile( fileHandleData_t *fh, int value ) {
	fh->memoryFile = value;
	fh->memoryBuffer = NULL;
	fh->memoryPos = 0;
	fh->memoryLength = 0;
	fh->memorySize = 0;
}

#ifdef ALICE_VITA
enum { VITA_LEVEL_BYTES = 2 * 1024 * 1024 };

// The level writer owns this handle until close. Let it fill the same
// initial buffer as FS_WriteMemoryFile, without a second 1-2 MiB copy.
// Never expose disk files, existing data or a movable address twice.
byte *FS_VitaBeginLevel( fileHandle_t h, unsigned *available ) {
	*available = 0;
	if ( h <= 0 || h >= MAX_FILE_HANDLES ) return NULL;
	fileHandleData_t *fh = &fsh[h];
	if ( fh->memoryFile != 1 || fh->memoryBuffer || fh->memorySize ||
	     fh->memoryPos || fh->memoryLength || !strstr( fh->name, ".sav" ) )
		return NULL;
	byte *base = malloc( VITA_LEVEL_BYTES );
	if ( base ) {
		fh->memoryBuffer = base;
		*available = fh->memorySize = VITA_LEVEL_BYTES;
	}
	return base;
}
#endif

static void FS_WriteMemoryFile( fileHandleData_t *fh, const void *buffer, int len ) {
	int		grow;
	int		extend;

#ifdef ALICE_VITA
	// Commit the borrowed first page. It already occupies its final bytes.
	if ( buffer && buffer == fh->memoryBuffer && !fh->memoryPos && !fh->memoryLength &&
	     (unsigned)len <= (unsigned)fh->memorySize ) {
		fh->memoryLength = fh->memoryPos = len;
		return;
	}
#endif
	extend = fh->memoryPos - fh->memoryLength + len;
	grow = fh->memoryPos - fh->memorySize + len;
	if ( grow > 0 ) {
#ifdef ALICE_VITA
		int newSize = ( grow + fh->memorySize * 2 + 0x1fff ) & ~0xfff;
		// Avoid recopying the same archive at every power of two.
		if ( !fh->memorySize && newSize < VITA_LEVEL_BYTES && strstr( fh->name, ".sav" ) )
			newSize = VITA_LEVEL_BYTES;
		byte *next = realloc( fh->memoryBuffer, newSize );
		if ( !next ) {
			newSize = fh->memoryPos + len;
			next = realloc( fh->memoryBuffer, newSize );
		}
		if ( !next ) Com_Error( ERR_DROP, "Insufficient memory for save buffer" );
		fh->memoryBuffer = next;
		fh->memorySize = newSize;
#else
		fh->memorySize = ( grow + fh->memorySize * 2 + 0x1fff ) & ~0xfff;
		fh->memoryBuffer = realloc( fh->memoryBuffer, fh->memorySize );
#endif
	}
	if ( extend > 0 ) {
		fh->memoryLength += extend;
	}
#ifdef ALICE_VITA
	// Most records are individual ints or floats at unaligned offsets.
	if ( len == 4 ) memcpy( fh->memoryBuffer + fh->memoryPos, buffer, 4 );
	else
#endif
	memcpy( fh->memoryBuffer + fh->memoryPos, buffer, len );
	fh->memoryPos += len;
}

static int FS_SeekMemoryFile( int mode, fileHandleData_t *fh, int offset ) {
	int		base;

	base = 0;
	switch ( mode ) {
	case SEEK_SET:
		base = 0;
		break;
	case SEEK_CUR:
		base = fh->memoryPos;
		break;
	case SEEK_END:
		base = fh->memoryLength;
		break;
	}
	fh->memoryPos = base + offset;
	return 0;
}

/*
==============
FS_Initialized
==============
*/

qboolean FS_Initialized() {
	return (fs_searchpaths != NULL);
}

#ifdef ALICE_VITA
qboolean FS_VitaPacked( fileHandle_t file ) {
	return (qboolean)( file > 0 && file < MAX_FILE_HANDLES && fsh[file].zipFile );
}

void FS_VitaLateData( const char *map ) {
	vita_late_load( map );
}

byte *FS_VitaTakeLateData( const char *path, int *length ) {
	return vita_late_take( path, length );
}
#endif

/*
=================
FS_LoadStack
return load stack
=================
*/
int FS_LoadStack()
{
	return fs_loadStack;
}

/*
================
return a hash value for the filename
================
*/
static long FS_HashFileName( const char *fname ) {
	int		i;
	long	hash;
	char	letter;

	hash = 0;
	i = 0;
	while (fname[i] != '\0') {
		letter = tolower(fname[i]);
		if (letter =='.') break;				// don't include extension
		if (letter =='\\') letter = '/';		// damn path names
		hash+=(long)(letter)*(i+119);
		i++;
	}
	hash &= (FILE_HASH_SIZE-1);
	return hash;
}

static fileHandle_t	FS_HandleForFile(void) {
	int		i;

	for ( i = 1 ; i < MAX_FILE_HANDLES ; i++ ) {
#ifdef ALICE_VITA
		if ( fsh[i].memoryFile ) continue;
#endif
		if ( fsh[i].handleFiles.file.o == NULL ) {
			return i;
		}
	}
	Com_Error( ERR_DROP, "FS_HandleForFile: none free" );
	return 0;
}

static FILE	*FS_FileForHandle( fileHandle_t f ) {
	if ( f < 0 || f > MAX_FILE_HANDLES ) {
		Com_Error( ERR_DROP, "FS_FileForHandle: out of reange" );
	}
	if (fsh[f].zipFile == qtrue) {
		Com_Error( ERR_DROP, "FS_FileForHandle: can't get FILE on zip file" );
	}
	if ( ! fsh[f].handleFiles.file.o ) {
		Com_Error( ERR_DROP, "FS_FileForHandle: NULL" );
	}

	return fsh[f].handleFiles.file.o;
}

void	FS_ForceFlush( fileHandle_t f ) {
	FILE *file;

	file = FS_FileForHandle(f);
	setvbuf( file, NULL, _IONBF, 0 );
}

/*
================
FS_filelength

If this is called on a non-unique FILE (from a pak file),
it will return the size of the pak file, not the expected
size of the file.
================
*/
int FS_filelength( fileHandle_t f ) {
	int		pos;
	int		end;
	FILE*	h;

	h = FS_FileForHandle(f);
	pos = ftell (h);
	fseek (h, 0, SEEK_END);
	end = ftell (h);
	fseek (h, pos, SEEK_SET);

	return end;
}

/*
====================
FS_ReplaceSeparators

Fix things up differently for win/unix/mac
====================
*/
static void FS_ReplaceSeparators( char *path ) {
	char	*s;

	for ( s = path ; *s ; s++ ) {
		if ( *s == '/' || *s == '\\' ) {
			*s = PATH_SEP;
		}
	}
}

/*
===================
FS_BuildOSPath

Qpath may have either forward or backwards slashes
===================
*/
char *FS_BuildOSPath( const char *base, const char *game, const char *qpath ) {
	char	temp[MAX_OSPATH];
	static char ospath[2][MAX_OSPATH];
	static int toggle;

	toggle ^= 1;		// flip-flop to allow two returns without clash

	Com_sprintf( temp, sizeof(temp), "/%s/%s", game, qpath );
	FS_ReplaceSeparators( temp );
	Com_sprintf( ospath[toggle], sizeof( ospath[0] ), "%s%s", base, temp );

	if ( strstr( qpath, "config.cfg" ) || strstr( qpath, SAVEGAME_DIRECTORY "/" ) || strstr( qpath, "config_pc_fra.cfg" ) ) {
		Com_sprintf( temp, sizeof(temp), "%s%s", Com_GetMyGamesPath(), qpath );
		FS_ReplaceSeparators( temp );
		Com_sprintf( ospath[toggle], sizeof( ospath[0] ), "%s", temp );
	}

	return ospath[toggle];
}

char *FS_BuildBaseOSPath( const char *qpath, qboolean gamedir ) {
	if ( !fs_basepath ) {
		fs_basepath = Cvar_Get( "fs_basepath", Sys_DefaultBasePath(), CVAR_INIT );
	}
	return FS_BuildOSPath( fs_basepath->string, gamedir ? fs_gamedir : "", qpath );
}

/*
============
FS_CreatePath

Creates any directories needed to store the given filename
============
*/
void FS_CreatePath (const char *OSPath) {
	char	path[MAX_OSPATH];
	char	*ofs;

	// make absolutely sure that it can't back up the path
	// FIXME: is c: allowed???
	if ( strstr( OSPath, ".." ) || strstr( OSPath, "::" ) ) {
		Com_Printf( "WARNING: refusing to create reletive path \"%s\"\n", OSPath );
		return;
	}

	strncpy( path, OSPath, sizeof( path ) - 1 );
	path[sizeof( path ) - 1] = 0;

	for (ofs = path+1 ; *ofs ; ofs++) {
		if (*ofs == PATH_SEP) {
			// create the directory
			*ofs = 0;
			Sys_Mkdir (path);
			*ofs = PATH_SEP;
		}
	}
}

static char	fs_platformPrefix[MAX_OSPATH];

void FS_SetPlatformPrefix( const char *prefix ) {
	if ( strlen( prefix ) + 1 >= sizeof( fs_platformPrefix ) ) {
		Com_Printf( "WARNING: Path prefix is too long \"%s\"\n", prefix );
	}
	strncpy( fs_platformPrefix, prefix, sizeof( fs_platformPrefix ) );
	fs_platformPrefix[sizeof( fs_platformPrefix ) - 1] = 0;
	Com_Printf( "Platform prefix set to \"%s\"\n", fs_platformPrefix );
}

char *FS_GetPlatformPrefix( void ) {
	return fs_platformPrefix;
}

/*
=================
FS_CopyFile

Copy a fully specified file from one place to another
=================
*/
void FS_CopyFile( char *fromOSPath, char *toOSPath ) {
	FILE	*f;
	int		len;
	byte	*buf;

	Com_Printf( "copy %s to %s\n", fromOSPath, toOSPath );

	f = fopen( fromOSPath, "rb" );
	if ( !f ) {
		return;
	}
	fseek (f, 0, SEEK_END);
	len = ftell (f);
	fseek (f, 0, SEEK_SET);

	// we are using direct malloc instead of Z_Malloc here, so it
	// probably won't work on a mac... Its only for developers anyway...
	buf = malloc( len );
	if (fread( buf, 1, len, f ) != (size_t)len)
		Com_Error( ERR_FATAL, "Short read in FS_Copyfiles()\n" );
	fclose( f );

	FS_CreatePath( toOSPath );

	f = fopen( toOSPath, "wb" );
	if ( !f ) {
		return;
	}
	if (fwrite( buf, 1, len, f ) != (size_t)len)
		Com_Error( ERR_FATAL, "Short write in FS_Copyfiles()\n" );
	fclose( f );
	free( buf );
#ifdef ALICE_VITA
	if ( !strstr( toOSPath, SAVEGAME_DIRECTORY "/" ) && !strstr( toOSPath, SAVEGAME_DIRECTORY "\\" ) ) {
		fs_neg_invalidate( &fs_vitaNegCache );
	}
#endif
}

/*
==============
FS_FCloseFile

If the FILE pointer is an open pak file, leave it open.

For some reason, other dll's can't just cal fclose()
on files returned by FS_FOpenFile...
==============
*/
void FS_FCloseFile( fileHandle_t f ) {
	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

#ifdef ALICE_VITA
	if ( fsh[f].memoryFile == 1 && !fsh[f].handleFiles.file.o &&
	     Vita_SaveTake( fsh[f].name, fsh[f].memoryBuffer, fsh[f].memoryLength ) ) {
		Com_Memset( &fsh[f], 0, sizeof( fsh[f] ) );
		return;
	}
#endif
	if ( fsh[f].memoryFile == 1 && fsh[f].handleFiles.file.o ) {
		fsh[f].memoryFile = 0;
		FS_Write( fsh[f].memoryBuffer, fsh[f].memoryLength, f );
		free( fsh[f].memoryBuffer );
	}

	if ( fsh[f].memoryFile == 1 ) {
		if ( !strcmp( fsh[f].name, "config.cfg" ) ) {
			Sys_SaveConfigFile( fsh[f].memoryBuffer, fsh[f].memoryLength );
		} else {
			Sys_SaveMemoryFile( fsh[f].name, fsh[f].memoryBuffer, fsh[f].memoryLength );
		}
		Com_Memset( &fsh[f], 0, sizeof( fsh[f] ) );
		return;
	}

	if (fsh[f].zipFile == qtrue) {
		unzCloseCurrentFile( fsh[f].handleFiles.file.z );
		if ( fsh[f].handleFiles.unique ) {
			unzClose( fsh[f].handleFiles.file.z );
		}
		Com_Memset( &fsh[f], 0, sizeof( fsh[f] ) );
		return;
	}

	// we didn't find it as a pak, so close it as a unique file
	fclose (fsh[f].handleFiles.file.o);
	Com_Memset( &fsh[f], 0, sizeof( fsh[f] ) );
}

/*
===========
FS_FOpenFileWrite

===========
*/
fileHandle_t FS_FOpenFileWrite( const char *filename ) {
	char			*ospath;
	fileHandle_t	f;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		return 0;
	}

	f = FS_HandleForFile();
	fsh[f].zipFile = qfalse;

	ospath = FS_BuildOSPath( fs_basepath->string, fs_gamedir, filename );

	if ( fs_debug->integer ) {
		Com_Printf( "FS_FOpenFileWrite: %s\n", ospath );
	}

	FS_ResetMemoryFile( &fsh[f], strstr( filename, SAVEGAME_DIRECTORY "/" ) != NULL );
#ifdef ALICE_VITA
	Vita_SaveBarrier( filename );
	if ( fsh[f].memoryFile && Vita_SaveBuffer( filename ) ) {
		Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );
		return f;
	}
#endif
	FS_CreatePath( ospath );

	// enabling the following line causes a recursive function call loop
	// when running with +set logfile 1 +set developer 1
	//Com_DPrintf( "writing to: %s\n", ospath );
	fsh[f].handleFiles.file.o = fopen( ospath, "wb" );

	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	fsh[f].handleSync = qfalse;
	if (!fsh[f].handleFiles.file.o) {
		f = 0;
	}
#ifdef ALICE_VITA
	if ( f ) fs_neg_invalidate_for_write( &fs_vitaNegCache, filename );
#endif
	return f;
}

fileHandle_t FS_FOpenTextFileWrite( const char *qpath ) {
	char			*ospath;
	fileHandle_t	f;

	if ( strstr( qpath, ".." ) || strstr( qpath, "::" ) ) {
		return 0;
	}

	f = FS_HandleForFile();
	fsh[f].zipFile = qfalse;
	FS_ResetMemoryFile( &fsh[f], 0 );

	Q_strncpyz( fsh[f].name, qpath, sizeof( fsh[f].name ) );

	ospath = FS_BuildOSPath( fs_basepath->string, fs_gamedir, qpath );

	if ( fs_debug->integer && strcmp( "qconsole.log", qpath ) ) {
		Com_Printf( "FS_FOpenTextFileWrite: %s\n", ospath );
	}

	FS_CreatePath( ospath );

	fsh[f].handleFiles.file.o = fopen( ospath, "wt" );
	fsh[f].handleSync = qfalse;
	if (!fsh[f].handleFiles.file.o) {
		f = 0;
	}
#ifdef ALICE_VITA
	if ( f ) fs_neg_invalidate_for_write( &fs_vitaNegCache, qpath );
#endif
	return f;
}

/*
===========
FS_FOpenFileAppend

===========
*/
fileHandle_t FS_FOpenFileAppend( const char *filename ) {
	char			*ospath;
	fileHandle_t	f;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		return 0;
	}

	f = FS_HandleForFile();
	fsh[f].zipFile = qfalse;
	FS_ResetMemoryFile( &fsh[f], 0 );

	Q_strncpyz( fsh[f].name, filename, sizeof( fsh[f].name ) );

	ospath = FS_BuildOSPath( fs_basepath->string, fs_gamedir, filename );

	if ( fs_debug->integer ) {
		Com_Printf( "FS_FOpenFileAppend: %s\n", ospath );
	}

	FS_CreatePath( ospath );

	fsh[f].handleFiles.file.o = fopen( ospath, "ab" );
	fsh[f].handleSync = qfalse;
	if (!fsh[f].handleFiles.file.o) {
		f = 0;
	}
#ifdef ALICE_VITA
	if ( f ) fs_neg_invalidate_for_write( &fs_vitaNegCache, filename );
#endif
	return f;
}

/*
===========
FS_FilenameCompare

Ignore case and seprator char distinctions
===========
*/
qboolean FS_FilenameCompare( const char *s1, const char *s2 ) {
	int		c1, c2;

	do {
		c1 = *s1++;
		c2 = *s2++;

		if (c1 >= 'a' && c1 <= 'z') {
			c1 -= ('a' - 'A');
		}
		if (c2 >= 'a' && c2 <= 'z') {
			c2 -= ('a' - 'A');
		}

		if ( c1 == '\\' || c1 == ':' ) {
			c1 = '/';
		}
		if ( c2 == '\\' || c2 == ':' ) {
			c2 = '/';
		}

		if (c1 != c2) {
			return -1;		// strings not equal
		}
	} while (c1);

	return 0;		// strings are equal
}

/*
===========
FS_FOpenFileRead

Finds the file in the search path.
Returns filesize and an open FILE pointer.
Used for streaming data out of either a
separate file or a ZIP file.
===========
*/
int FS_FOpenFileRead( const char *filename, fileHandle_t *file, qboolean uniqueFILE, qboolean quiet ) {
#ifdef ALICE_VITA
	Vita_SaveBarrier( filename );
#endif
	searchpath_t	*search;
	char			*netpath;
	pack_t			*pak;
	fileInPack_t	*pakFile;
	directory_t		*dir;
	long			hash;
	unz_s			*zfi;
	FILE			*temp;
	int				l;
	char			copypath[MAX_OSPATH];

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !file ) {
		Com_Error( ERR_FATAL, "FS_FOpenFileRead: NULL 'file' parameter passed\n" );
	}

	if ( !filename ) {
		Com_Error( ERR_FATAL, "FS_FOpenFileRead: NULL 'filename' parameter passed\n" );
	}

	// qpaths are not supposed to have a leading slash
	if ( filename[0] == '/' || filename[0] == '\\' ) {
		filename++;
	}

	// make absolutely sure that it can't back up the path.
	// The searchpaths do guarantee that something will always
	// be prepended, so we don't need to worry about "c:" or "//limbo"
	if ( strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		*file = 0;
		return -1;
	}

	if ( filename[1] == ':' ) {
		l = strlen( filename );
		if ( strcmp( filename + l - 4, ".cfg" ) && strcmp( filename + l - 3, SAVEGAME_SERVER_EXTENSION )
			&& strcmp( filename + l - 3, SAVEGAME_GAME_EXTENSION ) && strcmp( filename + l - 3, SAVEGAME_PERSISTANT_EXTENSION )
			&& strcmp( filename + l - 3, SAVEGAME_IMAGE_EXTENSION ) ) {
			goto searchpaths;
		}
		strncpy( copypath, filename, sizeof( copypath ) );
		copypath[sizeof( copypath ) - 1] = 0;
		FS_ReplaceSeparators( copypath );

		*file = FS_HandleForFile();
		FS_ResetMemoryFile( &fsh[*file], 0 );
		fsh[*file].handleFiles.file.o = fopen( copypath, "rb" );
		if ( fsh[*file].handleFiles.file.o ) {
			fsh[*file].zipFile = qfalse;
			if ( fs_debug->integer ) {
				Com_Printf( "FS_FOpenFileRead: %s (absolute path name)\n", filename );
			}
			return FS_filelength( *file );
		}
	}

searchpaths:
#ifdef ALICE_VITA
	if ( !fs_numServerPaks && !fs_restrict->integer && fs_neg_lookup( &fs_vitaNegCache, filename ) ) {
		if ( !quiet ) {
			Com_Printf ("Can't find %s\n", filename);
		}
		*file = 0;
		return -1;
	}
#endif
	hash = FS_HashFileName( filename );

	//
	// search through the path, one element at a time
	//

	*file = FS_HandleForFile();
	fsh[*file].handleFiles.unique = uniqueFILE;
	FS_ResetMemoryFile( &fsh[*file], 0 );

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		// is the element a pak file?
		if ( search->pack && search->pack->hashTable[hash] ) {
			// disregard if it doesn't match one of the allowed pure pak files
			if ( fs_numServerPaks ) {
				int		i;

				for ( i = 0 ; i < fs_numServerPaks ; i++ ) {
					if ( search->pack->checksum == fs_serverPaks[i] ) {
						break;		// on the aproved list
					}
				}
				if ( i == fs_numServerPaks ) {
					continue;		// not on the pure server pak list
				}
			}

			// look through all the pak file elements
			pak = search->pack;
			pakFile = pak->hashTable[hash];
			do {
				// case and separator insensitive comparisons
				if ( !FS_FilenameCompare( pakFile->name, filename ) ) {
					// found it!
					if ( uniqueFILE ) {
						// open a new file on the pakfile
						fsh[*file].handleFiles.file.z = unzReOpen (pak->pakFilename, pak->handle);
						if (fsh[*file].handleFiles.file.z == NULL) {
							Com_Error (ERR_FATAL, "Couldn't reopen %s", pak->pakFilename);
						}
					} else {
						fsh[*file].handleFiles.file.z = pak->handle;
					}
					Q_strncpyz( fsh[*file].name, filename, sizeof( fsh[*file].name ) );
					fsh[*file].zipFile = qtrue;
					zfi = (unz_s *)fsh[*file].handleFiles.file.z;
					// in case the file was new
					temp = zfi->file;
					// set the file position in the zip file (also sets the current file info)
					Com_Memcpy( zfi, &pakFile->zfi, sizeof( unz_s ) );
					// we copy this back into the structure
					zfi->file = temp;
					// open the file in the zip
					if ( unzOpenCurrentFile( fsh[*file].handleFiles.file.z ) ) {
						Com_Error( ERR_FATAL, "Problem Unzipping File !" );
					}
					if ( fs_debug->integer ) {
						Com_Printf( "FS_FOpenFileRead: %s (found in '%s')\n",
							filename, pak->pakFilename );
					}
					return pakFile->len;
				}
				pakFile = pakFile->next;
			} while(pakFile != NULL);
		} else if ( search->dir ) {
			// check a file in the directory tree

			// if we are running restricted, the only files we
			// will allow to come from the directory are .cfg files
			if ( fs_restrict->integer || fs_numServerPaks ) {
				l = strlen( filename );
				if ( strcmp( filename + l - 4, ".cfg" )		// for config files
					&& strcmp( filename + l - 4, ".dat" )	// for journal files
					&& strcmp( filename + l - 3, SAVEGAME_SERVER_EXTENSION ) && strcmp( filename + l - 3, SAVEGAME_GAME_EXTENSION )
					&& strcmp( filename + l - 3, SAVEGAME_PERSISTANT_EXTENSION ) && strcmp( filename + l - 3, SAVEGAME_IMAGE_EXTENSION ) ) {
					continue;
				}
			}

			dir = search->dir;

			netpath = FS_BuildOSPath( dir->path, dir->gamedir, filename );
			fsh[*file].handleFiles.file.o = fopen (netpath, "rb");
			if ( !fsh[*file].handleFiles.file.o ) {
				continue;
			}

			Q_strncpyz( fsh[*file].name, filename, sizeof( fsh[*file].name ) );
			fsh[*file].zipFile = qfalse;
			if ( fs_debug->integer ) {
				Com_Printf( "FS_FOpenFileRead: %s (found in '%s/%s')\n", filename,
					dir->path, dir->gamedir );
			}

			// if we are getting it from the cdpath, optionally copy it
			//  to the basepath
			if ( fs_copyfiles->integer && !strcmp( dir->path, fs_cdpath->string ) ) {
				char	*copypath;

				copypath = FS_BuildOSPath( fs_basepath->string, dir->gamedir, filename );
				FS_CopyFile( netpath, copypath );
			}

			return FS_filelength (*file);
		}
	}

#ifdef ALICE_VITA
	if ( !fs_numServerPaks && !fs_restrict->integer ) {
		fs_neg_insert( &fs_vitaNegCache, filename );
	}
#endif
	if ( !quiet ) {
		Com_Printf ("Can't find %s\n", filename);
	}
	*file = 0;
	return -1;
}

/*
=================
FS_Read

Properly handles partial reads
=================
*/
int FS_Read( void *buffer, int len, fileHandle_t f ) {
	int		block, remaining;
	int		read;
	byte	*buf;
	int		tries;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !f ) {
		return 0;
	}

	buf = (byte *)buffer;
	fs_readCount += len;

	if (fsh[f].zipFile == qfalse) {
		remaining = len;
		tries = 0;
		while (remaining) {
			block = remaining;
			read = fread (buf, 1, block, fsh[f].handleFiles.file.o);
			if (read == 0) {
				// we might have been trying to read from a CD, which
				// sometimes returns a 0 read on windows
				if (!tries) {
					tries = 1;
				} else {
					return len-remaining;	//Com_Error (ERR_FATAL, "FS_Read: 0 bytes read");
				}
			}

			if (read == -1) {
				Com_Error (ERR_FATAL, "FS_Read: -1 bytes read");
			}

			remaining -= read;
			buf += read;
		}
		return len;
	} else {
		if ( !unzIsCurrentFileOpen( fsh[f].handleFiles.file.z ) ) {
			Com_Error( ERR_FATAL, "Tried to read from a zip file %s that was not open\n", fsh[f].name );
		}
		return unzReadCurrentFile(fsh[f].handleFiles.file.z, buffer, len);
	}
}

/*
=================
FS_Write

Properly handles partial writes
=================
*/
int FS_Write( const void *buffer, int len, fileHandle_t h ) {
	int		block, remaining;
	int		written;
	byte	*buf;
	int		tries;
	FILE	*f;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !h ) {
		return 0;
	}

	if ( fsh[h].memoryFile == 1 ) {
		FS_WriteMemoryFile( &fsh[h], buffer, len );
	} else {
		f = FS_FileForHandle(h);
		buf = (byte *)buffer;

		remaining = len;
		tries = 0;
		while (remaining) {
			block = remaining;
			written = fwrite (buf, 1, block, f);
			if (written == 0) {
				if (!tries) {
					tries = 1;
				} else {
					Com_Printf( "FS_Write: 0 bytes written\n" );
					return 0;
				}
			}

			if (written == -1) {
				Com_Printf( "FS_Write: -1 bytes written\n" );
				return 0;
			}

			remaining -= written;
			buf += written;
		}
		if ( fsh[h].handleSync ) {
			fflush( f );
		}
	}
	return len;
}

void FS_Printf( fileHandle_t h, const char *fmt, ... ) {
	va_list		argptr;
	char		msg[MAXPRINTMSG];

	va_start (argptr,fmt);
	_vsnprintf (msg,sizeof(msg)-1,fmt,argptr);
	va_end (argptr);
	msg[sizeof(msg)-1] = 0;

	FS_Write(msg, strlen(msg), h);
}

/*
=================
FS_Seek

=================
*/
int FS_Seek( fileHandle_t f, long offset, int origin ) {
	int		_origin;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
		return -1;
	}

	switch( origin ) {
	case FS_SEEK_CUR:
		_origin = SEEK_CUR;
		break;
	case FS_SEEK_END:
		_origin = SEEK_END;
		break;
	case FS_SEEK_SET:
		_origin = SEEK_SET;
		break;
	default:
		_origin = SEEK_CUR;
		Com_Error( ERR_FATAL, "Bad origin in FS_Seek\n" );
		break;
	}

	if ( fsh[f].memoryFile == 1 ) {
		return FS_SeekMemoryFile( _origin, &fsh[f], offset );
	}

	if (fsh[f].zipFile == qtrue) {
		if ( !unzIsCurrentFileOpen( fsh[f].handleFiles.file.z ) ) {
			Com_Error( ERR_FATAL, "Tried to read from a zip file %s that was not open\n", fsh[f].name );
		}
		return unzseek( fsh[f].handleFiles.file.z, offset, _origin );
	} else {
		return fseek( FS_FileForHandle(f), offset, _origin );
	}
}

/*
======================================================================================

CONVENIENCE FUNCTIONS FOR ENTIRE FILES

======================================================================================
*/

int FS_FileIsInPAK( const char *filename ) {
	searchpath_t	*search;
	pack_t			*pak;
	fileInPack_t	*pakFile;
	long			hash;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !filename ) {
		Com_Error( ERR_FATAL, "FS_FOpenFileRead: NULL 'filename' parameter passed\n" );
	}

	// qpaths are not supposed to have a leading slash
	if ( filename[0] == '/' || filename[0] == '\\' ) {
		filename++;
	}

	// make absolutely sure that it can't back up the path.
	// The searchpaths do guarantee that something will always
	// be prepended, so we don't need to worry about "c:" or "//limbo"
	if ( strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		return -1;
	}

	hash = FS_HashFileName( filename );

	//
	// search through the path, one element at a time
	//

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		// is the element a pak file?
		if ( search->pack && search->pack->hashTable[hash] ) {
			// disregard if it doesn't match one of the allowed pure pak files
			if ( fs_numServerPaks ) {
				int		i;

				for ( i = 0 ; i < fs_numServerPaks ; i++ ) {
					if ( search->pack->checksum == fs_serverPaks[i] ) {
						break;		// on the aproved list
					}
				}
				if ( i == fs_numServerPaks ) {
					continue;		// not on the pure server pak list
				}
			}

			// look through all the pak file elements
			pak = search->pack;
			pakFile = pak->hashTable[hash];
			do {
				// case and separator insensitive comparisons
				if ( !FS_FilenameCompare( pakFile->name, filename ) ) {
					return 1;
				}
				pakFile = pakFile->next;
			} while(pakFile != NULL);
		}
	}
	return -1;
}

#ifdef ALICE_VITA
static pack_t	*fs_langPak;

qboolean FS_FileInLanguagePak( const char *filename ) {
	if ( !fs_langPak || !filename || !filename[0] ) {
		return qfalse;
	}
	if ( filename[0] == '/' || filename[0] == '\\' ) {
		filename++;
	}
	if ( !filename[0] || strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		return qfalse;
	}
	long hash = FS_HashFileName( filename );
	fileInPack_t *pakFile = fs_langPak->hashTable[hash];
	while ( pakFile != NULL ) {
		if ( !FS_FilenameCompare( pakFile->name, filename ) ) {
			return qtrue;
		}
		pakFile = pakFile->next;
	}
	return qfalse;
}

int FS_VitaPackedFileSize( const char *filename ) {
	searchpath_t	*search;
	pack_t			*pak;
	fileInPack_t	*pakFile;
	long			hash;

	if ( !fs_searchpaths || !filename || !filename[0] ) {
		return -1;
	}
	if ( filename[0] == '/' || filename[0] == '\\' ) {
		filename++;
	}
	if ( !filename[0] || strstr( filename, ".." ) || strstr( filename, "::" ) ) {
		return -1;
	}
	hash = FS_HashFileName( filename );
	for ( search = fs_searchpaths ; search ; search = search->next ) {
		if ( search->pack && search->pack->hashTable[hash] ) {
			if ( fs_numServerPaks ) {
				int i;
				for ( i = 0 ; i < fs_numServerPaks ; i++ ) {
					if ( search->pack->checksum == fs_serverPaks[i] ) {
						break;
					}
				}
				if ( i == fs_numServerPaks ) {
					continue;
				}
			}
			pak = search->pack;
			pakFile = pak->hashTable[hash];
			do {
				if ( !FS_FilenameCompare( pakFile->name, filename ) ) {
					return pakFile->len;
				}
				pakFile = pakFile->next;
			} while ( pakFile != NULL );
		}
	}
	return -1;
}
#endif

char *FS_Gamedir( void ) {
	return fs_gamedir;
}

/*
=============
FS_FreeFile
=============
*/
void FS_FreeFile( void *buffer ) {
	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}
	if ( !buffer ) {
		Com_Error( ERR_FATAL, "FS_FreeFile( NULL )" );
	}
	fs_loadStack--;

	if ( buffer == fs_cachedFileBuffer ) {
		fs_cachedFile[0] = 0;
		fs_cachedFileBuffer = NULL;
		fs_cachedFileLength = 0;
	}

	Hunk_FreeTempMemory( buffer );
}

char *FS_PrepFileWrite( const char *filename ) {
	static char ospath[MAX_OSPATH];

	Com_sprintf( ospath, sizeof( ospath ), "%s/%s", fs_gamedir, filename );
	FS_ReplaceSeparators( ospath );
	FS_CreatePath( ospath );
	return ospath;
}

/*
============
FS_WriteFile

Filename are reletive to the quake search path
============
*/
void FS_WriteFile( const char *qpath, const void *buffer, int size ) {
	fileHandle_t f;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !qpath || !buffer ) {
		Com_Error( ERR_FATAL, "FS_WriteFile: NULL parameter" );
	}

	f = FS_FOpenFileWrite( qpath );
	if ( !f ) {
		Com_Printf( "Failed to openg %s\n", qpath );
		return;
	}

	FS_Write( buffer, size, f );

	FS_FCloseFile( f );
}

void FS_WriteTextFile( const char *qpath, const void *buffer, int size ) {
	fileHandle_t f;

	f = FS_FOpenTextFileWrite( qpath );
	if ( !f ) {
		Com_Printf( "Failed to openg %s\n", qpath );
		return;
	}

	FS_Write( buffer, size, f );

	FS_FCloseFile( f );
}

/*
==========================================================================

ZIP FILE LOADING

==========================================================================
*/

/*
=================
FS_LoadZipFile

Creates a new pak_t in the search chain for the contents
of a zip file.
=================
*/
static pack_t *FS_LoadZipFile( char *zipfile )
{
	fileInPack_t	*buildBuffer;
	pack_t			*pack;
	unzFile			uf;
	int				err;
	unz_global_info gi;
	char			filename_inzip[MAX_ZPATH];
	unz_file_info	file_info;
	int				i;
	long			hash;
	int				fs_numHeaderLongs;
	int				*fs_headerLongs;

	fs_numHeaderLongs = 0;

	uf = unzOpen(zipfile);
	err = unzGetGlobalInfo (uf,&gi);

	if (err != UNZ_OK)
		return NULL;

	buildBuffer = Z_Malloc( gi.number_entry * sizeof( fileInPack_t ) );
	fs_headerLongs = Z_Malloc( gi.number_entry * sizeof(int) );

	pack = Z_Malloc( sizeof( pack_t ) );
	for (i = 0; i < FILE_HASH_SIZE; i++) {
		pack->hashTable[i] = NULL;
	}

	Q_strncpyz( pack->pakFilename, zipfile, sizeof( pack->pakFilename ) );
	pack->handle = uf;
	pack->numfiles = gi.number_entry;

	if ( unzGoToFirstFile(uf) ) {
		Com_Error( ERR_FATAL, "Error Unzipping File unzGoToFirstFile" );
	}

	for (i = 0; i < gi.number_entry; i++)
	{
		err = unzGetCurrentFileInfo(uf, &file_info, filename_inzip, sizeof(filename_inzip), NULL, 0, NULL, 0);
		if (err != UNZ_OK) {
			break;
		}
		filename_inzip[sizeof(filename_inzip) - 1] = 0;
		if (file_info.uncompressed_size > 0) {
			fs_headerLongs[fs_numHeaderLongs++] = LittleLong(file_info.crc);
		}
		Q_strlwr( filename_inzip );
		hash = FS_HashFileName(filename_inzip);
		Q_strncpyz( buildBuffer[i].name, filename_inzip, sizeof( buildBuffer[i].name ) );
		buildBuffer[i].zfi = *(unz_s *)uf;
		buildBuffer[i].len = file_info.uncompressed_size;
		//
		buildBuffer[i].next = pack->hashTable[hash];
		pack->hashTable[hash] = &buildBuffer[i];
		unzGoToNextFile(uf);
	}

	pack->checksum = Com_BlockChecksum( fs_headerLongs, 4 * fs_numHeaderLongs );
	pack->checksum = LittleLong( pack->checksum );

	Z_Free(fs_headerLongs);

	pack->buildBuffer = buildBuffer;
	return pack;
}

/*
=================================================================================

DIRECTORY SCANNING FUNCTIONS

=================================================================================
*/

#define	MAX_FOUND_FILES	0x1000

static int FS_ReturnPath( const char *zname, char *zpath, int *depth ) {
	int len, at, newdep;

	newdep = 0;
	zpath[0] = 0;
	len = 0;
	at = 0;

	while(zname[at] != 0)
	{
		if (zname[at]=='/' || zname[at]=='\\') {
			len = at;
			newdep++;
		}
		at++;
	}
	strcpy(zpath, zname);
	zpath[len] = 0;
	*depth = newdep;

	return len;
}

/*
==================
FS_AddFileToList
==================
*/
static int FS_AddFileToList( char *name, char *list[MAX_FOUND_FILES], int nfiles ) {
	int		i;

	if ( nfiles == MAX_FOUND_FILES - 1 ) {
		return nfiles;
	}
	for ( i = 0 ; i < nfiles ; i++ ) {
		if ( !strcmp( name, list[i] ) ) {
			return nfiles;		// allready in list
		}
	}
	list[nfiles] = CopyString( name );
	nfiles++;

	return nfiles;
}

/*
=================
FS_ListFiles
=================
*/
char **FS_ListFiles( const char *path, const char *extension, int *numfiles ) {
#ifdef ALICE_VITA
	Vita_SaveBarrier( path );
#endif
	int				nfiles;
	char			**listCopy;
	char			*list[MAX_FOUND_FILES];
	searchpath_t	*search;
	int				i;
	int				pathLength;
	int				extensionLength;
	int				length, pathDepth;
	pack_t			*pak;
	fileInPack_t	*buildBuffer;
	char			zpath[MAX_OSPATH];

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !path ) {
		*numfiles = 0;
		return NULL;
	}
	if ( !extension ) {
		extension = "";
	}

	pathLength = strlen( path );
	extensionLength = strlen( extension );
	nfiles = 0;
	FS_ReturnPath(path, zpath, &pathDepth);

	//
	// search through the path, one element at a time, adding to list
	//
	for (search = fs_searchpaths ; search ; search = search->next) {
		// is the element a pak file?
		if (search->pack) {
			// look through all the pak file elements
			pak = search->pack;
			buildBuffer = pak->buildBuffer;
			for (i = 0; i < pak->numfiles; i++) {
				char	*name;
				int		zpathLen, depth;

				// check for directory match
				name = buildBuffer[i].name;
				zpathLen = FS_ReturnPath(name, zpath, &depth);

				if ( (depth-pathDepth)>2 || pathLength > zpathLen || Q_stricmpn( name, path, pathLength ) ) {
					continue;
				}

				// check for extension match
				length = strlen( name );
				if ( length < extensionLength ) {
					continue;
				}

				if ( strcmp( name + length - extensionLength, extension ) ) {
					continue;
				}
				// unique the match
				nfiles = FS_AddFileToList( name + pathLength + 1, list, nfiles );
			}
		} else if (search->dir) { // scan for files in the filesystem
			char	*netpath;
			int		numSysFiles;
			char	**sysFiles;
			char	*name;

			netpath = FS_BuildOSPath( search->dir->path, search->dir->gamedir, path );
			sysFiles = Sys_ListFiles( netpath, extension, &numSysFiles );
			for ( i = 0 ; i < numSysFiles ; i++ ) {
				// unique the match
				name = sysFiles[i];
				nfiles = FS_AddFileToList( name, list, nfiles );
			}
			Sys_FreeFileList( sysFiles );
		}
	}

	// return a copy of the list
	*numfiles = nfiles;

	if ( !nfiles ) {
		return NULL;
	}

	listCopy = Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
	for ( i = 0 ; i < nfiles ; i++ ) {
		listCopy[i] = list[i];
	}
	listCopy[i] = NULL;

	return listCopy;
}

/*
=================
FS_FreeFileList
=================
*/
void FS_FreeFileList( char **list ) {
	int		i;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !list ) {
		return;
	}

	for ( i = 0 ; list[i] ; i++ ) {
		Z_Free( list[i] );
	}

	Z_Free( list );
}

static int FS_AddFileToListBuf( const char *name, char *list, int bufsize, int nfiles ) {
	char	*p;

	if ( nfiles == MAX_FOUND_FILES - 1 ) {
		return nfiles;
	}

	if ( name[0] == '/' || name[0] == '\\' ) {
		name++;
	}

	p = list;
	while ( *p ) {
		if ( !strcmp( name, p ) ) {
			return nfiles;		// allready in list
		}
		p += strlen( p ) + 1;
	}

	if ( ( int )( ( p - list ) + strlen( name ) + 2 ) > bufsize ) {
		return nfiles;
	}

	strcpy( p, name );
	p[ strlen( p ) + 1 ] = 0;
	return nfiles + 1;
}

/*
================
FS_GetFileList
================
*/
int	FS_GetFileList(  const char *path, const char *extension, char *listbuf, int bufsize ) {
	int				nfiles;
	searchpath_t	*search;
	int				i;
	int				pathLength;
	int				extensionLength;
	int				length, pathDepth;
	pack_t			*pak;
	fileInPack_t	*buildBuffer;
	char			zpath[MAX_ZPATH];

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !path ) {
		return 0;
	}
	if ( !extension ) {
		extension = "";
	}

	pathLength = strlen( path );
	extensionLength = strlen( extension );
	nfiles = 0;
	*listbuf = 0;
	FS_ReturnPath(path, zpath, &pathDepth);

	//
	// search through the path, one element at a time, adding to list
	//
	for (search = fs_searchpaths ; search ; search = search->next) {
		// is the element a pak file?
		if (search->pack) {
			// look through all the pak file elements
			pak = search->pack;
			buildBuffer = pak->buildBuffer;
			for (i = 0; i < pak->numfiles; i++) {
				char	*name;
				int		zpathLen, depth;

				// check for directory match
				name = buildBuffer[i].name;
				zpathLen = FS_ReturnPath(name, zpath, &depth);

				if ( (depth-pathDepth)>2 || pathLength > zpathLen || Q_stricmpn( name, path, pathLength ) ) {
					continue;
				}

				// check for extension match
				length = strlen( name );
				if ( length < extensionLength || length == pathLength + extensionLength ) {
					continue;
				}

				if ( strcmp( name + length - extensionLength, extension ) ) {
					continue;
				}
				// unique the match
				nfiles = FS_AddFileToListBuf( name + pathLength, listbuf, bufsize, nfiles );
			}
		} else if (search->dir) { // scan for files in the filesystem
			char	*netpath;
			int		numSysFiles;
			char	**sysFiles;
			char	*name;

			netpath = FS_BuildOSPath( search->dir->path, search->dir->gamedir, path );
			sysFiles = Sys_ListFiles( netpath, extension, &numSysFiles );
			for ( i = 0 ; i < numSysFiles ; i++ ) {
				// unique the match
				name = sysFiles[i];
				nfiles = FS_AddFileToListBuf( name, listbuf, bufsize, nfiles );
			}
			Sys_FreeFileList( sysFiles );
		}
	}

	return nfiles;
}

//============================================================================

/*
================
FS_Dir_f
================
*/
void FS_Dir_f( void ) {
	char	*path;
	char	*extension;
	char	**dirnames;
	int		ndirs;
	int		i;

	if ( Cmd_Argc() < 2 || Cmd_Argc() > 3 ) {
		Com_Printf( "usage: dir <directory> [extension]\n" );
		return;
	}

	if ( Cmd_Argc() == 2 ) {
		path = Cmd_Argv( 1 );
		extension = "";
	} else {
		path = Cmd_Argv( 1 );
		extension = Cmd_Argv( 2 );
	}

	Com_Printf( "Directory of %s %s\n", path, extension );
	Com_Printf( "---------------\n" );

	dirnames = FS_ListFiles( path, extension, &ndirs );

	for ( i = 0; i < ndirs; i++ ) {
		Com_Printf( "%s\n", dirnames[i] );
	}
	FS_FreeFileList( dirnames );
}

/*
============
FS_Path_f

============
*/
void FS_Path_f( void ) {
	searchpath_t	*s;
	int				i;

	Com_Printf ("Current search path:\n");
	for (s = fs_searchpaths; s; s = s->next) {
		if (s->pack) {
			Com_Printf ("%s (%i files)\n", s->pack->pakFilename, s->pack->numfiles);
			if ( fs_numServerPaks ) {
				for ( i = 0 ; i < fs_numServerPaks ; i++ ) {
					if ( s->pack->checksum == fs_serverPaks[i] ) {
						break;
					}
				}
				if ( i == fs_numServerPaks ) {
					Com_Printf( "    not on the pure list\n" );
				} else {
					Com_Printf( "    on the pure list\n" );
				}
			}
		} else {
			Com_Printf ("%s/%s\n", s->dir->path, s->dir->gamedir );
		}
	}


	Com_Printf( "\n" );
	for ( i = 1 ; i < MAX_FILE_HANDLES ; i++ ) {
		if ( fsh[i].handleFiles.file.o ) {
			Com_Printf( "handle %i: %s\n", i, fsh[i].name );
		}
	}
}

/*
============
FS_TouchFile_f

The only purpose of this function is to allow game script files to copy
arbitrary files furing an "fs_copyfiles 1" run.
============
*/
void FS_TouchFile_f( void ) {
	fileHandle_t	f;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: touchFile <file>\n" );
		return;
	}

	FS_FOpenFileRead( Cmd_Argv( 1 ), &f, qfalse, qfalse );
	if ( f ) {
		FS_FCloseFile( f );
	}
}

#ifndef ALICE_VITA
int FS_DosDirCompareName( const void *a, const void *b ) {
	return _stricmp( ( ( struct _finddata_t * )a )->name, ( ( struct _finddata_t * )b )->name );
}

int FS_DosDirCompareSize( const void *a, const void *b ) {
	return ( ( struct _finddata_t * )a )->size - ( ( struct _finddata_t * )b )->size;
}

int FS_DosDirCompareExtension( const void *a, const void *b ) {
	char	exta[12];
	char	extb[12];

	strcpy( exta, COM_FileExtension( ( ( struct _finddata_t * )a )->name ) );
	strcpy( extb, COM_FileExtension( ( ( struct _finddata_t * )b )->name ) );
	return _stricmp( exta, extb );
}

int FS_DosDirCompareDate( const void *a, const void *b ) {
	return ( ( struct _finddata_t * )a )->time_write - ( ( struct _finddata_t * )b )->time_write;
}

int FS_DosDirCompareGroup( const void *a, const void *b ) {
	int		dira;
	int		dirb;

	dira = ( ( struct _finddata_t * )a )->attrib & _A_SUBDIR;
	dirb = ( ( struct _finddata_t * )b )->attrib & _A_SUBDIR;
	if ( dira == dirb ) {
		return 0;
	}
	return dirb ? 1 : -1;
}

static unsigned	dirattrinclude;
static unsigned	dirattrexclude;

static int	numdirsortfuncs;
static int	dirsortreverse[ 5 ];
static int	( *dirsortfuncs[ 5 ] )( const void *a, const void *b );

int FS_DosDirCompare( const void *a, const void *b ) {
	int		i;
	int		result;

	for ( i = 0 ; i < numdirsortfuncs ; i++ ) {
		result = dirsortfuncs[i]( a, b );
		if ( result ) {
			if ( dirsortreverse[i] ) {
				return -result;
			}
			return result;
		}
	}

	return 0;
}

void FS_DosDirHelp( void ) {
	Com_Printf( "Displays a list of files and subdirectories in a directory.\n"
		"\n"
		"DIR [drive:][path][filename]\n"
		"  [/A[[:]attributes]]\n"
		"  [/O[[:]sortorder]]\n"
		"\n"
		"  [drive:][path][filename]\n"
		"             Specifies drive,\n"
		"             directory, and/or files\n"
		"             to list.\n"
		"\n"
		"  /A        Displays files with\n"
		"            specified attributes.\n"
		"  attributes D  Directories\n"
		"             R  Read-only files\n"
		"             H  Hidden files\n"
		"             A  Files ready for\n"
		"                archiving\n"
		"             S  System files\n"
		"             -  Prefix meaning not\n"
		"  /O         List by files in sorted\n"
		"             order.\n"
		"\n"
		"  sortorder  N By name\n"
		"             S By size\n"
		"             E By extension\n"
		"             D By date & time\n"
		"             G Group directories\n"
		"             - Prefix to reverse order\n"
		"\n"
		"Switches may be preset in the DIRCMD environment variable.\n"
		"\n" );
}

void FS_DosDirSetAttributes( const char *attributes ) {
	int		negate;
	int		len;
	int		i;
	int		attr;

	negate = 0;
	dirattrexclude = 0;
	dirattrinclude = 0;
	len = strlen( attributes );
	for ( i = 0 ; i < len ; i++ ) {
		attr = 0;
		switch ( attributes[i] ) {
		case 'D':
		case 'd':
			attr = _A_SUBDIR;
			break;
		case 'R':
		case 'r':
			attr = _A_RDONLY;
			break;
		case 'H':
		case 'h':
			attr = _A_HIDDEN;
			break;
		case 'A':
		case 'a':
			attr = _A_ARCH;
			break;
		case 'S':
		case 's':
			attr = _A_SYSTEM;
			break;
		case '-':
			negate = 1;
			break;
		}

		if ( !attr ) {
			continue;
		}

		if ( negate ) {
			dirattrexclude |= attr;
			dirattrinclude &= ~attr;
			negate = 0;
		} else {
			dirattrinclude |= attr;
			dirattrexclude &= ~attr;
		}
	}
}

void FS_DosDirSetSortOrder( const char *order ) {
	int		reverse;
	int		len;
	int		i;
	int		j;
	int		( *func )( const void *a, const void *b );

	reverse = 0;
	len = strlen( order );
	for ( i = 0 ; i < len ; i++ ) {
		func = NULL;
		switch ( order[i] ) {
		case 'N':
		case 'n':
			func = FS_DosDirCompareName;
			break;
		case 'S':
		case 's':
			func = FS_DosDirCompareSize;
			break;
		case 'E':
		case 'e':
			func = FS_DosDirCompareExtension;
			break;
		case 'D':
		case 'd':
			func = FS_DosDirCompareDate;
			break;
		case 'G':
		case 'g':
			func = FS_DosDirCompareGroup;
			break;
		case '-':
			reverse = 1;
			break;
		}

		if ( !func ) {
			continue;
		}

		for ( j = 0 ; j < numdirsortfuncs ; j++ ) {
			if ( dirsortfuncs[j] == func ) {
				return;
			}
		}

		dirsortreverse[numdirsortfuncs] = reverse;
		reverse = 0;
		dirsortfuncs[numdirsortfuncs] = func;
		numdirsortfuncs++;
	}
}

int FS_DosDirParseSwitch( const char *arg ) {
	switch ( arg[1] ) {
	case 'O':
	case 'o':
		FS_DosDirSetSortOrder( arg + 2 );
		return 1;
	case 'A':
	case 'a':
		FS_DosDirSetAttributes( arg + 2 );
		return 1;
	}
	return 0;
}

void FS_ChangeDir_f( void ) {
	char	olddir[MAX_OSPATH];
	char	newdir[MAX_OSPATH];

	if ( Cmd_Argc() == 1 ) {
		Com_Printf( "%s\n\n", fs_filedir->string );
		return;
	}
	if ( Cmd_Argc() > 2 ) {
		Com_Printf( "chdir [directory name] : change to specified directory\n" );
		return;
	}

	memset( olddir, 0, sizeof( olddir ) );
	_getcwd( olddir, sizeof( olddir ) );
	_chdir( fs_filedir->string );
	Q_strncpyz( newdir, Cmd_Argv( 1 ), sizeof( newdir ) );
	if ( _chdir( newdir ) ) {
		Com_Printf( "\n%s : %s\n\n", newdir, strerror( errno ) );
	} else {
		char	curdir[MAX_OSPATH];
		char	*mapdir;

		mapdir = FS_BuildOSPath( fs_basepath->string, fs_gamedir, "/maps/" );
		_getcwd( curdir, sizeof( curdir ) );
		if ( !strncmp( curdir, mapdir, strlen( mapdir ) ) ) {
			Cvar_Set( "mapdir", curdir + strlen( mapdir ) );
		} else {
			Cvar_Set( "mapdir", "" );
		}
		Cvar_Set( "fs_filedir", curdir );
	}
	_chdir( olddir );
}

void FS_DosDir_f( void ) {
	char				filter[MAX_OSPATH];
	char				dir[MAX_OSPATH];
	struct _finddata_t	fileinfo;
	char				olddir[MAX_OSPATH];
	char				curdir[MAX_OSPATH];
	char				line[1024];
	char				text[1024];
	struct _finddata_t	*files;
	struct _finddata_t	*file;
	long				handle;
	int					argc;
	int					i;
	int					drive;
	int					newdrive;
	int					numfiles;
	int					totalsize;
	int					count;
	char				*arg;
	char				*name;
	struct tm			*t;

	filter[0] = 0;
	numdirsortfuncs = 0;
	dirattrexclude = _A_HIDDEN | _A_SYSTEM;
	dirattrinclude = 0;

	argc = Cmd_Argc();
	for ( i = 1 ; i < argc ; i++ ) {
		arg = Cmd_Argv( i );
		if ( arg[0] == '/' || arg[0] == '-' ) {
			if ( !FS_DosDirParseSwitch( arg ) ) {
				FS_DosDirHelp();
				return;
			}
		} else {
			Q_strncpyz( filter, arg, sizeof( filter ) );
		}
	}

	memset( olddir, 0, sizeof( olddir ) );
	drive = _getdrive();
	newdrive = -1;
	if ( ( int )strlen( filter ) > 1 && filter[1] == ':' ) {
		newdrive = toupper( filter[0] ) - 'A' + 1;
		if ( _chdrive( newdrive ) ) {
			Com_Printf( "%s : %s\n\n", filter, strerror( errno ) );
			return;
		}
		strcpy( filter, filter + 2 );
	}
	_getcwd( olddir, sizeof( olddir ) );
	if ( newdrive == -1 ) {
		_chdir( fs_filedir->string );
	}

	name = COM_SkipPath( filter );
	memset( dir, 0, sizeof( dir ) );
	strncpy( dir, filter, name - filter );
	strcpy( filter, name );
	if ( !strcmp( filter, ".." ) || !strcmp( filter, "." ) ) {
		strcat( dir, filter );
		strcat( dir, "\\" );
		strcpy( filter, "*.*" );
	}

	if ( dir[0] && _chdir( dir ) ) {
		Com_Printf( "%s\n\n", strerror( errno ) );
		return;
	}

	if ( !filter[0] ) {
		strcpy( filter, "*.*" );
	}

	if ( !strchr( filter, '*' ) && !strchr( filter, '?' ) ) {
		handle = _findfirst( filter, &fileinfo );
		if ( handle != -1 ) {
			_findclose( handle );
			if ( fileinfo.attrib & _A_SUBDIR ) {
				if ( _chdir( filter ) ) {
					Com_Printf( "%s\n\n", strerror( errno ) );
					return;
				}
				strcat( dir, filter );
				strcpy( filter, "*.*" );
			}
		}
	}

	memset( curdir, 0, sizeof( curdir ) );
	strncpy( curdir, Sys_Cwd(), sizeof( curdir ) );
	totalsize = 0;
	Com_Printf( "\n Directory of %s\n\n", curdir );

	numfiles = 0;
	handle = _findfirst( filter, &fileinfo );
	if ( handle != -1 ) {
		do {
			if ( ( fileinfo.attrib & dirattrinclude ) == dirattrinclude && !( fileinfo.attrib & dirattrexclude ) ) {
				numfiles++;
				totalsize += fileinfo.size;
			}
		} while ( !_findnext( handle, &fileinfo ) );
		_findclose( handle );
	}

	if ( numfiles ) {
		files = Z_Malloc( numfiles * sizeof( struct _finddata_t ) );
		count = 0;
		text[0] = 0;
		handle = _findfirst( filter, files );
		if ( handle != -1 ) {
			file = files;
			do {
				if ( ( file->attrib & dirattrinclude ) == dirattrinclude && !( file->attrib & dirattrexclude ) ) {
					count++;
					file++;
					if ( count >= numfiles ) {
						break;
					}
				}
			} while ( !_findnext( handle, file ) );

			if ( numdirsortfuncs ) {
				qsort( files, numfiles, sizeof( struct _finddata_t ), FS_DosDirCompare );
			}

			for ( i = 0 ; i < numfiles ; i++ ) {
				t = _localtime64( &files[i].time_write );
				sprintf( line, "%2d/%02d/%04d %2d:%02d%c ", t->tm_mon + 1, t->tm_mday, t->tm_year + 1900,
					( t->tm_hour + 12 ) % 12, t->tm_min, ( t->tm_hour >= 12 ) ? 'p' : 'a' );
				strcat( text, line );
				if ( files[i].attrib & _A_SUBDIR ) {
					sprintf( line, "%6s", "<dir>" );
				} else if ( files[i].size > 1024 * 1024 ) {
					sprintf( line, "%5.1fm", ( float )files[i].size / ( 1024.0 * 1024.0 ) );
				} else {
					sprintf( line, "%5.1fk", ( float )files[i].size / 1024.0 );
				}
				strcat( text, line );
				sprintf( line, " %-14s", files[i].name );
				strcat( text, line );
				strcat( text, "\n" );
				if ( strlen( text ) > 512 ) {
					Com_Printf( "%s", text );
					text[0] = 0;
				}
			}

			sprintf( line, " %d file(s)   %d bytes\n\n", numfiles, totalsize );
			strcat( text, line );
			Com_Printf( "%s", text );
		} else {
			Com_Printf( "%s : %s\n\n", filter, strerror( errno ) );
		}

		_findclose( handle );
		_chdir( olddir );
		_chdrive( drive );
		Z_Free( files );
	} else {
		Com_Printf( "No files found\n" );
	}
}
#endif

//===========================================================================


static int paksort( const void *a, const void *b ) {
	char	*aa, *bb;

	aa = *(char **)a;
	bb = *(char **)b;

	return strcmp( aa, bb );
}

/*
================
FS_AddGameDirectory

Sets fs_gamedir, adds the directory to the head of the path,
then loads the zip headers
================
*/
#define	MAX_PAKFILES	1024
static void FS_AddGameDirectory( const char *path, const char *dir ) {
	int				i;
	searchpath_t	*search;
	pack_t			*pak;
	char			*pakfile;
	int				numfiles;
	char			**pakfiles;
	char			*sorted[MAX_PAKFILES];
	const char		*localized;

	Q_strncpyz( fs_gamedir, dir, sizeof( fs_gamedir ) );

	//
	// add the directory to the search path
	//
#ifdef ALICE_VITA
	// Mount only archives from the other title. Its loose files, options
	// and save directory must never enter the native search path.
	if ( !Q_stricmp( path, fs_basepath->string ) )
#endif
	{
		search = Z_Malloc (sizeof(searchpath_t));
		search->dir = Z_Malloc( sizeof( *search->dir ) );

		Q_strncpyz( search->dir->path, path, sizeof( search->dir->path ) );
		Q_strncpyz( search->dir->gamedir, dir, sizeof( search->dir->gamedir ) );
		search->next = fs_searchpaths;
		fs_searchpaths = search;
	}

	// find all pak files in this directory
	pakfile = FS_BuildOSPath( path, dir, "" );
	pakfile[ strlen(pakfile) - 1 ] = 0;	// strip the trailing slash

	pakfiles = Sys_ListFiles( pakfile, ".pk3", &numfiles );

	// sort them so that later alphabetic matches override
	// earlier ones.  This makes pak1.pk3 override pak0.pk3
	if ( numfiles > MAX_PAKFILES ) {
		numfiles = MAX_PAKFILES;
	}
	for ( i = 0 ; i < numfiles ; i++ ) {
		sorted[i] = pakfiles[i];
	}

	qsort( sorted, numfiles, 4, paksort );

	localized = Loc_GetLanguagePak();
	if ( localized && numfiles < MAX_PAKFILES ) {
		sorted[numfiles++] = ( char * )localized;
	}

	for ( i = 0 ; i < numfiles ; i++ ) {
		if ( !fs_remasteredmodels->integer && !Q_stricmp( sorted[i], "pak5_mod.pk3" ) ) {
			continue;
		}
		pakfile = FS_BuildOSPath( path, dir, sorted[i] );
		if ( ( pak = FS_LoadZipFile( pakfile ) ) == 0 )
			continue;
#ifdef ALICE_VITA
		if ( localized && sorted[i] == localized ) {
			fs_langPak = pak;
		}
#endif
		search = Z_Malloc (sizeof(searchpath_t));
		search->pack = pak;
		search->next = fs_searchpaths;
		fs_searchpaths = search;
	}

	Sys_FreeFileList( pakfiles );

	pakfile = FS_BuildOSPath( path, dir, Loc_GetLanguageDir() );
	pakfiles = Sys_ListFiles( pakfile, ".pk3", &numfiles );

	if ( numfiles > MAX_PAKFILES ) {
		numfiles = MAX_PAKFILES;
	}
	for ( i = 0 ; i < numfiles ; i++ ) {
		sorted[i] = pakfiles[i];
	}

	qsort( sorted, numfiles, 4, paksort );

	for ( i = 0 ; i < numfiles ; i++ ) {
		pakfile = FS_BuildOSPath( path, dir, va( "%s/%s", Loc_GetLanguageDir(), sorted[i] ) );
		if ( ( pak = FS_LoadZipFile( pakfile ) ) == 0 )
			continue;
		search = Z_Malloc (sizeof(searchpath_t));
		search->pack = pak;
		search->next = fs_searchpaths;
		fs_searchpaths = search;
	}

	// done
	Sys_FreeFileList( pakfiles );
}

/*
================
FS_Shutdown

Frees all resources and closes all files
================
*/
void FS_Shutdown( void ) {
	searchpath_t	*p, *next;

#ifdef ALICE_VITA
	FS_VitaLateData( NULL );
#endif
	// free everything
	for ( p = fs_searchpaths ; p ; p = next ) {
		next = p->next;

		if ( p->pack ) {
			unzClose(p->pack->handle);
			Z_Free( p->pack->buildBuffer );
			Z_Free( p->pack );
		}
		if ( p->dir ) {
			Z_Free( p->dir );
		}
		Z_Free( p );
	}

	// any FS_ calls will now be an error until reinitialized
	fs_searchpaths = NULL;
#ifdef ALICE_VITA
	fs_langPak = NULL;
	fs_neg_invalidate( &fs_vitaNegCache );
#endif

	Cmd_RemoveCommand( "path" );
	Cmd_RemoveCommand( "dir" );
	Cmd_RemoveCommand( "cd" );
	Cmd_RemoveCommand( "touchFile" );
}

#ifdef ALICE_VITA
// Only used between completed menu frames. Release the sole persistent
// app0: handle before unmount, keeping its index for a byte-exact rollback.
static pack_t *pausedUI;

int FS_VitaPauseUI( void ) {
	for ( searchpath_t *p = fs_searchpaths; p; p = p->next ) {
		if ( !p->pack || strcmp( p->pack->pakFilename, "app0:base/pak9_vita_ui.pk3" ) ) continue;
		if ( ((unz_s *)p->pack->handle)->pfile_in_zip_read ) return 0;
		pausedUI = p->pack;
		unzClose( pausedUI->handle );
		pausedUI->handle = NULL;
		return 1;
	}
	return 0;
}

int FS_VitaResumeUI( int unmounted ) {
	if ( unmounted )
		Q_strncpyz( pausedUI->pakFilename, "ux0:app/ALICE1001/base/pak9_vita_ui.pk3",
		            sizeof( pausedUI->pakFilename ) );
	pausedUI->handle = unzOpen( pausedUI->pakFilename );
	int ok = pausedUI->handle != NULL;
	pausedUI = NULL;
	return ok;
}
#endif

/*
================
FS_Startup
================
*/
static void FS_Startup( const char *gameName ) {
	char	*path;

	Com_Printf( "----- FS_Startup -----\n" );
#ifdef ALICE_VITA
	fs_langPak = NULL;
#endif

	fs_debug = Cvar_Get( "fs_debug", "0", 0 );
	fs_copyfiles = Cvar_Get( "fs_copyfiles", "0", CVAR_INIT );
	fs_cdpath = Cvar_Get ("fs_cdpath", Sys_DefaultCDPath(), CVAR_INIT );
	fs_basepath = Cvar_Get ("fs_basepath", Sys_DefaultBasePath(), CVAR_INIT );
	fs_gamedirvar = Cvar_Get ("fs_game", "", CVAR_INIT|CVAR_SERVERINFO );
	fs_restrict = Cvar_Get ("fs_restrict", "", CVAR_INIT );
	fs_remasteredmodels = Cvar_Get ("fs_remasteredmodels", "1", CVAR_ARCHIVE );

	// add search path elements in reverse priority order
	if (fs_cdpath->string[0]) {
		FS_AddGameDirectory( fs_cdpath->string, gameName );
	}
	FS_AddGameDirectory( fs_basepath->string, gameName );
#ifdef ALICE_VITA
	if ( !Q_stricmp( gameName, BASEGAME ) ) {
		pack_t *uiPak = FS_LoadZipFile( "app0:base/pak9_vita_ui.pk3" );
		if ( uiPak ) {
			searchpath_t *uiSearch = Z_Malloc( sizeof( searchpath_t ) );
			uiSearch->pack = uiPak;
			uiSearch->next = fs_searchpaths;
			fs_searchpaths = uiSearch;
		}
	}
#endif

	// check for additional game folder for mods
	if ( fs_gamedirvar->string[0] && !Q_stricmp( gameName, BASEGAME ) && Q_stricmp( fs_gamedirvar->string, gameName ) ) {
		if (fs_cdpath->string[0]) {
			FS_AddGameDirectory(fs_cdpath->string, fs_gamedirvar->string);
		}
		FS_AddGameDirectory(fs_basepath->string, fs_gamedirvar->string);
	}

	fs_mapdir = Cvar_Get( "mapdir", "", 0 );
	path = FS_BuildOSPath( fs_basepath->string, fs_gamedir, "/maps/" );
	fs_filedir = Cvar_Get( "fs_filedir", path, 0 );

	// add our commands
	Cmd_AddCommand ("path", FS_Path_f);
#ifdef ALICE_VITA
	Cmd_AddCommand ("dir", FS_Dir_f );
#else
	Cmd_AddCommand ("dir", FS_DosDir_f );
	Cmd_AddCommand ("cd", FS_ChangeDir_f );
#endif
	Cmd_AddCommand ("touchFile", FS_TouchFile_f );

	// print the current search paths
	FS_Path_f();
#ifdef ALICE_VITA
	fs_neg_invalidate( &fs_vitaNegCache );
#endif

	Com_Printf( "----------------------\n" );
}

void FS_SetRestrictions( void ) {
}

const char *FS_PureServerString( void ) {
	static char	info[MAX_INFO_STRING];
	searchpath_t	*search;

	info[0] = 0;

	for ( search = fs_searchpaths ; search ; search = search->next ) {
		// is the element a pak file?
		if ( search->pack ) {
			Q_strcat( info, sizeof( info ), va("%i ", search->pack->checksum ) );
		}
	}

	return info;
}

void FS_SetPureServerString( const char *paks ) {
	int		i, c;

	Cmd_TokenizeString( paks );

	c = Cmd_Argc();
	if ( c > MAX_SEARCH_PATHS ) {
		c = MAX_SEARCH_PATHS;
	}

	fs_numServerPaks = c;

	for ( i = 0 ; i < c ; i++ ) {
		fs_serverPaks[i] = atoi( Cmd_Argv( i ) );
	}
}

int		FS_FOpenFileByMode( const char *qpath, fileHandle_t *f, fsMode_t mode ) {
	int		r;
	qboolean	sync;

	sync = qfalse;

	switch( mode ) {
	case FS_READ:
		r = FS_FOpenFileRead( qpath, f, qtrue, qfalse );
		break;
	case FS_WRITE:
		*f = FS_FOpenFileWrite( qpath );
		r = 0;
		break;
	case FS_APPEND_SYNC:
		sync = qtrue;
	case FS_APPEND:
		*f = FS_FOpenFileAppend( qpath );
		r = 0;
		break;
	default:
		Com_Error( ERR_FATAL, "FSH_FOpenFile: bad mode" );
		return -1;
	}

	if ( *f ) {
		if (fsh[*f].zipFile == qtrue) {
			fsh[*f].baseOffset = unztell(fsh[*f].handleFiles.file.z);
		} else {
			fsh[*f].baseOffset = ftell(fsh[*f].handleFiles.file.o);
		}
		fsh[*f].fileSize = r;
	}
	fsh[*f].handleSync = sync;

	return r;
}

int		FS_FTell( fileHandle_t f ) {
	if ( fsh[f].memoryFile == 1 ) {
		return fsh[f].memoryPos;
	}
	if (fsh[f].zipFile == qtrue) {
		if ( !unzIsCurrentFileOpen( fsh[f].handleFiles.file.z ) ) {
			Com_Error( ERR_FATAL, "Tried to read from a zip file %s that was not open\n", fsh[f].name );
		}
		return unztell(fsh[f].handleFiles.file.z);
	} else {
		return ftell(fsh[f].handleFiles.file.o);
	}
}

void	FS_Flush( fileHandle_t f ) {
	fflush(fsh[f].handleFiles.file.o);
}

void FS_FileTime( const char *filename, char *date, char *size ) {
#ifdef ALICE_VITA
	struct stat info;
	struct tm local;
	date[0] = size[0] = 0;
	if ( stat( FS_BuildOSPath( fs_basepath->string, fs_gamedir, filename ), &info ) == 0 &&
	     localtime_r( &info.st_mtime, &local ) ) {
		sprintf( date, "%2d/%02d/%04d %2d:%02d%c", local.tm_mon + 1, local.tm_mday, local.tm_year + 1900,
			( local.tm_hour + 12 ) % 12, local.tm_min, local.tm_hour >= 12 ? 'p' : 'a' );
		sprintf( size, "%ld", (long)info.st_size );
	}
#else
	struct _finddata_t	fileinfo;
	long			handle;
	struct tm		*t;
	char			*ospath;

	date[0] = 0;
	size[0] = 0;

	ospath = FS_BuildOSPath( fs_basepath->string, fs_gamedir, filename );
	handle = _findfirst( ospath, &fileinfo );
	if ( handle != -1 ) {
		t = _localtime64( &fileinfo.time_write );
		sprintf( date, "%2d/%02d/%04d %2d:%02d%c", t->tm_mon + 1, t->tm_mday, t->tm_year + 1900,
			( t->tm_hour + 12 ) % 12, t->tm_min, ( t->tm_hour >= 12 ) ? 'p' : 'a' );
		sprintf( size, "%d", fileinfo.size );
	}
	_findclose( handle );
#endif
}

int FS_FileNewer( const char *src, const char *dest ) {
	struct stat	sourceinfo;
	struct stat	destinfo;

	if ( stat( FS_BuildOSPath( fs_basepath->string, fs_gamedir, src ), &sourceinfo ) == -1 ) {
		return 0;
	}
	if ( stat( FS_BuildOSPath( fs_basepath->string, fs_gamedir, dest ), &destinfo ) == -1 ) {
		return 1;
	}
	return sourceinfo.st_mtime - destinfo.st_mtime;
}

void FS_DeleteFile( const char *filename ) {
#ifdef ALICE_VITA
	Vita_SaveBarrier( filename );
#endif
	char	*ospath;

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	ospath = FS_BuildOSPath( fs_basepath->string, fs_gamedir, filename );
	if ( fs_debug->integer ) {
		Com_Printf( "FS_DeleteFile: %s\n", ospath );
	}
	remove( ospath );
}

int FS_FreeDiskSpaceKB( void ) {
#ifdef ALICE_VITA
	// Safe apps can query the mounted volume through AppMgr even when
	// the device control command isn't permitted. A full volume (zero
	// available with a valid capacity) must still fail the save check.
	uint64_t capacity = 0, available = 0;
	int status = sceAppMgrGetDevInfo( "ux0:", &capacity, &available );
	if ( status < 0 || !capacity || available > capacity ) {
		SceIoDevInfo info = { 0 };
		int rc = sceIoDevctl( "ux0:", 0x3001, NULL, 0, &info, sizeof( info ) );
		if ( rc < 0 || info.max_size <= 0 || info.free_size < 0 || info.free_size > info.max_size ) {
			Com_Printf( "VITA: ux0 space query failed (AppMgr=%x, devctl=%x)\n", status, rc );
			return 0;
		}
		available = info.free_size;
	}
	return ( available >> 10 ) > INT_MAX ? INT_MAX : (int)( available >> 10 );
#else
	const char		*path;
	char			drive[4];
	ULARGE_INTEGER	freeBytesAvailable;
	ULARGE_INTEGER	totalNumberOfBytes;
	ULARGE_INTEGER	totalNumberOfFreeBytes;
	DWORD			sectorsPerCluster;
	DWORD			bytesPerSector;
	DWORD			numberOfFreeClusters;
	DWORD			totalNumberOfClusters;
	unsigned __int64	kb;
	int				result;
	BOOL ( WINAPI *pGetDiskFreeSpaceEx )( LPCSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER );

	result = 2048;
	path = Com_GetMyGamesPath();
	if ( path[1] == ':' ) {
		drive[0] = path[0];
		drive[1] = path[1];
		drive[2] = '\\';
		drive[3] = 0;
	}

	freeBytesAvailable.QuadPart = 0;
	totalNumberOfBytes.QuadPart = 0;
	totalNumberOfFreeBytes.QuadPart = 0;

	pGetDiskFreeSpaceEx = ( BOOL ( WINAPI * )( LPCSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER ) )
		GetProcAddress( GetModuleHandleA( "kernel32.dll" ), "GetDiskFreeSpaceExA" );
	if ( pGetDiskFreeSpaceEx ) {
		if ( pGetDiskFreeSpaceEx( path, &freeBytesAvailable, &totalNumberOfBytes, &totalNumberOfFreeBytes ) ) {
			kb = freeBytesAvailable.QuadPart >> 10;
			if ( kb > 0x7fffffff ) {
				result = 0x7fffffff;
			} else {
				result = ( int )kb;
			}
		}
	} else {
		if ( GetDiskFreeSpaceA( drive, &sectorsPerCluster, &bytesPerSector, &numberOfFreeClusters, &totalNumberOfClusters ) ) {
			kb = ( ( unsigned __int64 )sectorsPerCluster * bytesPerSector * numberOfFreeClusters ) >> 10;
			if ( kb > 0x7fffffff ) {
				result = 0x7fffffff;
			} else {
				result = ( int )kb;
			}
		}
	}
	return result;
#endif
}

void FS_CopyGameFile( const char *fromPath, const char *toPath ) {
	char	frompath[MAX_OSPATH];
	char	topath[MAX_OSPATH];

	strcpy( frompath, FS_BuildOSPath( fs_basepath->string, fs_gamedir, fromPath ) );
	strcpy( topath, FS_BuildOSPath( fs_basepath->string, fs_gamedir, toPath ) );
	FS_CopyFile( frompath, topath );
#ifdef ALICE_VITA
	fs_neg_invalidate_for_write( &fs_vitaNegCache, toPath );
#endif
}

int FS_ReadFileEx( const char *qpath, void **buffer, qboolean quiet ) {
	fileHandle_t	h;
	byte*			buf;
	qboolean		isConfig;
	int				len;

	buf = NULL;	// quiet compiler warning

	if ( !fs_searchpaths ) {
		Com_Error( ERR_FATAL, "Filesystem call made without initialization\n" );
	}

	if ( !qpath || !qpath[0] ) {
		Com_Error( ERR_FATAL, "FS_ReadFile with empty name\n" );
	}

	if ( !Q_stricmp( qpath, fs_cachedFile ) ) {
		if ( fs_debug->integer ) {
			Com_Printf( "FS_ReadFile: %s found in cache\n", qpath );
		}
		len = fs_cachedFileLength;
		if ( buffer ) {
			buf = fs_cachedFileBuffer;
			fs_cachedFile[0] = 0;
			fs_cachedFileBuffer = NULL;
			fs_cachedFileLength = 0;
			*buffer = buf;
		}
		return len;
	}

	// if this is a .cfg file and we are playing back a journal, read
	// it from the journal file
	if ( strstr( qpath, ".cfg" ) ) {
		isConfig = qtrue;
		if ( com_journal && com_journal->integer == 2 ) {
			int		r;

			fs_loadCount++;
			fs_loadStack++;

			Com_Printf( "Loading %s from journal file.\n", qpath );
			r = FS_Read( &len, sizeof( len ), com_journalDataFile );
			if ( r != sizeof( len ) ) {
				*buffer = NULL;
				return -1;
			}

			buf = Hunk_AllocateTempMemory(len+1);
			*buffer = buf;

			r = FS_Read( buf, len, com_journalDataFile );
			if ( r != len ) {
				Com_Error( ERR_FATAL, "Read from journalDataFile failed" );
			}

			// guarantee that it will have a trailing 0 for string operations
			buf[len] = 0;

			return len;
		}
	} else {
		isConfig = qfalse;
	}

#ifdef ALICE_VITA
	// Preserve FS_ReadFile ownership for camera scripts and lightstyle TGAs.
	if ( buffer && ( !strncmp( qpath, "cams/", 5 ) || !strncmp( qpath, "gfx/light/", 10 ) ) ) {
		byte *data = vita_late_take( qpath, &len );
		if ( data ) {
			fs_loadCount++;
			fs_loadStack++;
			buf = Hunk_AllocateTempMemory( len + 1 );
			memcpy( buf, data, len );
			buf[len] = 0;
			free( data );
			*buffer = buf;
			return len;
		}
	}
#endif
	// look for it in the filesystem or pack files
	len = FS_FOpenFileRead( qpath, &h, qfalse, quiet );
	if ( h == 0 ) {
		if ( buffer ) {
			*buffer = NULL;
		}
		return -1;
	}

	if ( !buffer ) {
		FS_FCloseFile( h);
		return len;
	}

	fs_loadCount++;
	fs_loadStack++;

	buf = Hunk_AllocateTempMemory(len+1);
	*buffer = buf;

	FS_Read (buf, len, h);

	// guarantee that it will have a trailing 0 for string operations
	buf[len] = 0;
	FS_FCloseFile( h );

	// if we are journalling and it is a config file, write it to the journal file
	if ( isConfig && com_journal && com_journal->integer == 1 ) {
		Com_Printf( "Writing %s to journal file.\n", qpath );
		FS_Write( &len, sizeof( len ), com_journalDataFile );
		FS_Write( buf, len, com_journalDataFile );
		FS_Flush( com_journalDataFile );
	}
	return len;
}

/*
============
FS_ReadFile

Filename are relative to the quake search path
a null buffer will just return the file length without loading
============
*/
int FS_ReadFile( const char *qpath, void **buffer ) {
	return FS_ReadFileEx( qpath, buffer, qfalse );
}

int FS_ReadFileAndCache( const char *qpath, void **buffer ) {
	return FS_ReadFile( qpath, buffer );
}

/*
================
FS_InitFilesystem

Called only at inital startup, not when the filesystem
is resetting due to a game change
================
*/
void FS_InitFilesystem( void ) {
	// allow command line parms to override our defaults
	// we have to specially handle this, because normal command
	// line variable sets don't happen until after the filesystem
	// has already been initialized
	Com_StartupVariable( "fs_cdpath" );
	Com_StartupVariable( "fs_basepath" );
	Com_StartupVariable( "fs_game" );
	Com_StartupVariable( "fs_copyfiles" );
	Com_StartupVariable( "fs_restrict" );

	// try to start up normally
	FS_Startup( BASEGAME );

	// if we can't find default.cfg, assume that the paths are
	// busted and error out now, rather than getting an unreadable
	// graphics screen when the font fails to load
	if ( FS_ReadFile( "default.cfg", NULL ) <= 0 ) {
		Com_Error( ERR_FATAL, "Couldn't load default.cfg" );
	}
}

/*
================
FS_Restart
================
*/
void FS_Restart( void ) {
	// free anything we currently have loaded
	FS_Shutdown();

	// try to start up normally
	FS_Startup( BASEGAME );

	// if we can't find default.cfg, assume that the paths are
	// busted and error out now, rather than getting an unreadable
	// graphics screen when the font fails to load
	if ( FS_ReadFile( "default.cfg", NULL ) <= 0 ) {
		Com_Error( ERR_FATAL, "Couldn't load default.cfg" );
	}
}
