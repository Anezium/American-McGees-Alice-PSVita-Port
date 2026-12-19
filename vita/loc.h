#ifndef ALICE_VITA_LOC_H
#define ALICE_VITA_LOC_H

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

// Matches language_t in q_shared.h.
#define VITA_UI_LANG_INT 0
#define VITA_UI_LANG_DEU 1
#define VITA_UI_LANG_FRA 2
#define VITA_UI_LANG_ESN 3

// Matches SCE_SYSTEM_PARAM_LANG_* in psp2/system_param.h.
#define VITA_SYS_LANG_JAPANESE      0
#define VITA_SYS_LANG_ENGLISH_US    1
#define VITA_SYS_LANG_FRENCH        2
#define VITA_SYS_LANG_SPANISH       3
#define VITA_SYS_LANG_GERMAN        4
#define VITA_SYS_LANG_ITALIAN       5
#define VITA_SYS_LANG_DUTCH         6
#define VITA_SYS_LANG_PORTUGUESE_PT 7
#define VITA_SYS_LANG_RUSSIAN       8
#define VITA_SYS_LANG_KOREAN        9
#define VITA_SYS_LANG_CHINESE_T     10
#define VITA_SYS_LANG_CHINESE_S     11
#define VITA_SYS_LANG_FINNISH       12
#define VITA_SYS_LANG_SWEDISH       13
#define VITA_SYS_LANG_DANISH        14
#define VITA_SYS_LANG_NORWEGIAN     15
#define VITA_SYS_LANG_POLISH        16
#define VITA_SYS_LANG_PORTUGUESE_BR 17
#define VITA_SYS_LANG_ENGLISH_GB    18
#define VITA_SYS_LANG_TURKISH       19

#define VITA_SYS_BIT(id) (1u << (unsigned)(id))

#define VITA_LOC_MAX_PACKS 64

typedef enum {
	VITA_LOC_ENC_WIN1252 = 0,
	VITA_LOC_ENC_WIN1250 = 1,
	VITA_LOC_ENC_WIN1251 = 2
} VitaTextEncoding;

typedef struct {
	char             filename[128];
	char             label[64];
	int              ui_lang;
	VitaTextEncoding encoding;
	unsigned int     sys_lang_mask;
	int              official_rank; // Higher prefers official pack in Auto mode.
} VitaLocPack;

static inline int vita_loc_tolower( int c ) {
	return ( c >= 'A' && c <= 'Z' ) ? ( c - 'A' + 'a' ) : c;
}

static inline int vita_loc_toupper( int c ) {
	return ( c >= 'a' && c <= 'z' ) ? ( c - 'a' + 'A' ) : c;
}

static inline int vita_loc_stricmp( const char *a, const char *b ) {
	while ( *a && *b ) {
		int ca = vita_loc_tolower( (unsigned char)*a );
		int cb = vita_loc_tolower( (unsigned char)*b );
		if ( ca != cb ) {
			return ca - cb;
		}
		a++;
		b++;
	}
	return vita_loc_tolower( (unsigned char)*a ) - vita_loc_tolower( (unsigned char)*b );
}

static inline int vita_loc_strnicmp( const char *a, const char *b, size_t n ) {
	for ( size_t i = 0; i < n; i++ ) {
		int ca = vita_loc_tolower( (unsigned char)a[i] );
		int cb = vita_loc_tolower( (unsigned char)b[i] );
		if ( ca != cb ) {
			return ca - cb;
		}
		if ( !ca ) {
			return 0;
		}
	}
	return 0;
}

static inline void vita_loc_strcpy( char *dst, size_t cap, const char *src ) {
	if ( !cap ) {
		return;
	}
	size_t n = strlen( src );
	if ( n >= cap ) {
		n = cap - 1;
	}
	memcpy( dst, src, n );
	dst[n] = '\0';
}

static inline int vita_loc_is_valid_pk3_name( const char *name ) {
	if ( !name || !name[0] ) {
		return 0;
	}
	size_t len = strlen( name );
	if ( len <= 4 || len >= 120 ) {
		return 0;
	}
	if ( vita_loc_stricmp( name + len - 4, ".pk3" ) != 0 ) {
		return 0;
	}
	for ( size_t i = 0; i < len; i++ ) {
		unsigned char c = (unsigned char)name[i];
		if ( c < 0x20 || c == '/' || c == '\\' || c == ':' ) {
			return 0;
		}
		if ( c == '.' && i + 1 < len && name[i + 1] == '.' ) {
			return 0;
		}
	}
	return 1;
}

typedef enum {
	VITA_ZIP_OK = 0,
	VITA_ZIP_MISSING = 1,
	VITA_ZIP_CORRUPT = 2,
	VITA_ZIP_IO_ERROR = 3
} VitaZipStatus;

static inline uint16_t vita_loc_le16( const unsigned char *p ) {
	return (uint16_t)( (uint16_t)p[0] | ( (uint16_t)p[1] << 8 ) );
}

static inline uint32_t vita_loc_le32( const unsigned char *p ) {
	return (uint32_t)p[0] | ( (uint32_t)p[1] << 8 ) |
	       ( (uint32_t)p[2] << 16 ) | ( (uint32_t)p[3] << 24 );
}

