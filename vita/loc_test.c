#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "loc.h"
#include "jp_dialog_font.h"

typedef struct {
	char wav[8][128];
	char text[8][512];
	int  count;
} TlkCapture;

static void capture_entry( const char *wav, const char *text, void *user ) {
	TlkCapture *cap = (TlkCapture *)user;
	assert( cap->count < 8 );
	vita_loc_strcpy( cap->wav[cap->count], sizeof( cap->wav[0] ), wav );
	vita_loc_strcpy( cap->text[cap->count], sizeof( cap->text[0] ), text );
	cap->count++;
}

static void test_pack_classification( void ) {
	VitaLocPack p;

	// Invalid names must be rejected.
	assert( !vita_loc_classify( "", &p ) );
	assert( !vita_loc_classify( "readme.txt", &p ) );
	assert( !vita_loc_classify( "../base_f.pk3", &p ) );
	assert( !vita_loc_classify( "loc/base_f.pk3", &p ) );
	assert( !vita_loc_classify( "ux0:base_f.pk3", &p ) );
	assert( !vita_loc_classify( ".pk3", &p ) );

	// Official packs.
	assert( vita_loc_classify( "base_f.pk3", &p ) );
	assert( strcmp( p.label, "French" ) == 0 );
	assert( p.ui_lang == VITA_UI_LANG_FRA );
	assert( p.encoding == VITA_LOC_ENC_WIN1252 );
	assert( p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_FRENCH ) );

	assert( vita_loc_classify( "base_g.pk3", &p ) );
	assert( strcmp( p.label, "German" ) == 0 && p.ui_lang == VITA_UI_LANG_DEU );

	assert( vita_loc_classify( "base_s.pk3", &p ) );
	assert( strcmp( p.label, "Spanish" ) == 0 && p.ui_lang == VITA_UI_LANG_ESN );

	assert( vita_loc_classify( "base_d.pk3", &p ) );
	assert( strcmp( p.label, "Dutch" ) == 0 && p.ui_lang == VITA_UI_LANG_INT );
	assert( p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_DUTCH ) );

	assert( vita_loc_classify( "base_i.pk3", &p ) );
	assert( strcmp( p.label, "Italian" ) == 0 && p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN ) );

	assert( vita_loc_classify( "base_j.pk3", &p ) );
	assert( strcmp( p.label, "Japanese" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1252 );
	assert( p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE ) );

	// Community / fansub packs (Russian CP1251, Central European CP1250, Dutch, Italian, Japanese, custom).
	assert( vita_loc_classify( "pak5_russian.pk3", &p ) );
	assert( strcmp( p.label, "Russian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1251 );
	assert( p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_RUSSIAN ) );

	assert( vita_loc_classify( "ru.pk3", &p ) );
	assert( strcmp( p.label, "Russian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1251 );

	assert( vita_loc_classify( "base_r.pk3", &p ) );
	assert( strcmp( p.label, "Russian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1251 );

	assert( vita_loc_classify( "base_ru.pk3", &p ) );
	assert( strcmp( p.label, "Russian" ) == 0 && p.ui_lang == VITA_UI_LANG_INT &&
	        p.encoding == VITA_LOC_ENC_WIN1251 && p.official_rank == 2 &&
	        p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_RUSSIAN ) );

	assert( vita_loc_classify( "pak5_dutch_v1.pk3", &p ) );
	assert( strcmp( p.label, "Dutch" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1252 );

	assert( vita_loc_classify( "pak5_italiano_fix.pk3", &p ) );
	assert( strcmp( p.label, "Italian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1252 );

	assert( vita_loc_classify( "japanese.pk3", &p ) );
	assert( strcmp( p.label, "Japanese" ) == 0 && p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_JAPANESE ) );

	assert( vita_loc_classify( "pak5_polish.pk3", &p ) );
	assert( strcmp( p.label, "Polish" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );
	assert( p.sys_lang_mask == VITA_SYS_BIT( VITA_SYS_LANG_POLISH ) );

	assert( vita_loc_classify( "cestina.pk3", &p ) );
	assert( strcmp( p.label, "Czech" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "magyar.pk3", &p ) );
	assert( strcmp( p.label, "Hungarian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "pak5_slovak.pk3", &p ) );
	assert( strcmp( p.label, "Slovak" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "hrvatski.pk3", &p ) );
	assert( strcmp( p.label, "Croatian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "slovenscina.pk3", &p ) );
	assert( strcmp( p.label, "Slovenian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "romana.pk3", &p ) );
	assert( strcmp( p.label, "Romanian" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "ptbr.pk3", &p ) );
	assert( strcmp( p.label, "Portuguese" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1252 );
	assert( p.sys_lang_mask == ( VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_PT ) | VITA_SYS_BIT( VITA_SYS_LANG_PORTUGUESE_BR ) ) );

	assert( vita_loc_classify( "pak5_polish_v2.pk3", &p ) );
	assert( strcmp( p.label, "Polish V2" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1250 );

	assert( vita_loc_classify( "pak5_my_custom_mod.pk3", &p ) );
	assert( strcmp( p.label, "My Custom Mod" ) == 0 && p.encoding == VITA_LOC_ENC_WIN1252 );

	puts( "[PASS] test_pack_classification" );
}

static void test_resolution( void ) {
	const char *names[] = {
		"pak5_russian.pk3", "base_j.pk3", "base_f.pk3", "french_fan.pk3",
		"base_d.pk3", "pak5_polish.pk3", "ptbr.pk3"
	};
	VitaLocPack packs[7];
	for ( int i = 0; i < 7; i++ ) {
		assert( vita_loc_classify( names[i], &packs[i] ) );
	}
	vita_loc_sort_packs( packs, 7 );

	// Auto mode matches Vita system language and prefers official base_f over french_fan.
	int idx = vita_loc_resolve( "auto", VITA_SYS_LANG_FRENCH, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "base_f.pk3" ) == 0 );

	idx = vita_loc_resolve( "auto", VITA_SYS_LANG_JAPANESE, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "base_j.pk3" ) == 0 );

	idx = vita_loc_resolve( "auto", VITA_SYS_LANG_RUSSIAN, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "pak5_russian.pk3" ) == 0 );

	idx = vita_loc_resolve( "auto", VITA_SYS_LANG_POLISH, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "pak5_polish.pk3" ) == 0 );

	idx = vita_loc_resolve( "auto", VITA_SYS_LANG_PORTUGUESE_BR, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "ptbr.pk3" ) == 0 );

	// English system or missing pack falls back cleanly to English (-1).
	assert( vita_loc_resolve( "auto", VITA_SYS_LANG_ENGLISH_US, packs, 7 ) == -1 );
	assert( vita_loc_resolve( "auto", VITA_SYS_LANG_GERMAN, packs, 7 ) == -1 );
	assert( vita_loc_resolve( "english", VITA_SYS_LANG_FRENCH, packs, 7 ) == -1 );
	assert( vita_loc_resolve( "missing_pack.pk3", VITA_SYS_LANG_FRENCH, packs, 7 ) == -1 );

	// Explicit filename & shorthand selection.
	idx = vita_loc_resolve( "french_fan.pk3", VITA_SYS_LANG_ENGLISH_US, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "french_fan.pk3" ) == 0 );

	idx = vita_loc_resolve( "BASE_J.PK3", VITA_SYS_LANG_ENGLISH_US, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "base_j.pk3" ) == 0 );

	idx = vita_loc_resolve( "FRA", VITA_SYS_LANG_ENGLISH_US, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "base_f.pk3" ) == 0 );

	idx = vita_loc_resolve( "ru", VITA_SYS_LANG_ENGLISH_US, packs, 7 );
	assert( idx >= 0 && strcmp( packs[idx].filename, "pak5_russian.pk3" ) == 0 );

	puts( "[PASS] test_resolution" );
}

static void test_text_decoding( void ) {
	char out[512];

	// Windows-1252 French/German/Spanish smart quotes + ellipsis + accents preserved.
	const unsigned char win1252[] =
		"\x93" "Fran\xe7" "ais\x94: d\xe9j\xe0\x85 Gr\xfc\xdf" "e, gro\xdf\x96" "Espa\xf1ol: \xa1s\xed!";
	vita_loc_decode_text( win1252, sizeof( win1252 ) - 1, VITA_LOC_ENC_WIN1252, 0, out, sizeof( out ) );
	assert( strcmp( out, "\"Fran\xe7" "ais\": d\xe9j\xe0... Gr\xfc\xdf" "e, gro\xdf-Espa\xf1ol: \xa1s\xed!" ) == 0 );

	// UTF-8 with BOM + em-dash + ellipsis -> clean Latin-1.
	const unsigned char utf8_bom[] = "\xEF\xBB\xBF\xC3\x89" "coute \xE2\x80\x94 s\xC3\xAD\xE2\x80\xA6";
	vita_loc_decode_text( utf8_bom, sizeof( utf8_bom ) - 1, VITA_LOC_ENC_WIN1252, 0, out, sizeof( out ) );
	assert( strcmp( out, "\xC9" "coute - s\xED..." ) == 0 );

	// Windows-1250 Czech / Polish / Hungarian -> exact Latin-1 where available, clean ASCII fallback otherwise.
	const unsigned char cz_1250[] = "Zn\xe1m\xe1 tv\xe1\xf8 Zv\xec" "davec \xf8\xec\x9e\x9a\xe8\xd8\xf9";
	vita_loc_decode_text( cz_1250, sizeof( cz_1250 ) - 1, VITA_LOC_ENC_WIN1250, 0, out, sizeof( out ) );
	assert( strcmp( out, "Zn\xe1m\xe1 tv\xe1r Zvedavec rezscRu" ) == 0 );

	const unsigned char hu_pl_1250[] = "\xf5\xfb \xb3\xf1\x9c\x9f\xbf";
	vita_loc_decode_text( hu_pl_1250, sizeof( hu_pl_1250 ) - 1, VITA_LOC_ENC_WIN1250, 0, out, sizeof( out ) );
	// ő->ö (0xF6), ű->ü (0xFC), łńśźż -> lnszz
	assert( strcmp( out, "\xf6\xfc lnszz" ) == 0 );

	// Windows-1251 Russian with Cyrillic font -> preserves CP1251 Cyrillic bytes & normalizes quotes/dashes/ellipsis.
	const unsigned char ru_1251[] = "\x93\xC0\xEB\xE8\xF1\xE0\x94 \x97 \xEA\xEE\xF2\x85 \xA8\xB8";
	vita_loc_decode_text( ru_1251, sizeof( ru_1251 ) - 1, VITA_LOC_ENC_WIN1251, 1, out, sizeof( out ) );
	assert( strcmp( out, "\"\xC0\xEB\xE8\xF1\xE0\" - \xEA\xEE\xF2... \xA8\xB8" ) == 0 );

	// UTF-8 Russian with Cyrillic font -> transcoded cleanly to exact Windows-1251 bytes!
	const unsigned char ru_utf8[] =
		"\xEF\xBB\xBF\xD0\x90\xD0\xBB\xD0\xB8\xD1\x81\xD0\xB0 \xD0\x81\xD1\x91"; // BOM + "Алиса Ёё"
	vita_loc_decode_text( ru_utf8, sizeof( ru_utf8 ) - 1, VITA_LOC_ENC_WIN1251, 1, out, sizeof( out ) );
	assert( strcmp( out, "\xC0\xEB\xE8\xF1\xE0 \xA8\xB8" ) == 0 );

	// Russian WITHOUT Cyrillic font -> never draws misleading Latin-1 letters; emits '?'.
	vita_loc_decode_text( ru_utf8, sizeof( ru_utf8 ) - 1, VITA_LOC_ENC_WIN1251, 0, out, sizeof( out ) );
	assert( strcmp( out, "????? ??" ) == 0 );

	puts( "[PASS] test_text_decoding" );
}

static void test_tlk_parser( void ) {
	const unsigned char raw_tlk[] =
		"\xEF\xBB\xBF" "TALK\r\r\n"
		"// comment line\r\n"
		"\"sound/character/alice/vo/alc001.wav\"\r\r\n"
		"\xE2\x80\x9C" "Fran\xC3\xA7" "ais\xE2\x80\x9D\r\n"
		"sur deux lignes\xE2\x80\xA6\r\n"
		"TALK\r\n"
		"\"../bad.wav\"\r\n"
		"Should be ignored\r\n"
		"\"sound/character/cat/vo/cat001.wav\"\r\n"
		"Second line!\r\n";
	char decoded[1024];
	vita_loc_decode_text( raw_tlk, sizeof( raw_tlk ) - 1, VITA_LOC_ENC_WIN1252, 0, decoded, sizeof( decoded ) );

	TlkCapture cap;
	memset( &cap, 0, sizeof( cap ) );
	int n = vita_loc_parse_tlk( decoded, capture_entry, &cap );
	assert( n == 2 && cap.count == 2 );
	assert( strcmp( cap.wav[0], "sound/character/alice/vo/alc001.wav" ) == 0 );
	assert( strcmp( cap.text[0], "\"Fran\xe7" "ais\" sur deux lignes... " ) == 0 );
	assert( strcmp( cap.wav[1], "sound/character/cat/vo/cat001.wav" ) == 0 );
	assert( strcmp( cap.text[1], "Second line! " ) == 0 );

	assert( vita_loc_path_eq_ci( "Sound\\Character\\Alice\\VO\\ALC001.WAV", "sound/character/alice/vo/alc001.wav" ) );
	assert( !vita_loc_path_eq_ci( "sound/a.wav", "sound/b.wav" ) );

	puts( "[PASS] test_tlk_parser" );
}

static void test_jp_dialog_fonts( void ) {
	// Verify static table is strictly sorted for binary search.
	size_t n = sizeof( kVitaJpDialogFonts ) / sizeof( kVitaJpDialogFonts[0] );
	assert( n == 401 );
	for ( size_t i = 1; i < n; i++ ) {
		assert( strcmp( kVitaJpDialogFonts[i - 1].stem, kVitaJpDialogFonts[i].stem ) < 0 );
		assert( kVitaJpDialogFonts[i].font_idx <= 16 );
	}

	// Spot-check real EA Square mappings across path forms and cases.
	assert( vita_jp_dialog_font_index( "sound/character/white_rabbit/vo/rbt000.wav" ) == 1 );
	assert( vita_jp_dialog_font_index( "SOUND\\CHARACTER\\ALICE\\VO\\ALCZ1001.WAV" ) == 3 );
	assert( vita_jp_dialog_font_index( "sound/character/alice/vo/alcz1002.wav" ) == 1 );
	assert( vita_jp_dialog_font_index( "sound/character/alice/vo/alcz1010.wav" ) == 5 );
	assert( vita_jp_dialog_font_index( "sound/character/cheshire_cat/vo/catz102.wav" ) == 7 );
	assert( vita_jp_dialog_font_index( "sound/character/cheshire_cat/vo/cat008.wav" ) == 11 );
	assert( vita_jp_dialog_font_index( "cpl004" ) == 16 );
	assert( vita_jp_dialog_font_index( "catz510.wav" ) == 0 );
	assert( vita_jp_dialog_font_index( "sound/unknown_vo.wav" ) == -1 );
	assert( vita_jp_dialog_font_index( "" ) == -1 );
	assert( vita_jp_dialog_font_index( NULL ) == -1 );

	// Font-name classifiers.
	assert( vita_jp_is_dialog_font_name( "j00font" ) );
	assert( vita_jp_is_dialog_font_name( "J16Font" ) );
	assert( !vita_jp_is_dialog_font_name( "j17font" ) );
	assert( !vita_jp_is_dialog_font_name( "asrafel" ) );
	assert( vita_jp_is_custom_font_name( "jmapfont" ) );
	assert( vita_jp_is_custom_font_name( "JCfgFont" ) );
	assert( !vita_jp_is_custom_font_name( "asrafel" ) );

	// Raw Japanese .tlk parsing preserves 0x80 line-break and 0x81..0xE9 glyph bytes intact.
	const char jp_tlk[] =
		"TALK\r\n"
		"\"sound/character/white_rabbit/vo/rbt000.wav\"\r\n"
		"\x91-G5_J-1dug%W/\xad\x8b" "2J-cB1\x80[#\r\n";
	TlkCapture cap;
	memset( &cap, 0, sizeof( cap ) );
	int parsed = vita_loc_parse_tlk( jp_tlk, capture_entry, &cap );
	assert( parsed == 1 && cap.count == 1 );
	assert( strcmp( cap.wav[0], "sound/character/white_rabbit/vo/rbt000.wav" ) == 0 );
	assert( strcmp( cap.text[0], "\x91-G5_J-1dug%W/\xad\x8b" "2J-cB1\x80[# " ) == 0 );

	puts( "[PASS] test_jp_dialog_fonts" );
}

static void count_tlk_entry( const char *wav, const char *text, void *user ) {
	(void)wav;
	assert( text && text[0] );
	int *total = (int *)user;
	( *total )++;
}

// Build a real, minimal 1-entry stored ZIP archive (valid local header, central directory, EOCD).
static size_t build_real_zip( unsigned char *out, size_t cap, const char *name,
                              const unsigned char *body, size_t body_len, uint32_t crc ) {
	size_t nlen = strlen( name );
	size_t lh_len = 30 + nlen + body_len;
	size_t cd_len = 46 + nlen;
	size_t total = lh_len + cd_len + 22;
	assert( total <= cap );
	memset( out, 0, total );

	// Local file header
	unsigned char *p = out;
	p[0] = 0x50; p[1] = 0x4b; p[2] = 0x03; p[3] = 0x04;
	p[4] = 20;
	p[14] = (unsigned char)( crc & 0xff );
	p[15] = (unsigned char)( ( crc >> 8 ) & 0xff );
	p[16] = (unsigned char)( ( crc >> 16 ) & 0xff );
	p[17] = (unsigned char)( ( crc >> 24 ) & 0xff );
	p[18] = p[22] = (unsigned char)( body_len & 0xff );
	p[19] = p[23] = (unsigned char)( ( body_len >> 8 ) & 0xff );
	p[26] = (unsigned char)( nlen & 0xff );
	p[27] = (unsigned char)( ( nlen >> 8 ) & 0xff );
	memcpy( p + 30, name, nlen );
	memcpy( p + 30 + nlen, body, body_len );

	// Central directory header
	unsigned char *cd = out + lh_len;
	cd[0] = 0x50; cd[1] = 0x4b; cd[2] = 0x01; cd[3] = 0x02;
	cd[4] = 20; cd[6] = 20;
	memcpy( cd + 16, p + 14, 12 );
	cd[28] = (unsigned char)( nlen & 0xff );
	cd[29] = (unsigned char)( ( nlen >> 8 ) & 0xff );
	memcpy( cd + 46, name, nlen );

	// End of central directory
	unsigned char *eocd = cd + cd_len;
	eocd[0] = 0x50; eocd[1] = 0x4b; eocd[2] = 0x05; eocd[3] = 0x06;
	eocd[8] = 1; eocd[10] = 1;
	eocd[12] = (unsigned char)( cd_len & 0xff );
	eocd[13] = (unsigned char)( ( cd_len >> 8 ) & 0xff );
	eocd[16] = (unsigned char)( lh_len & 0xff );
	eocd[17] = (unsigned char)( ( lh_len >> 8 ) & 0xff );
	return total;
}

static int g_mock_rename_calls = 0;
static int g_mock_fail_rename_at = 0;
static int g_mock_verify_fail = 0;
static const char *g_mock_io_err_path = NULL;

static VitaZipStatus mock_check_zip( const char *path ) {
	if ( g_mock_io_err_path && strcmp( path, g_mock_io_err_path ) == 0 ) {
		return VITA_ZIP_IO_ERROR;
	}
	return vita_loc_check_zip_file( path );
}

static int mock_verify_staged( const char *path ) {
	(void)path;
	return g_mock_verify_fail ? 0 : 1;
}

static int mock_rename( const char *oldpath, const char *newpath ) {
	g_mock_rename_calls++;
	if ( g_mock_fail_rename_at && g_mock_rename_calls == g_mock_fail_rename_at ) {
		return -1;
	}
	return rename( oldpath, newpath );
}

static void test_bundled_italian_install( void ) {
	// Verify vita_loc_has_sys_lang().
	VitaLocPack packs[3];
	assert( vita_loc_classify( "base_f.pk3", &packs[0] ) );
	assert( vita_loc_classify( "base_j.pk3", &packs[1] ) );
	assert( vita_loc_has_sys_lang( packs, 2, VITA_SYS_LANG_FRENCH ) );
	assert( !vita_loc_has_sys_lang( packs, 2, VITA_SYS_LANG_ITALIAN ) );
	assert( vita_loc_classify( "pak5_italiano.pk3", &packs[2] ) );
	assert( vita_loc_has_sys_lang( packs, 3, VITA_SYS_LANG_ITALIAN ) );

	// Real non-empty 1-entry ZIP fixtures.
	unsigned char zip_a[256];
	unsigned char zip_b[256];
	const unsigned char body_a[] = "TALK\n";
	const unsigned char body_b[] = "TALK\n// custom\n";
	size_t zip_a_len = build_real_zip( zip_a, sizeof( zip_a ), "dialog/a.tlk", body_a, sizeof( body_a ) - 1, 0x12345678u );
	size_t zip_b_len = build_real_zip( zip_b, sizeof( zip_b ), "dialog/b.tlk", body_b, sizeof( body_b ) - 1, 0x87654321u );

	// Unusable 0-entry archives that unzOpen() / files.c reject must fail validation.
	static const unsigned char empty_eocd_zip[22] = {
		0x50, 0x4b, 0x05, 0x06, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0
	};
	static const unsigned char fake_zero_entry_zip[26] = {
		0x50, 0x4b, 0x03, 0x04,
		0x50, 0x4b, 0x05, 0x06, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0
	};
	static const unsigned char bad_bytes[32] = "not a zip archive at all!!!!!!!";

	char dir_tmpl[] = "/tmp/alice_loc_test_XXXXXX";
	char *dir = mkdtemp( dir_tmpl );
	assert( dir != NULL );

	char dst[512];
	char tmp[512];
	char bak[512];
	snprintf( dst, sizeof( dst ), "%s/pak5_italiano.pk3", dir );
	snprintf( tmp, sizeof( tmp ), "%s/.pak5_italiano.pk3.tmp", dir );
	snprintf( bak, sizeof( bak ), "%s/.pak5_italiano.pk3.bak", dir );

	// Missing file reports VITA_ZIP_MISSING.
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_MISSING );

	// Reject invalid filename / corrupt / 0-entry payloads without leaving files behind.
	assert( !vita_loc_install_pack_bytes( dir, "../evil.pk3", zip_a, zip_a_len ) );
	assert( !vita_loc_install_pack_bytes( dir, "pak5_italiano.pk3", bad_bytes, sizeof( bad_bytes ) ) );
	assert( !vita_loc_install_pack_bytes( dir, "pak5_italiano.pk3", empty_eocd_zip, sizeof( empty_eocd_zip ) ) );
	assert( !vita_loc_install_pack_bytes( dir, "pak5_italiano.pk3", fake_zero_entry_zip, sizeof( fake_zero_entry_zip ) ) );
	assert( access( dst, F_OK ) != 0 );
	assert( access( tmp, F_OK ) != 0 );

	// Staged CRC/verify callback failure must reject payload and leave destination untouched.
	VitaLocInstallOps ops;
	memset( &ops, 0, sizeof( ops ) );
	ops.verify_staged = mock_verify_staged;
	g_mock_verify_fail = 1;
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", zip_a, zip_a_len, &ops ) == 0 );
	assert( access( dst, F_OK ) != 0 && access( tmp, F_OK ) != 0 );
	g_mock_verify_fail = 0;

	// Fresh install writes atomically and validates.
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", zip_a, zip_a_len, &ops ) == 1 );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_OK );
	assert( access( tmp, F_OK ) != 0 && access( bak, F_OK ) != 0 );

	// Must never overwrite an already valid user pack.
	assert( vita_loc_install_pack_bytes( dir, "pak5_italiano.pk3", zip_b, zip_b_len ) == 0 );
	struct stat st;
	assert( stat( dst, &st ) == 0 && (size_t)st.st_size == zip_a_len );

	// Indeterminate I/O error on destination must preserve existing file (never delete it!).
	memset( &ops, 0, sizeof( ops ) );
	ops.check_zip = mock_check_zip;
	g_mock_io_err_path = dst;
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", zip_b, zip_b_len, &ops ) == 0 );
	g_mock_io_err_path = NULL;
	assert( stat( dst, &st ) == 0 && (size_t)st.st_size == zip_a_len );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_OK );

	// Real unreadable file (EACCES) also reports VITA_ZIP_IO_ERROR and is preserved (when non-root).
	if ( geteuid() != 0 ) {
		assert( chmod( dst, 0 ) == 0 );
		assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_IO_ERROR );
		assert( vita_loc_install_pack_bytes( dir, "pak5_italiano.pk3", zip_b, zip_b_len ) == 0 );
		assert( chmod( dst, 0644 ) == 0 );
		assert( stat( dst, &st ) == 0 && (size_t)st.st_size == zip_a_len );
	}

	// Empty 0-entry ZIP on disk is reported as VITA_ZIP_CORRUPT (cannot block bundled fallback).
	FILE *f = fopen( dst, "wb" );
	assert( f != NULL );
	assert( fwrite( empty_eocd_zip, 1, sizeof( empty_eocd_zip ), f ) == sizeof( empty_eocd_zip ) );
	assert( fclose( f ) == 0 );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_CORRUPT );

	// Failure-injection during corrupt-archive repair: if publishing tmp -> dst fails (2nd rename),
	// backup .bak MUST be restored to dst cleanly!
	memset( &ops, 0, sizeof( ops ) );
	ops.rename_file = mock_rename;
	g_mock_rename_calls = 0;
	g_mock_fail_rename_at = 2; // 1st rename: dst -> bak succeeds, 2nd: tmp -> dst fails, 3rd: bak -> dst restores
	assert( vita_loc_install_pack_bytes_ex( dir, "pak5_italiano.pk3", zip_b, zip_b_len, &ops ) == 0 );
	assert( g_mock_rename_calls == 3 );
	assert( stat( dst, &st ) == 0 && (size_t)st.st_size == sizeof( empty_eocd_zip ) );
	assert( access( tmp, F_OK ) != 0 && access( bak, F_OK ) != 0 );

	// Confirmed corrupt archive is healed cleanly when renames succeed.
	g_mock_fail_rename_at = 0;
	assert( vita_loc_install_pack_bytes( dir, "pak5_italiano.pk3", zip_b, zip_b_len ) == 1 );
	assert( stat( dst, &st ) == 0 && (size_t)st.st_size == zip_b_len );
	assert( vita_loc_check_zip_file( dst ) == VITA_ZIP_OK );
	assert( access( tmp, F_OK ) != 0 && access( bak, F_OK ) != 0 );

	assert( unlink( dst ) == 0 );
	assert( rmdir( dir ) == 0 );

	// Parse all 43 bundled Italian dialog/*.tlk files with the real Vita decoder & parser.
	DIR *d = opendir( "loc/pak5_italiano/dialog" );
	assert( d != NULL );
	int file_count = 0;
	int entry_count = 0;
	struct dirent *ent;
	while ( ( ent = readdir( d ) ) != NULL ) {
		size_t nlen = strlen( ent->d_name );
		if ( nlen < 5 || vita_loc_stricmp( ent->d_name + nlen - 4, ".tlk" ) != 0 ) {
			continue;
		}
		char path[512];
		snprintf( path, sizeof( path ), "loc/pak5_italiano/dialog/%s", ent->d_name );
		FILE *tf = fopen( path, "rb" );
		assert( tf != NULL );
		assert( fseek( tf, 0, SEEK_END ) == 0 );
		long tlen = ftell( tf );
		assert( tlen > 0 );
		assert( fseek( tf, 0, SEEK_SET ) == 0 );
		unsigned char *raw = (unsigned char *)malloc( (size_t)tlen );
		assert( raw != NULL );
		assert( fread( raw, 1, (size_t)tlen, tf ) == (size_t)tlen );
		fclose( tf );

		size_t cap = (size_t)tlen * 3 + 16;
		char *dec = (char *)malloc( cap );
		assert( dec != NULL );
		vita_loc_decode_text( raw, (size_t)tlen, VITA_LOC_ENC_WIN1252, 0, dec, cap );
		int parsed = vita_loc_parse_tlk( dec, count_tlk_entry, &entry_count );
		assert( parsed > 0 );
		free( dec );
		free( raw );
		file_count++;
	}
	closedir( d );
	assert( file_count == 43 && entry_count == 848 );

	puts( "[PASS] test_bundled_italian_install" );
}

int main( void ) {
	test_pack_classification();
	test_resolution();
	test_text_decoding();
	test_tlk_parser();
	test_jp_dialog_fonts();
	test_bundled_italian_install();
	puts( "ALL LOC TESTS PASSED" );
	return 0;
}
