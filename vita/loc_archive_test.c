#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "q_shared.h"
#include "qcommon.h"
#include "loc_archive.h"

// Poison Z_Malloc with zero bytes (and toggleable pattern) so an uninitialized
// unz_s.current_file_ok in unzip.c immediately fails unzLocateFile() if
// unzGoToFirstFile() is ever omitted.
static int g_malloc_fill = 0x00;

void *Z_Malloc( int size ) {
	void *p = malloc( (size_t)( size > 0 ? size : 1 ) );
	assert( p != NULL );
	memset( p, g_malloc_fill, (size_t)( size > 0 ? size : 1 ) );
	return p;
}

void Z_Free( void *ptr ) {
	free( ptr );
}

short LittleShort( short l ) {
	return l;
}

int LittleLong( int l ) {
	return l;
}

void QDECL Com_Printf( const char *fmt, ... ) {
	(void)fmt;
}

void QDECL Sys_Error( const char *error, ... ) {
	va_list ap;
	va_start( ap, error );
	vfprintf( stderr, error, ap );
	va_end( ap );
	fputc( '\n', stderr );
	abort();
}

static void write_file( const char *path, const unsigned char *buf, size_t len ) {
	FILE *f = fopen( path, "wb" );
	assert( f != NULL );
	assert( fwrite( buf, 1, len, f ) == len );
	assert( fclose( f ) == 0 );
}