// Verify one central directory entry (46+ bytes at cd) against its 30-byte local file header,
// matching src/qcommon/unzip.c's unzlocal_CheckCurrentFileCoherencyHeader() checks.
static inline VitaZipStatus vita_loc_check_zip_entry_coherency( FILE *fp, const unsigned char *cd,
                                                                size_t cd_rem, uint64_t byte_before,
                                                                uint64_t eff_cd, size_t *out_step ) {
	if ( cd_rem < 46u ) {
		return VITA_ZIP_CORRUPT;
	}
	if ( cd[0] != 0x50 || cd[1] != 0x4b || cd[2] != 0x01 || cd[3] != 0x02 ) {
		return VITA_ZIP_CORRUPT;
	}
	uint16_t cd_method = vita_loc_le16( cd + 10 );
	uint32_t cd_comp = vita_loc_le32( cd + 20 );
	uint16_t name_len = vita_loc_le16( cd + 28 );
	uint16_t extra_len = vita_loc_le16( cd + 30 );
	uint16_t comment_len = vita_loc_le16( cd + 32 );
	uint32_t local_off = vita_loc_le32( cd + 42 );
	size_t step = (size_t)46u + (size_t)name_len + (size_t)extra_len + (size_t)comment_len;
	if ( name_len == 0 || step > cd_rem || ( cd_method != 0 && cd_method != 8 ) ) {
		return VITA_ZIP_CORRUPT;
	}
	uint64_t eff_local = (uint64_t)local_off + byte_before;
	if ( eff_local > eff_cd || eff_cd - eff_local < 30u ) {
		return VITA_ZIP_CORRUPT;
	}
	unsigned char lh[30];
	if ( fseek( fp, (long)eff_local, SEEK_SET ) != 0 ) {
		return VITA_ZIP_IO_ERROR;
	}
	if ( fread( lh, 1, sizeof( lh ), fp ) != sizeof( lh ) ) {
		return ferror( fp ) ? VITA_ZIP_IO_ERROR : VITA_ZIP_CORRUPT;
	}
	if ( lh[0] != 'P' || lh[1] != 'K' || lh[2] != 3 || lh[3] != 4 ) {
		return VITA_ZIP_CORRUPT;
	}
	uint16_t lh_flags = vita_loc_le16( lh + 6 );
	uint16_t lh_method = vita_loc_le16( lh + 8 );
	uint16_t lh_name_len = vita_loc_le16( lh + 26 );
	uint16_t lh_extra_len = vita_loc_le16( lh + 28 );
	if ( lh_method != cd_method || lh_name_len != name_len ) {
		return VITA_ZIP_CORRUPT;
	}
	if ( ( lh_flags & 8u ) == 0u ) {
		// Compare CRC-32, compressed size, and uncompressed size (local +14..+25 vs central +16..+27).
		if ( memcmp( lh + 14, cd + 16, 12 ) != 0 ) {
			return VITA_ZIP_CORRUPT;
		}
	}
	uint64_t data_span = (uint64_t)30u + (uint64_t)lh_name_len + (uint64_t)lh_extra_len + (uint64_t)cd_comp;
	if ( data_span > eff_cd - eff_local ) {
		return VITA_ZIP_CORRUPT;
	}
	if ( out_step ) {
		*out_step = step;
	}
	return VITA_ZIP_OK;
}

