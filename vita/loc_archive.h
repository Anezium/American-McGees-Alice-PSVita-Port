#ifndef ALICE_VITA_LOC_ARCHIVE_H
#define ALICE_VITA_LOC_ARCHIVE_H

#include "loc.h"

#ifdef __cplusplus
extern "C" {
#endif
#include "unzip.h"

// Read a bundled member directly from a ZIP/PK3 archive with full length and
// ZIP CRC-32 verification. Calls unzGoToFirstFile() before unzLocateFile()
// because this engine's unzOpen() leaves current_file_ok uninitialized.
static inline unsigned char *vita_loc_read_zip_member( const char *zipPath, const char *member, size_t *outLen ) {
	*outLen = 0;
	unzFile uf = unzOpen( zipPath );
	if ( !uf ) {
		return NULL;
	}
	unsigned char *buf = NULL;
	unz_file_info fi;
	if ( unzGoToFirstFile( uf ) != UNZ_OK ||
	     unzLocateFile( uf, member, 1 ) != UNZ_OK ||
	     unzGetCurrentFileInfo( uf, &fi, NULL, 0, NULL, 0, NULL, 0 ) != UNZ_OK ||
	     fi.uncompressed_size < 22u || fi.uncompressed_size > ( 4u << 20 ) ) {
		unzClose( uf );
		return NULL;
	}
	if ( unzOpenCurrentFile( uf ) != UNZ_OK ) {
		unzClose( uf );
		return NULL;
	}
	buf = (unsigned char *)malloc( (size_t)fi.uncompressed_size );
	if ( !buf ) {
		unzCloseCurrentFile( uf );
		unzClose( uf );
		return NULL;
	}
	size_t total = 0;
	int ok = 1;
	while ( total < (size_t)fi.uncompressed_size ) {
		int got = unzReadCurrentFile( uf, buf + total, (unsigned)( fi.uncompressed_size - total ) );
		if ( got <= 0 ) {
			ok = 0;
			break;
		}
		total += (size_t)got;
	}
	unsigned char extra = 0;
	if ( ok && unzReadCurrentFile( uf, &extra, 1 ) != 0 ) {
		ok = 0;
	}
	int closeErr = unzCloseCurrentFile( uf );
	unzClose( uf );
	if ( !ok || closeErr != UNZ_OK || total != (size_t)fi.uncompressed_size ) {
		free( buf );
		return NULL;
	}
	*outLen = total;
	return buf;
}

// Decompress and CRC-32 verify every dialog/*.tlk entry in the staged bundled
// Italian archive (43 files) using the engine's own unzip.c inflater.
static inline int vita_loc_verify_italian_archive( const char *path ) {
	unzFile uf = unzOpen( path );
	if ( !uf ) {
		return 0;
	}
	unz_global_info gi;
	if ( unzGetGlobalInfo( uf, &gi ) != UNZ_OK || gi.number_entry != 43u ||
	     unzGoToFirstFile( uf ) != UNZ_OK ) {
		unzClose( uf );
		return 0;
	}
	unsigned char chunk[4096];
	unsigned long count = 0;
	int ok = 1;
	for ( ;; ) {
		char name[256];
		unz_file_info fi;
		if ( unzGetCurrentFileInfo( uf, &fi, name, sizeof( name ) - 1, NULL, 0, NULL, 0 ) != UNZ_OK ) {
			ok = 0;
			break;
		}
		name[sizeof( name ) - 1] = '\0';
		size_t nlen = strlen( name );
		if ( nlen <= 11 || vita_loc_strnicmp( name, "dialog/", 7 ) != 0 ||
		     vita_loc_stricmp( name + nlen - 4, ".tlk" ) != 0 || fi.uncompressed_size == 0 ) {
			ok = 0;
			break;
		}
		if ( unzOpenCurrentFile( uf ) != UNZ_OK ) {
			ok = 0;
			break;
		}
		unsigned long readTotal = 0;
		for ( ;; ) {
			int got = unzReadCurrentFile( uf, chunk, sizeof( chunk ) );
			if ( got < 0 ) {
				ok = 0;
				break;
			}
			if ( got == 0 ) {
				break;
			}
			readTotal += (unsigned long)got;
		}
		if ( unzCloseCurrentFile( uf ) != UNZ_OK || !ok || readTotal != fi.uncompressed_size ) {
			ok = 0;
			break;
		}
		count++;
		int nextErr = unzGoToNextFile( uf );
		if ( nextErr == UNZ_END_OF_LIST_OF_FILE ) {
			break;
		}
		if ( nextErr != UNZ_OK ) {
			ok = 0;
			break;
		}
	}
	unzClose( uf );
	return ( ok && count == 43u ) ? 1 : 0;
}

#ifdef __cplusplus
}
#endif

#endif // ALICE_VITA_LOC_ARCHIVE_H