int main( int argc, char **argv ) {
	assert( argc == 2 );
	const char *ui_pk3 = argv[1];

	// 1. Read bundled Italian archive from real pak9_vita_ui.pk3 with zero-poisoned Z_Malloc.
	g_malloc_fill = 0x00;
	size_t len = 0;
	unsigned char *ita = vita_loc_read_zip_member( ui_pk3, "vita_bundled/pak5_italiano.pk3", &len );
	assert( ita != NULL && len > 40000 );

	// Also verify with 0xAA-poisoned Z_Malloc.
	g_malloc_fill = 0xAA;
	size_t len2 = 0;
	unsigned char *ita2 = vita_loc_read_zip_member( ui_pk3, "vita_bundled/pak5_italiano.pk3", &len2 );
	assert( ita2 != NULL && len2 == len && memcmp( ita, ita2, len ) == 0 );
	free( ita2 );
	g_malloc_fill = 0x00;

	char dir_tmpl[] = "/tmp/alice_loc_archive_XXXXXX";
	char *dir = mkdtemp( dir_tmpl );
	assert( dir != NULL );

	char dst[512];
	snprintf( dst, sizeof( dst ), "%s/pak5_italiano.pk3", dir );

	VitaLocInstallOps ops;
	memset( &ops, 0, sizeof( ops ) );
	ops.check_zip = vita_loc_check_zip_all_entries;
	ops.verify_staged = vita_loc_verify_italian_archive;

	// 2. Corrupted nested .tlk deflate/CRC payload MUST be rejected by vita_loc_verify_italian_archive.
	unsigned char *corrupt_ita = (unsigned char *)malloc( len );
	assert( corrupt_ita != NULL );
	memcpy( corrupt_ita, ita, len );
	// Flip a byte inside the first compressed .tlk payload (well past 30-byte header + filename).
	corrupt_ita[80] ^= 0xFF;
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", corrupt_ita, len, &ops ) == 0 );
	assert( access( dst, F_OK ) != 0 );
	free( corrupt_ita );

	// 3. Corrupted outer pak9_vita_ui.pk3 member MUST be rejected by vita_loc_read_zip_member CRC check.
	FILE *uf = fopen( ui_pk3, "rb" );
	assert( uf != NULL );
	assert( fseek( uf, 0, SEEK_END ) == 0 );
	long ulen = ftell( uf );
	assert( ulen > 0 );
	assert( fseek( uf, 0, SEEK_SET ) == 0 );
	unsigned char *ui_raw = (unsigned char *)malloc( (size_t)ulen );
	assert( ui_raw != NULL );
	assert( fread( ui_raw, 1, (size_t)ulen, uf ) == (size_t)ulen );
	fclose( uf );

	// Locate the stored nested PK3 bytes inside ui_raw and flip a byte.
	unsigned char *pos = NULL;
	for ( long i = 0; i <= ulen - (long)len; i++ ) {
		if ( memcmp( ui_raw + i, ita, 64 ) == 0 && memcmp( ui_raw + i, ita, len ) == 0 ) {
			pos = ui_raw + i;
			break;
		}
	}
	assert( pos != NULL );
	pos[len / 2] ^= 0x01;
	char bad_ui[512];
	snprintf( bad_ui, sizeof( bad_ui ), "%s/bad_ui.pk3", dir );
	write_file( bad_ui, ui_raw, (size_t)ulen );
	size_t bad_len = 0;
	assert( vita_loc_read_zip_member( bad_ui, "vita_bundled/pak5_italiano.pk3", &bad_len ) == NULL );
	assert( unlink( bad_ui ) == 0 );
	free( ui_raw );

	// 4. Clean install of the real bundled Italian archive succeeds and passes all 43 CRC checks.
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", ita, len, &ops ) == 1 );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_OK );
	assert( vita_loc_verify_italian_archive( dst ) == 1 );

	// 5. Engine-readable custom archive with trailing CRLF after EOCD MUST pass check_zip_file,
	//    pass unzOpen/verify, and NEVER be overwritten by the bundled installer.
	unsigned char *with_crlf = (unsigned char *)malloc( len + 2 );
	assert( with_crlf != NULL );
	memcpy( with_crlf, ita, len );
	with_crlf[len] = '\r';
	with_crlf[len + 1] = '\n';
	write_file( dst, with_crlf, len + 2 );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_OK );
	assert( vita_loc_verify_italian_archive( dst ) == 1 );
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", ita, len, &ops ) == 0 );
	struct stat st;
	assert( stat( dst, &st ) == 0 && (size_t)st.st_size == len + 2 );
	free( with_crlf );

	// 6. Malformed archive with 1-byte gap inserted right before EOCD (which breaks unzip.c
	//    effective offsets and would trigger fatal unzGoToFirstFile in files.c) MUST be
	//    classified as VITA_ZIP_CORRUPT and repaired cleanly!
	size_t eocd_off = len - 22;
	assert( ita[eocd_off] == 0x50 && ita[eocd_off + 1] == 0x4b &&
	        ita[eocd_off + 2] == 0x05 && ita[eocd_off + 3] == 0x06 );
	unsigned char *with_gap = (unsigned char *)malloc( len + 1 );
	assert( with_gap != NULL );
	memcpy( with_gap, ita, eocd_off );
	with_gap[eocd_off] = 0x00;
	memcpy( with_gap + eocd_off + 1, ita + eocd_off, 22 );
	write_file( dst, with_gap, len + 1 );
	// Confirm both unzip.c and vita_loc_check_zip_file agree this archive is unusable.
	unzFile gap_uf = unzOpen( dst );
	assert( gap_uf == NULL || unzGoToFirstFile( gap_uf ) != UNZ_OK );
	if ( gap_uf ) unzClose( gap_uf );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_CORRUPT );
	assert( vita_loc_check_zip_all_entries( dst ) == VITA_ZIP_CORRUPT );
	// Confirm installer repairs it cleanly back to the valid 43-entry Italian archive.
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", ita, len, &ops ) == 1 );
	assert( stat( dst, &st ) == 0 && (size_t)st.st_size == len );
	assert( vita_loc_verify_italian_archive( dst ) == 1 );
	free( with_gap );

	// 7. Local-header CRC mismatch at byte offset 14 (entry #0) reproduces unzOpenCurrentFile()
	//    returning UNZ_BADZIPFILE despite unzGoToFirstFile() succeeding. Both validators must
	//    flag it VITA_ZIP_CORRUPT and the installer must repair it cleanly.
	unsigned char *bad_lh0 = (unsigned char *)malloc( len );
	assert( bad_lh0 != NULL );
	memcpy( bad_lh0, ita, len );
	bad_lh0[14] ^= 0x01;
	write_file( dst, bad_lh0, len );
	unzFile lh0_uf = unzOpen( dst );
	assert( lh0_uf != NULL );
	assert( unzGoToFirstFile( lh0_uf ) == UNZ_OK );
	assert( unzOpenCurrentFile( lh0_uf ) == UNZ_BADZIPFILE );
	unzClose( lh0_uf );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_CORRUPT );
	assert( vita_loc_check_zip_all_entries( dst ) == VITA_ZIP_CORRUPT );
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", ita, len, &ops ) == 1 );
	assert( vita_loc_verify_italian_archive( dst ) == 1 );
	free( bad_lh0 );

	// 8. Local-header CRC mismatch on a later entry (entry #20) must be caught by
	//    vita_loc_check_zip_all_entries() and repaired cleanly.
	unsigned char *bad_lh20 = (unsigned char *)malloc( len );
	assert( bad_lh20 != NULL );
	memcpy( bad_lh20, ita, len );
	size_t lh_pos = 0;
	for ( int entry = 0; entry < 20; entry++ ) {
		assert( bad_lh20[lh_pos] == 'P' && bad_lh20[lh_pos + 1] == 'K' &&
		        bad_lh20[lh_pos + 2] == 3 && bad_lh20[lh_pos + 3] == 4 );
		uint32_t csz = vita_loc_le32( bad_lh20 + lh_pos + 18 );
		uint16_t nlen = vita_loc_le16( bad_lh20 + lh_pos + 26 );
		uint16_t xlen = vita_loc_le16( bad_lh20 + lh_pos + 28 );
		lh_pos += 30u + nlen + xlen + csz;
	}
	assert( bad_lh20[lh_pos] == 'P' && bad_lh20[lh_pos + 1] == 'K' &&
	        bad_lh20[lh_pos + 2] == 3 && bad_lh20[lh_pos + 3] == 4 );
	bad_lh20[lh_pos + 14] ^= 0x01;
	write_file( dst, bad_lh20, len );
	assert( vita_loc_check_zip_all_entries( dst ) == VITA_ZIP_CORRUPT );
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", ita, len, &ops ) == 1 );
	assert( vita_loc_verify_italian_archive( dst ) == 1 );
	free( bad_lh20 );

	// 9. Valid custom Italian pack with a different entry count (2 entries + trailing CRLF)
	//    must pass vita_loc_check_zip_all_entries() and be preserved untouched.
	{
		unsigned char custom[512];
		memset( custom, 0, sizeof( custom ) );
		const char *n1 = "dialog/gvillage.tlk";
		const char *b1 = "TALK\n";
		const char *n2 = "dialog/hatter1.tlk";
		const char *b2 = "TALK\n// custom\n";
		size_t nl1 = strlen( n1 ), bl1 = strlen( b1 );
		size_t nl2 = strlen( n2 ), bl2 = strlen( b2 );
		size_t lh1_len = 30 + nl1 + bl1;
		size_t lh2_off = lh1_len;
		size_t lh2_len = 30 + nl2 + bl2;
		size_t cd_off = lh1_len + lh2_len;
		size_t cd1_len = 46 + nl1;
		size_t cd2_len = 46 + nl2;
		size_t cd_len = cd1_len + cd2_len;
		size_t eocd_pos = cd_off + cd_len;
		size_t total_len = eocd_pos + 22 + 2; // + trailing CRLF
		assert( total_len <= sizeof( custom ) );

		// Local header 1 (stored)
		unsigned char *p = custom;
		p[0] = 'P'; p[1] = 'K'; p[2] = 3; p[3] = 4; p[4] = 20;
		p[14] = 0x11; p[15] = 0x22; p[16] = 0x33; p[17] = 0x44;
		p[18] = p[22] = (unsigned char)bl1;
		p[26] = (unsigned char)nl1;
		memcpy( p + 30, n1, nl1 );
		memcpy( p + 30 + nl1, b1, bl1 );

		// Local header 2 (stored)
		unsigned char *p2 = custom + lh2_off;
		p2[0] = 'P'; p2[1] = 'K'; p2[2] = 3; p2[3] = 4; p2[4] = 20;
		p2[14] = 0x55; p2[15] = 0x66; p2[16] = 0x77; p2[17] = 0x88;
		p2[18] = p2[22] = (unsigned char)bl2;
		p2[26] = (unsigned char)nl2;
		memcpy( p2 + 30, n2, nl2 );
		memcpy( p2 + 30 + nl2, b2, bl2 );

		// Central dir 1
		unsigned char *c1 = custom + cd_off;
		c1[0] = 'P'; c1[1] = 'K'; c1[2] = 1; c1[3] = 2; c1[4] = 20; c1[6] = 20;
		memcpy( c1 + 16, p + 14, 12 );
		c1[28] = (unsigned char)nl1;
		memcpy( c1 + 46, n1, nl1 );

		// Central dir 2
		unsigned char *c2 = c1 + cd1_len;
		c2[0] = 'P'; c2[1] = 'K'; c2[2] = 1; c2[3] = 2; c2[4] = 20; c2[6] = 20;
		memcpy( c2 + 16, p2 + 14, 12 );
		c2[28] = (unsigned char)nl2;
		c2[42] = (unsigned char)( lh2_off & 0xff );
		c2[43] = (unsigned char)( ( lh2_off >> 8 ) & 0xff );
		memcpy( c2 + 46, n2, nl2 );

		// EOCD + trailing CRLF
		unsigned char *e = custom + eocd_pos;
		e[0] = 'P'; e[1] = 'K'; e[2] = 5; e[3] = 6;
		e[8] = 2; e[10] = 2;
		e[12] = (unsigned char)( cd_len & 0xff );
		e[13] = (unsigned char)( ( cd_len >> 8 ) & 0xff );
		e[16] = (unsigned char)( cd_off & 0xff );
		e[17] = (unsigned char)( ( cd_off >> 8 ) & 0xff );
		e[22] = '\r'; e[23] = '\n';

		write_file( dst, custom, total_len );
		assert( vita_loc_check_zip_all_entries( dst ) == VITA_ZIP_OK );
		assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", ita, len, &ops ) == 0 );
		assert( stat( dst, &st ) == 0 && (size_t)st.st_size == total_len );
	}

	free( ita );
	assert( unlink( dst ) == 0 );
	assert( rmdir( dir ) == 0 );
	puts( "ALL LOC ARCHIVE ENGINE TESTS PASSED" );
	return 0;
}