// Internal ZIP checker matching src/qcommon/unzip.c (unzOpen + unzGoToFirstFile +
// unzlocal_CheckCurrentFileCoherencyHeader). When check_all_entries is non-zero,
// validates every central directory record and local header in the archive.
static inline VitaZipStatus vita_loc_check_zip_file_ex( const char *ospath, int check_all_entries ) {
	if ( !ospath || !ospath[0] ) {
		return VITA_ZIP_CORRUPT;
	}
	errno = 0;
	FILE *fp = fopen( ospath, "rb" );
	if ( !fp ) {
		return ( errno == ENOENT ) ? VITA_ZIP_MISSING : VITA_ZIP_IO_ERROR;
	}
	if ( fseek( fp, 0, SEEK_END ) != 0 ) {
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	long size = ftell( fp );
	if ( size < 0 ) {
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	if ( size < 22 ) {
		fclose( fp );
		return VITA_ZIP_CORRUPT;
	}
	// Match unzlocal_SearchCentralDir (uMaxBack = 0xffff, scanning backward from EOF).
	long max_back = size < 0xffffL ? size : 0xffffL;
	unsigned char *buf = (unsigned char *)malloc( (size_t)max_back );
	if ( !buf ) {
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	long tail_start = size - max_back;
	if ( fseek( fp, tail_start, SEEK_SET ) != 0 ) {
		free( buf );
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	if ( fread( buf, 1, (size_t)max_back, fp ) != (size_t)max_back ) {
		int io_err = ferror( fp );
		free( buf );
		fclose( fp );
		return io_err ? VITA_ZIP_IO_ERROR : VITA_ZIP_CORRUPT;
	}
	// Mirror unzlocal_SearchCentralDir: stop at the last PK\x05\x06 signature in the tail.
	long eocd_pos = 0;
	for ( long i = max_back - 4; i >= 0; i-- ) {
		if ( buf[i] == 0x50 && buf[i + 1] == 0x4b &&
		     buf[i + 2] == 0x05 && buf[i + 3] == 0x06 ) {
			eocd_pos = tail_start + i;
			break;
		}
	}
	if ( eocd_pos == 0 || eocd_pos + 22L > size ) {
		free( buf );
		fclose( fp );
		return VITA_ZIP_CORRUPT;
	}
	const unsigned char *eocd = buf + ( eocd_pos - tail_start );
	uint16_t disk = vita_loc_le16( eocd + 4 );
	uint16_t cd_disk = vita_loc_le16( eocd + 6 );
	uint16_t entries_disk = vita_loc_le16( eocd + 8 );
	uint16_t entries_total = vita_loc_le16( eocd + 10 );
	uint32_t cd_size = vita_loc_le32( eocd + 12 );
	uint32_t cd_offset = vita_loc_le32( eocd + 16 );
	free( buf );

	uint64_t cd_end = (uint64_t)cd_offset + (uint64_t)cd_size;
	if ( disk != 0 || cd_disk != 0 ||
	     entries_disk == 0 || entries_total != entries_disk ||
	     cd_size < 46u || cd_end > (uint64_t)eocd_pos ) {
		fclose( fp );
		return VITA_ZIP_CORRUPT;
	}
	uint64_t byte_before = (uint64_t)eocd_pos - cd_end;
	uint64_t eff_cd = (uint64_t)cd_offset + byte_before;

	if ( !check_all_entries ) {
		unsigned char cd[46];
		if ( fseek( fp, (long)eff_cd, SEEK_SET ) != 0 ) {
			fclose( fp );
			return VITA_ZIP_IO_ERROR;
		}
		if ( fread( cd, 1, sizeof( cd ), fp ) != sizeof( cd ) ) {
			int io_err = ferror( fp );
			fclose( fp );
			return io_err ? VITA_ZIP_IO_ERROR : VITA_ZIP_CORRUPT;
		}
		VitaZipStatus st = vita_loc_check_zip_entry_coherency( fp, cd, (size_t)cd_size, byte_before, eff_cd, NULL );
		fclose( fp );
		return st;
	}

	if ( cd_size > ( 8u << 20 ) ) {
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	unsigned char *cd_buf = (unsigned char *)malloc( (size_t)cd_size );
	if ( !cd_buf ) {
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	if ( fseek( fp, (long)eff_cd, SEEK_SET ) != 0 ) {
		free( cd_buf );
		fclose( fp );
		return VITA_ZIP_IO_ERROR;
	}
	if ( fread( cd_buf, 1, (size_t)cd_size, fp ) != (size_t)cd_size ) {
		int io_err = ferror( fp );
		free( cd_buf );
		fclose( fp );
		return io_err ? VITA_ZIP_IO_ERROR : VITA_ZIP_CORRUPT;
	}
	size_t pos = 0;
	VitaZipStatus st = VITA_ZIP_OK;
	for ( uint16_t i = 0; i < entries_total; i++ ) {
		size_t step = 0;
		st = vita_loc_check_zip_entry_coherency( fp, cd_buf + pos, (size_t)cd_size - pos,
		                                         byte_before, eff_cd, &step );
		if ( st != VITA_ZIP_OK ) {
			break;
		}
		pos += step;
	}
	if ( st == VITA_ZIP_OK && pos != (size_t)cd_size ) {
		st = VITA_ZIP_CORRUPT;
	}
	free( cd_buf );
	fclose( fp );
	return st;
}

static inline VitaZipStatus vita_loc_check_zip_file( const char *ospath ) {
	return vita_loc_check_zip_file_ex( ospath, 0 );
}

static inline VitaZipStatus vita_loc_check_zip_all_entries( const char *ospath ) {
	return vita_loc_check_zip_file_ex( ospath, 1 );
}

static inline int vita_loc_validate_zip_file( const char *ospath ) {
	return vita_loc_check_zip_file( ospath ) == VITA_ZIP_OK;
}

static inline void vita_loc_titlecase_stem( const char *stem, char *out, size_t cap ) {
	size_t w = 0;
	int new_word = 1;
	for ( const char *p = stem; *p && w + 1 < cap; p++ ) {
		unsigned char c = (unsigned char)*p;
		if ( c == '_' || c == '-' || c == ' ' || c == '\t' ) {
			if ( w > 0 && out[w - 1] != ' ' ) {
				out[w++] = ' ';
			}
			new_word = 1;
		} else {
			if ( new_word ) {
				out[w++] = (char)vita_loc_toupper( c );
				new_word = 0;
			} else {
				out[w++] = (char)vita_loc_tolower( c );
			}
		}
	}
	while ( w > 0 && out[w - 1] == ' ' ) {
		w--;
	}
	out[w] = '\0';
}

static inline int vita_loc_classify( const char *filename, VitaLocPack *out ) {
	if ( !vita_loc_is_valid_pk3_name( filename ) || !out ) {
		return 0;
	}
	memset( out, 0, sizeof( *out ) );
	vita_loc_strcpy( out->filename, sizeof( out->filename ), filename );
	out->ui_lang = VITA_UI_LANG_INT;
	out->encoding = VITA_LOC_ENC_WIN1252;
	out->sys_lang_mask = 0;
	out->official_rank = 0;

	char stem[128];
	size_t stem_len = strlen( filename ) - 4;
	if ( stem_len >= sizeof( stem ) ) {
		stem_len = sizeof( stem ) - 1;
	}
	for ( size_t i = 0; i < stem_len; i++ ) {
		stem[i] = (char)vita_loc_tolower( (unsigned char)filename[i] );
	}
	stem[stem_len] = '\0';

	// Prefix-matched known community packs (matches Looking Glass v2.0 + common naming).
	if ( strncmp( stem, "pak5_dutch", 10 ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Dutch" );
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_DUTCH );
		return 1;
	}
	if ( strncmp( stem, "pak5_italiano", 13 ) == 0 || strncmp( stem, "pak5_italian", 12 ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Italian" );
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN );
		return 1;
	}
	if ( strncmp( stem, "pak5_russian", 12 ) == 0 || strncmp( stem, "russian", 7 ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Russian" );
		out->encoding = VITA_LOC_ENC_WIN1251;
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_RUSSIAN );
		return 1;
	}
	if ( strncmp( stem, "pak5_japanese", 13 ) == 0 || strncmp( stem, "pak5_jp", 7 ) == 0 ||
	     strncmp( stem, "japanese", 8 ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Japanese" );
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE );
		return 1;
	}

	// Official 2000/2011 base_?.pk3 packs.
	if ( strcmp( stem, "base_f" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "French" );
		out->ui_lang = VITA_UI_LANG_FRA;
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_FRENCH );
		out->official_rank = 2;
		return 1;
	}
	if ( strcmp( stem, "base_g" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "German" );
		out->ui_lang = VITA_UI_LANG_DEU;
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_GERMAN );
		out->official_rank = 2;
		return 1;
	}
	if ( strcmp( stem, "base_s" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Spanish" );
		out->ui_lang = VITA_UI_LANG_ESN;
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_SPANISH );
		out->official_rank = 2;
		return 1;
	}
	if ( strcmp( stem, "base_d" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Dutch" );
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_DUTCH );
		out->official_rank = 2;
		return 1;
	}
	if ( strcmp( stem, "base_i" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Italian" );
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN );
		out->official_rank = 2;
		return 1;
	}
	if ( strcmp( stem, "base_j" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Japanese" );
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE );
		out->official_rank = 2;
		return 1;
	}
	if ( strcmp( stem, "base_r" ) == 0 || strcmp( stem, "base_ru" ) == 0 ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), "Russian" );
		out->encoding = VITA_LOC_ENC_WIN1251;
		out->sys_lang_mask = VITA_SYS_BIT( VITA_SYS_LANG_RUSSIAN );
		out->official_rank = 2;
		return 1;
	}

	const char *stripped = stem;
	if ( strncmp( stem, "pak5_", 5 ) == 0 && stem[5] ) {
		stripped = stem + 5;
	} else if ( strncmp( stem, "base_", 5 ) == 0 && stem[5] ) {
		stripped = stem + 5;
	}

	typedef struct {
		const char      *key;
		const char      *label;
		int              ui_lang;
		VitaTextEncoding encoding;
		unsigned int     sys_mask;
	} KnownEntry;

	static const KnownEntry known[] = {
		{ "french",        "French",     VITA_UI_LANG_FRA, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_FRENCH ) },
		{ "francais",      "French",     VITA_UI_LANG_FRA, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_FRENCH ) },
		{ "german",        "German",     VITA_UI_LANG_DEU, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_GERMAN ) },
		{ "deutsch",       "German",     VITA_UI_LANG_DEU, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_GERMAN ) },
		{ "spanish",       "Spanish",    VITA_UI_LANG_ESN, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_SPANISH ) },
		{ "espanol",       "Spanish",    VITA_UI_LANG_ESN, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_SPANISH ) },
		{ "dutch",         "Dutch",      VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_DUTCH ) },
		{ "nl",            "Dutch",      VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_DUTCH ) },
		{ "italian",       "Italian",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN ) },
		{ "italiano",      "Italian",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN ) },
		{ "it",            "Italian",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN ) },
		{ "czech",         "Czech",      VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "cestina",       "Czech",      VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "\xc4\x8d" "e\xc5\xa1tina", "Czech", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "cs",            "Czech",      VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "hungarian",     "Hungarian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "magyar",        "Hungarian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "hun",           "Hungarian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "hu",            "Hungarian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "polish",        "Polish",     VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, VITA_SYS_BIT( VITA_SYS_LANG_POLISH ) },
		{ "polski",        "Polish",     VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, VITA_SYS_BIT( VITA_SYS_LANG_POLISH ) },
		{ "pl",            "Polish",     VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, VITA_SYS_BIT( VITA_SYS_LANG_POLISH ) },
		{ "portuguese",    "Portuguese", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_PT ) | VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_BR ) },
		{ "ptbr",          "Portuguese", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_PT ) | VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_BR ) },
		{ "pt",            "Portuguese", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_PT ) | VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_BR ) },
		{ "russian",       "Russian",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1251, VITA_SYS_BIT( VITA_SYS_LANG_RUSSIAN ) },
		{ "ru",            "Russian",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1251, VITA_SYS_BIT( VITA_SYS_LANG_RUSSIAN ) },
		{ "japanese",      "Japanese",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE ) },
		{ "jp",            "Japanese",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE ) },
		{ "ja",            "Japanese",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE ) },
		{ "slovak",        "Slovak",     VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "slovencina",    "Slovak",     VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "sloven\xc4\x8dina", "Slovak", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "sk",            "Slovak",     VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "croatian",      "Croatian",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "hrvatski",      "Croatian",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "hr",            "Croatian",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "slovenian",     "Slovenian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "slovene",       "Slovenian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "slovenscina",   "Slovenian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "sloven\xc5\xa1\xc4\x8dina", "Slovenian", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "sl",            "Slovenian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "romanian",      "Romanian",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "romana",        "Romanian",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "rom\xc3\xa2n\xc4\x83", "Romanian", VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "ro",            "Romanian",   VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1250, 0 },
		{ "turkish",       "Turkish",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_TURKISH ) },
		{ "tr",            "Turkish",    VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1252, VITA_SYS_BIT( VITA_SYS_LANG_TURKISH ) },
		{ "ukrainian",     "Ukrainian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1251, 0 },
		{ "uk",            "Ukrainian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1251, 0 },
		{ "ua",            "Ukrainian",  VITA_UI_LANG_INT, VITA_LOC_ENC_WIN1251, 0 },
	};

	for ( size_t i = 0; i < sizeof( known ) / sizeof( known[0] ); i++ ) {
		if ( strcmp( stripped, known[i].key ) == 0 ) {
			vita_loc_strcpy( out->label, sizeof( out->label ), known[i].label );
			out->ui_lang = known[i].ui_lang;
			out->encoding = known[i].encoding;
			out->sys_lang_mask = known[i].sys_mask;
			out->official_rank = 1;
			return 1;
		}
	}

	// Prefix fallback for versioned community packs like pak5_polish_v2.pk3 or pak5_czech_fansub.pk3.
	for ( size_t i = 0; i < sizeof( known ) / sizeof( known[0] ); i++ ) {
		size_t klen = strlen( known[i].key );
		if ( klen >= 4 && strncmp( stripped, known[i].key, klen ) == 0 &&
		     ( stripped[klen] == '_' || stripped[klen] == '-' || stripped[klen] == ' ' ) ) {
			vita_loc_titlecase_stem( stripped, out->label, sizeof( out->label ) );
			out->ui_lang = known[i].ui_lang;
			out->encoding = known[i].encoding;
			out->sys_lang_mask = known[i].sys_mask;
			return 1;
		}
	}

	vita_loc_titlecase_stem( stripped, out->label, sizeof( out->label ) );
	if ( !out->label[0] ) {
		vita_loc_strcpy( out->label, sizeof( out->label ), stem );
	}
	return 1;
}

static inline int vita_loc_pack_cmp( const void *a, const void *b ) {
	const VitaLocPack *pa = (const VitaLocPack *)a;
	const VitaLocPack *pb = (const VitaLocPack *)b;
	int ci = vita_loc_stricmp( pa->filename, pb->filename );
	if ( ci != 0 ) {
		return ci;
	}
	return strcmp( pa->filename, pb->filename );
}

static inline void vita_loc_sort_packs( VitaLocPack *packs, int count ) {
	if ( count > 1 ) {
		qsort( packs, (size_t)count, sizeof( VitaLocPack ), vita_loc_pack_cmp );
	}
}

static inline int vita_loc_has_sys_lang( const VitaLocPack *packs, int count, int sys_lang ) {
	if ( !packs || count <= 0 || sys_lang < 0 || sys_lang >= 31 ) {
		return 0;
	}
	unsigned int bit = VITA_SYS_BIT( sys_lang );
	for ( int i = 0; i < count; i++ ) {
		if ( packs[i].sys_lang_mask & bit ) {
			return 1;
		}
	}
	return 0;
}

typedef struct {
	VitaZipStatus ( *check_zip )( const char *path );
	int           ( *verify_staged )( const char *path );
	int           ( *rename_file )( const char *oldpath, const char *newpath );
	int           ( *remove_file )( const char *path );
} VitaLocInstallOps;

// Atomically install a bundled .pk3 pack into loc_dir if not already present and valid.
// Preserves existing files on VITA_ZIP_OK or indeterminate VITA_ZIP_IO_ERROR.
// On confirmed VITA_ZIP_CORRUPT, stages a recoverable .bak swap before publishing so
// even VitaSDK's _rename_r (which unlinks target before sceIoRename) cannot lose data.
// Returns 1 if newly installed, 0 if skipped or failed.
static inline int vita_loc_install_pack_bytes_ex( const char *loc_dir, const char *filename,
                                                  const unsigned char *data, size_t len,
                                                  const VitaLocInstallOps *ops ) {
	if ( !loc_dir || !loc_dir[0] || !vita_loc_is_valid_pk3_name( filename ) || !data || len < 22 ) {
		return 0;
	}
	VitaZipStatus ( *check_fn )( const char * ) = ( ops && ops->check_zip ) ? ops->check_zip : vita_loc_check_zip_file;
	int ( *verify_fn )( const char * ) = ops ? ops->verify_staged : NULL;
	int ( *rename_fn )( const char *, const char * ) = ( ops && ops->rename_file ) ? ops->rename_file : rename;
	int ( *remove_fn )( const char * ) = ( ops && ops->remove_file ) ? ops->remove_file : remove;

	char dst_path[512];
	char tmp_path[512];
	char bak_path[512];
	int dn = snprintf( dst_path, sizeof( dst_path ), "%s/%s", loc_dir, filename );
	int tn = snprintf( tmp_path, sizeof( tmp_path ), "%s/.%s.tmp", loc_dir, filename );
	int bn = snprintf( bak_path, sizeof( bak_path ), "%s/.%s.bak", loc_dir, filename );
	if ( dn <= 0 || (size_t)dn >= sizeof( dst_path ) ||
	     tn <= 0 || (size_t)tn >= sizeof( tmp_path ) ||
	     bn <= 0 || (size_t)bn >= sizeof( bak_path ) ) {
		return 0;
	}
	VitaZipStatus dst_status = check_fn( dst_path );
	if ( dst_status == VITA_ZIP_OK || dst_status == VITA_ZIP_IO_ERROR ) {
		return 0;
	}
	FILE *fp = fopen( tmp_path, "wb" );
	if ( !fp ) {
		return 0;
	}
	int write_ok = ( fwrite( data, 1, len, fp ) == len ) && ( fflush( fp ) == 0 ) && !ferror( fp );
	if ( fclose( fp ) != 0 || !write_ok ) {
		remove_fn( tmp_path );
		return 0;
	}
	if ( check_fn( tmp_path ) != VITA_ZIP_OK ) {
		remove_fn( tmp_path );
		return 0;
	}
	if ( verify_fn && !verify_fn( tmp_path ) ) {
		remove_fn( tmp_path );
		return 0;
	}
	if ( dst_status == VITA_ZIP_CORRUPT ) {
		remove_fn( bak_path );
		if ( rename_fn( dst_path, bak_path ) != 0 ) {
			remove_fn( tmp_path );
			return 0;
		}
		if ( rename_fn( tmp_path, dst_path ) != 0 ) {
			rename_fn( bak_path, dst_path );
			remove_fn( tmp_path );
			return 0;
		}
		remove_fn( bak_path );
		return 1;
	}
	if ( rename_fn( tmp_path, dst_path ) != 0 ) {
		remove_fn( tmp_path );
		return 0;
	}
	return 1;
}

static inline int vita_loc_install_pack_bytes( const char *loc_dir, const char *filename,
                                               const unsigned char *data, size_t len ) {
	return vita_loc_install_pack_bytes_ex( loc_dir, filename, data, len, NULL );
}

// Resolve choice ("auto", "english", "int", exact/ci filename, or shorthand like "fra"/"japanese"/"russian")
// against discovered base/loc/*.pk3 packs. Returns matched index or -1 for built-in English.
static inline int vita_loc_resolve( const char *requested, int sys_lang,
                                    const VitaLocPack *packs, int count ) {
	if ( !packs || count <= 0 ) {
		return -1;
	}
	if ( !requested || !requested[0] || vita_loc_stricmp( requested, "auto" ) == 0 ) {
		if ( sys_lang < 0 || sys_lang >= 31 ) {
			return -1;
		}
		if ( sys_lang == VITA_SYS_LANG_ENGLISH_US || sys_lang == VITA_SYS_LANG_ENGLISH_GB ) {
			return -1;
		}
		unsigned int bit = VITA_SYS_BIT( sys_lang );
		int best = -1;
		for ( int i = 0; i < count; i++ ) {
			if ( packs[i].sys_lang_mask & bit ) {
				if ( best < 0 || packs[i].official_rank > packs[best].official_rank ) {
					best = i;
				}
			}
		}
		return best;
	}
	if ( vita_loc_stricmp( requested, "english" ) == 0 ||
	     vita_loc_stricmp( requested, "int" ) == 0 ||
	     vita_loc_stricmp( requested, "en" ) == 0 ) {
		return -1;
	}

	// Exact filename match first.
	for ( int i = 0; i < count; i++ ) {
		if ( strcmp( packs[i].filename, requested ) == 0 ) {
			return i;
		}
	}
	// Case-insensitive filename match.
	for ( int i = 0; i < count; i++ ) {
		if ( vita_loc_stricmp( packs[i].filename, requested ) == 0 ) {
			return i;
		}
	}

	// Shorthand UI code ("FRA", "DEU", "ESN") or language label ("French", "Japanese", "Russian", etc.).
	int want_ui = -1;
	const char *want_label = NULL;
	if ( vita_loc_stricmp( requested, "fra" ) == 0 || vita_loc_stricmp( requested, "french" ) == 0 ) {
		want_ui = VITA_UI_LANG_FRA;
		want_label = "French";
	} else if ( vita_loc_stricmp( requested, "deu" ) == 0 || vita_loc_stricmp( requested, "german" ) == 0 ) {
		want_ui = VITA_UI_LANG_DEU;
		want_label = "German";
	} else if ( vita_loc_stricmp( requested, "esn" ) == 0 || vita_loc_stricmp( requested, "spanish" ) == 0 ) {
		want_ui = VITA_UI_LANG_ESN;
		want_label = "Spanish";
	} else if ( vita_loc_stricmp( requested, "jp" ) == 0 || vita_loc_stricmp( requested, "ja" ) == 0 ) {
		want_label = "Japanese";
	} else if ( vita_loc_stricmp( requested, "ru" ) == 0 ) {
		want_label = "Russian";
	} else if ( vita_loc_stricmp( requested, "nl" ) == 0 ) {
		want_label = "Dutch";
	} else if ( vita_loc_stricmp( requested, "it" ) == 0 ) {
		want_label = "Italian";
	} else if ( vita_loc_stricmp( requested, "pl" ) == 0 ) {
		want_label = "Polish";
	} else if ( vita_loc_stricmp( requested, "cs" ) == 0 ) {
		want_label = "Czech";
	} else if ( vita_loc_stricmp( requested, "hu" ) == 0 ) {
		want_label = "Hungarian";
	} else if ( vita_loc_stricmp( requested, "pt" ) == 0 || vita_loc_stricmp( requested, "ptbr" ) == 0 ) {
		want_label = "Portuguese";
	} else {
		want_label = requested;
	}

	int best = -1;
	for ( int i = 0; i < count; i++ ) {
		int match = ( want_label && vita_loc_stricmp( packs[i].label, want_label ) == 0 ) ||
		            ( want_ui >= 0 && packs[i].ui_lang == want_ui );
		if ( match ) {
			if ( best < 0 || packs[i].official_rank > packs[best].official_rank ) {
				best = i;
			}
		}
	}
	return best;
}

// =========================================================================
// Codepage tables (Windows-1252, Windows-1250, Windows-1251) & UTF-8 codec
// =========================================================================

static inline uint16_t vita_loc_cp1252_to_u16( unsigned char b ) {
	static const uint16_t low[32] = {
		0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
		0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
		0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
		0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178
	};
	if ( b < 0x80 ) return b;
	if ( b < 0xA0 ) return low[b - 0x80];
	return b;
}

static inline uint16_t vita_loc_cp1250_to_u16( unsigned char b ) {
	static const uint16_t high[128] = {
		0x20AC, 0x0081, 0x201A, 0x0083, 0x201E, 0x2026, 0x2020, 0x2021,
		0x0088, 0x2030, 0x0160, 0x2039, 0x015A, 0x0164, 0x017D, 0x0179,
		0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
		0x0098, 0x2122, 0x0161, 0x203A, 0x015B, 0x0165, 0x017E, 0x017A,
		0x00A0, 0x02C7, 0x02D8, 0x0141, 0x00A4, 0x0104, 0x00A6, 0x00A7,
		0x00A8, 0x00A9, 0x015E, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x017B,
		0x00B0, 0x00B1, 0x02DB, 0x0142, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
		0x00B8, 0x0105, 0x015F, 0x00BB, 0x013D, 0x02DD, 0x013E, 0x017C,
		0x0154, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7,
		0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
		0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7,
		0x0158, 0x016E, 0x00DA, 0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF,
		0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
		0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F,
		0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x00F7,
		0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9
	};
	return b < 0x80 ? (uint16_t)b : high[b - 0x80];
}

static inline uint16_t vita_loc_cp1251_to_u16( unsigned char b ) {
	static const uint16_t high[64] = {
		0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
		0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
		0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
		0x0098, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
		0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
		0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
		0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
		0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457
	};
	if ( b < 0x80 ) return b;
	if ( b < 0xC0 ) return high[b - 0x80];
	return (uint16_t)( 0x0410 + ( b - 0xC0 ) );
}

static inline int vita_loc_u32_to_cp1251( uint32_t cp ) {
	if ( cp < 0x80 ) return (int)cp;
	if ( cp >= 0x0410 && cp <= 0x044F ) return (int)( 0xC0 + ( cp - 0x0410 ) );
	for ( int b = 0x80; b < 0xC0; b++ ) {
		if ( vita_loc_cp1251_to_u16( (unsigned char)b ) == cp ) {
			return b;
		}
	}
	return -1;
}

static inline int vita_loc_utf8_valid( const unsigned char *data, size_t len ) {
	size_t i = 0;
	while ( i < len ) {
		unsigned char c = data[i];
		if ( c < 0x80 ) {
			i++;
		} else if ( ( c & 0xE0 ) == 0xC0 ) {
			if ( i + 1 >= len ) return 0;
			unsigned char c1 = data[i + 1];
			if ( ( c1 & 0xC0 ) != 0x80 ) return 0;
			uint32_t cp = ( (uint32_t)( c & 0x1F ) << 6 ) | (uint32_t)( c1 & 0x3F );
			if ( cp < 0x80 ) return 0;
			i += 2;
		} else if ( ( c & 0xF0 ) == 0xE0 ) {
			if ( i + 2 >= len ) return 0;
			unsigned char c1 = data[i + 1], c2 = data[i + 2];
			if ( ( c1 & 0xC0 ) != 0x80 || ( c2 & 0xC0 ) != 0x80 ) return 0;
			uint32_t cp = ( (uint32_t)( c & 0x0F ) << 12 ) |
			              ( (uint32_t)( c1 & 0x3F ) << 6 ) | (uint32_t)( c2 & 0x3F );
			if ( cp < 0x800 || ( cp >= 0xD800 && cp <= 0xDFFF ) ) return 0;
			i += 3;
		} else if ( ( c & 0xF8 ) == 0xF0 ) {
			if ( i + 3 >= len ) return 0;
			unsigned char c1 = data[i + 1], c2 = data[i + 2], c3 = data[i + 3];
			if ( ( c1 & 0xC0 ) != 0x80 || ( c2 & 0xC0 ) != 0x80 || ( c3 & 0xC0 ) != 0x80 ) return 0;
			uint32_t cp = ( (uint32_t)( c & 0x07 ) << 18 ) |
			              ( (uint32_t)( c1 & 0x3F ) << 12 ) |
			              ( (uint32_t)( c2 & 0x3F ) << 6 ) | (uint32_t)( c3 & 0x3F );
			if ( cp < 0x10000 || cp > 0x10FFFF ) return 0;
			i += 4;
		} else {
			return 0;
		}
	}
	return 1;
}

static inline uint32_t vita_loc_utf8_next( const unsigned char *data, size_t len, size_t *pos ) {
	size_t i = *pos;
	unsigned char c = data[i];
	if ( c < 0x80 ) {
		*pos = i + 1;
		return c;
	}
	if ( ( c & 0xE0 ) == 0xC0 && i + 1 < len ) {
		*pos = i + 2;
		return ( (uint32_t)( c & 0x1F ) << 6 ) | (uint32_t)( data[i + 1] & 0x3F );
	}
	if ( ( c & 0xF0 ) == 0xE0 && i + 2 < len ) {
		*pos = i + 3;
		return ( (uint32_t)( c & 0x0F ) << 12 ) |
		       ( (uint32_t)( data[i + 1] & 0x3F ) << 6 ) | (uint32_t)( data[i + 2] & 0x3F );
	}
	if ( ( c & 0xF8 ) == 0xF0 && i + 3 < len ) {
		*pos = i + 4;
		return ( (uint32_t)( c & 0x07 ) << 18 ) |
		       ( (uint32_t)( data[i + 1] & 0x3F ) << 12 ) |
		       ( (uint32_t)( data[i + 2] & 0x3F ) << 6 ) | (uint32_t)( data[i + 3] & 0x3F );
	}
	*pos = i + 1;
	return '?';
}

// Map a Unicode codepoint to the best Latin-1 byte drawable by stock asrafel/courier-14.
// Exact Latin-1 accents present in retail asrafel are preserved verbatim; Central European
// and missing uppercase glyphs fall back identically to Looking Glass's approximate_glyph().
static inline unsigned char vita_loc_u32_to_latin1_glyph( uint32_t cp ) {
	if ( cp < 0x80 ) {
		return (unsigned char)cp;
	}
	// Characters directly present in retail gfx/fonts/asrafel.tga (plus C7->E7, C5->E5, C6->E6).
	if ( cp == 0x00A1 || cp == 0x00BF ) {
		return (unsigned char)cp;
	}
	if ( ( cp >= 0x00C0 && cp <= 0x00C4 ) ||
	     ( cp >= 0x00C8 && cp <= 0x00CF ) ||
	     ( cp >= 0x00D1 && cp <= 0x00FF ) ) {
		return (unsigned char)cp;
	}
	switch ( cp ) {
	case 0x00A0: return ' ';
	case 0x00C5: return 0xE5; // Å -> å (asrafel is small-caps)
	case 0x00C6: return 0xE6; // Æ -> æ
	case 0x00C7: return 0xE7; // Ç -> ç
	case 0x00D0: return 'D';
	case 0x0170: return 0xDC; // Ű -> Ü
	case 0x0171: return 0xFC; // ű -> ü
	case 0x0150: return 0xD6; // Ő -> Ö
	case 0x0151: return 0xF6; // ő -> ö
	case 0x0102: case 0x0104: return 'A'; // Ă Ą
	case 0x0103: case 0x0105: return 'a'; // ă ą
	case 0x0106: case 0x010C: return 'C'; // Ć Č
	case 0x0107: case 0x010D: return 'c'; // ć č
	case 0x010E: case 0x0110: return 'D'; // Ď Đ
	case 0x010F: case 0x0111: return 'd'; // ď đ
	case 0x0118: case 0x011A: return 'E'; // Ę Ě
	case 0x0119: case 0x011B: return 'e'; // ę ě
	case 0x011E: return 'G'; // Ğ
	case 0x011F: return 'g'; // ğ
	case 0x0130: return 'I'; // İ
	case 0x0131: return 'i'; // ı
	case 0x0139: case 0x013D: case 0x0141: return 'L'; // Ĺ Ľ Ł
	case 0x013A: case 0x013E: case 0x0142: return 'l'; // ĺ ľ ł
	case 0x0143: case 0x0147: return 'N'; // Ń Ň
	case 0x0144: case 0x0148: return 'n'; // ń ň
	case 0x0152: return 'E'; // Œ
	case 0x0153: return 'e'; // œ
	case 0x0154: case 0x0158: return 'R'; // Ŕ Ř
	case 0x0155: case 0x0159: return 'r'; // ŕ ř
	case 0x015A: case 0x015E: case 0x0160: case 0x0218: return 'S'; // Ś Ş Š Ș
	case 0x015B: case 0x015F: case 0x0161: case 0x0219: return 's'; // ś ş š ș
	case 0x0162: case 0x0164: case 0x021A: return 'T'; // Ţ Ť Ț
	case 0x0163: case 0x0165: case 0x021B: return 't'; // ţ ť ț
	case 0x016E: return 'U'; // Ů
	case 0x016F: return 'u'; // ů
	case 0x0178: return 'Y'; // Ÿ
	case 0x0179: case 0x017B: case 0x017D: return 'Z'; // Ź Ż Ž
	case 0x017A: case 0x017C: case 0x017E: return 'z'; // ź ż ž
	case 0x00AB: return '<';
	case 0x00BB: return '>';
	case 0x00B5: return 'u'; // µ
	case 0x00B4: return '\'';
	case 0x00A8: case 0x02DD: return '"';
	case 0x02C7: case 0x02D8: return '^';
	case 0x02DB: case 0x00B8: return ',';
	case 0x02D9: return '.';
	default:
		if ( cp < 0x20 || ( cp >= 0x7F && cp <= 0x9F ) ) {
			return 0;
		}
		return '?';
	}
}

static inline void vita_loc_emit_char( char *out, size_t out_cap, size_t *w, char ch ) {
	if ( *w + 1 < out_cap ) {
		out[*w] = ch;
		( *w )++;
	}
}

static inline void vita_loc_emit_str( char *out, size_t out_cap, size_t *w, const char *s ) {
	while ( *s ) {
		vita_loc_emit_char( out, out_cap, w, *s++ );
	}
}

// Decode a .tlk (or localized text) byte buffer into the 8-bit encoding expected by
// the active bitmap font (Windows-1251 when a Russian pack ships its Cyrillic font,
// otherwise Latin-1/asrafel). Returns output length (excluding NUL).
static inline size_t vita_loc_decode_text( const unsigned char *in, size_t in_len,
                                           VitaTextEncoding legacy_enc, int has_cp1251_font,
                                           char *out, size_t out_cap ) {
	if ( !out || !out_cap ) {
		return 0;
	}
	int is_utf8 = vita_loc_utf8_valid( in, in_len );
	size_t pos = 0;
	if ( is_utf8 && in_len >= 3 && in[0] == 0xEF && in[1] == 0xBB && in[2] == 0xBF ) {
		pos = 3; // Strip UTF-8 BOM.
	}
	size_t w = 0;
	while ( pos < in_len && w + 1 < out_cap ) {
		uint32_t cp;
		if ( is_utf8 ) {
			cp = vita_loc_utf8_next( in, in_len, &pos );
		} else {
			unsigned char b = in[pos++];
			if ( legacy_enc == VITA_LOC_ENC_WIN1251 ) {
				cp = vita_loc_cp1251_to_u16( b );
			} else if ( legacy_enc == VITA_LOC_ENC_WIN1250 ) {
				cp = vita_loc_cp1250_to_u16( b );
			} else {
				cp = vita_loc_cp1252_to_u16( b );
			}
		}

		// Typography normalization common to all fonts (stock asrafel lacks 0x80..0x9F).
		switch ( cp ) {
		case 0xFEFF: continue; // BOM
		case 0x00A0: vita_loc_emit_char( out, out_cap, &w, ' ' ); continue;
		case 0x2018: case 0x2019: case 0x201A:
			vita_loc_emit_char( out, out_cap, &w, '\'' ); continue;
		case 0x201C: case 0x201D: case 0x201E:
			vita_loc_emit_char( out, out_cap, &w, '"' ); continue;
		case 0x2013: case 0x2014: case 0x2212:
			vita_loc_emit_char( out, out_cap, &w, '-' ); continue;
		case 0x2026:
			vita_loc_emit_str( out, out_cap, &w, "..." ); continue;
		case 0x2039:
			vita_loc_emit_char( out, out_cap, &w, '<' ); continue;
		case 0x203A:
			vita_loc_emit_char( out, out_cap, &w, '>' ); continue;
		default:
			break;
		}

		if ( cp < 0x80 ) {
			vita_loc_emit_char( out, out_cap, &w, (char)cp );
		} else if ( legacy_enc == VITA_LOC_ENC_WIN1251 && has_cp1251_font ) {
			int b = vita_loc_u32_to_cp1251( cp );
			if ( b >= 0 ) {
				vita_loc_emit_char( out, out_cap, &w, (char)(unsigned char)b );
			} else {
				unsigned char fb = vita_loc_u32_to_latin1_glyph( cp );
				if ( fb && fb < 0x80 ) {
					vita_loc_emit_char( out, out_cap, &w, (char)fb );
				} else if ( cp >= 0x20 ) {
					vita_loc_emit_char( out, out_cap, &w, '?' );
				}
			}
		} else {
			// Retail Latin-1 font: preserve Latin-1 accents & approximate Central European letters.
			// For Cyrillic without a Cyrillic font, emit '?' (never misdraw Latin-1 letters).
			if ( cp >= 0x0400 && cp <= 0x04FF ) {
				vita_loc_emit_char( out, out_cap, &w, '?' );
			} else if ( cp == 0x0152 ) {
				vita_loc_emit_str( out, out_cap, &w, "OE" );
			} else if ( cp == 0x0153 ) {
				vita_loc_emit_str( out, out_cap, &w, "oe" );
			} else {
				unsigned char g = vita_loc_u32_to_latin1_glyph( cp );
				if ( g ) {
					vita_loc_emit_char( out, out_cap, &w, (char)g );
				}
			}
		}
	}
	out[w] = '\0';
	return w;
}

// =========================================================================
// Robust .tlk entry parser (handles CRCRLF, UTF-8 BOM, duplicate TALK,
// quoted subtitle lines, and multi-line subtitle continuations).
// =========================================================================

// Returns: 1 = valid .wav header (path_out filled), -1 = malformed/unsafe .wav header (skip block), 0 = normal subtitle text.
static inline int vita_loc_is_tlk_wav_line( const char *line, size_t len,
                                            char *path_out, size_t path_cap ) {
	if ( len < 7 || line[0] != '"' ) {
		return 0;
	}
	const char *close = (const char *)memchr( line + 1, '"', len - 1 );
	if ( !close ) {
		return 0;
	}
	// Nothing non-space after closing quote.
	for ( const char *p = close + 1; p < line + len; p++ ) {
		if ( (unsigned char)*p > ' ' ) {
			return 0;
		}
	}
	size_t plen = (size_t)( close - ( line + 1 ) );
	if ( plen < 5 || plen >= path_cap ) {
		return 0;
	}
	if ( vita_loc_strnicmp( line + 1 + plen - 4, ".wav", 4 ) != 0 ) {
		return 0;
	}
	const char *dotdot = strstr( line + 1, ".." );
	if ( dotdot && dotdot < close ) {
		return -1;
	}
	memcpy( path_out, line + 1, plen );
	path_out[plen] = '\0';
	return 1;
}

typedef void ( *VitaTlkEntryCallback )( const char *wav_path, const char *text, void *user );

// Parse decoded .tlk text and invoke cb for each (wav_path, subtitle) pair.
// Returns number of parsed entries (or -1 if no TALK header and no entries).
static inline int vita_loc_parse_tlk( const char *decoded, VitaTlkEntryCallback cb, void *user ) {
	const char *p = decoded;
	char cur_wav[256] = { 0 };
	char cur_text[4096] = { 0 };
	size_t cur_len = 0;
	int have_entry = 0;
	int saw_talk = 0;
	int count = 0;

	while ( *p ) {
		const char *line_start = p;
		while ( *p && *p != '\r' && *p != '\n' ) {
			p++;
		}
		const char *line_end = p;
		while ( *p == '\r' || *p == '\n' ) {
			p++;
		}
		// Trim leading/trailing ASCII spaces/tabs/control chars <= ' '.
		while ( line_start < line_end && (unsigned char)*line_start <= ' ' ) {
			line_start++;
		}
		while ( line_end > line_start && (unsigned char)line_end[-1] <= ' ' ) {
			line_end--;
		}
		size_t llen = (size_t)( line_end - line_start );
		if ( !llen ) {
			continue;
		}
		if ( llen >= 2 && line_start[0] == '/' && line_start[1] == '/' ) {
			continue;
		}
		if ( llen == 4 && memcmp( line_start, "TALK", 4 ) == 0 ) {
			saw_talk = 1;
			continue;
		}
		char wav[256];
		int wav_rc = vita_loc_is_tlk_wav_line( line_start, llen, wav, sizeof( wav ) );
		if ( wav_rc != 0 ) {
			if ( have_entry && cur_len > 0 ) {
				if ( cur_len + 1 < sizeof( cur_text ) && cur_text[cur_len - 1] != ' ' ) {
					cur_text[cur_len++] = ' ';
					cur_text[cur_len] = '\0';
				}
				cb( cur_wav, cur_text, user );
				count++;
			}
			cur_text[0] = '\0';
			cur_len = 0;
			if ( wav_rc > 0 ) {
				vita_loc_strcpy( cur_wav, sizeof( cur_wav ), wav );
				have_entry = 1;
			} else {
				cur_wav[0] = '\0';
				have_entry = 0;
			}
		} else if ( have_entry ) {
			if ( cur_len > 0 && cur_len + 1 < sizeof( cur_text ) - 2 && cur_text[cur_len - 1] != ' ' ) {
				cur_text[cur_len++] = ' ';
			}
			for ( size_t i = 0; i < llen && cur_len < sizeof( cur_text ) - 2; i++ ) {
				unsigned char c = (unsigned char)line_start[i];
				if ( c > ' ' ) {
					cur_text[cur_len++] = (char)c;
				} else if ( cur_len > 0 && cur_text[cur_len - 1] != ' ' ) {
					cur_text[cur_len++] = ' ';
				}
			}
			cur_text[cur_len] = '\0';
		}
	}

	if ( have_entry && cur_len > 0 ) {
		if ( cur_len + 1 < sizeof( cur_text ) && cur_text[cur_len - 1] != ' ' ) {
			cur_text[cur_len++] = ' ';
			cur_text[cur_len] = '\0';
		}
		cb( cur_wav, cur_text, user );
		count++;
	}

	return ( saw_talk || count > 0 ) ? count : -1;
}

static inline int vita_loc_path_eq_ci( const char *a, const char *b ) {
	while ( *a && *b ) {
		int ca = ( *a == '\\' ) ? '/' : vita_loc_tolower( (unsigned char)*a );
		int cb = ( *b == '\\' ) ? '/' : vita_loc_tolower( (unsigned char)*b );
		if ( ca != cb ) {
			return 0;
		}
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

#ifdef __cplusplus
}
#endif

#endif // ALICE_VITA_LOC_H
