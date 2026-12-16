// SPDX-License-Identifier: GPL-2.0-only
#ifndef ALICE_VITA_JP_DIALOG_FONT_H
#define ALICE_VITA_JP_DIALOG_FONT_H

#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

// Official Japanese (EA Square, Alice in Nightmare) per-VO dialog font table.
// Each dialog .tlk entry is 8-bit glyph-indexed into one of fonts/j00font..j16font.RitualFont
// with 0x80 marking author-placed line breaks.
typedef struct {
	const char   *stem;
	unsigned char font_idx;
} VitaJpDialogFontEntry;

static const VitaJpDialogFontEntry kVitaJpDialogFonts[] = {
	{ "alc001",  0 }, { "alc002",  0 }, { "alc003",  0 }, { "alc004",  0 },
	{ "alc005",  3 }, { "alc006",  0 }, { "alc007",  0 }, { "alc008",  0 },
	{ "alc009",  0 }, { "alc010",  0 }, { "alc011",  1 }, { "alc012",  1 },
	{ "alc013",  3 }, { "alc014",  1 }, { "alc015",  0 }, { "alc016",  0 },
	{ "alc017",  9 }, { "alc018",  2 }, { "alc019",  1 }, { "alc020",  1 },
	{ "alcz1001",  3 }, { "alcz1002",  1 }, { "alcz1003",  0 }, { "alcz1004",  1 },
	{ "alcz1005",  2 }, { "alcz1006",  0 }, { "alcz1007",  0 }, { "alcz1008",  1 },
	{ "alcz1008b",  1 }, { "alcz1009",  1 }, { "alcz1010",  5 }, { "alcz1011",  2 },
	{ "alcz1012",  0 }, { "alcz1013",  5 }, { "alcz1014",  0 }, { "alcz1015",  0 },
	{ "alcz1016",  0 }, { "alcz1017",  1 }, { "alcz1018",  0 }, { "alcz1019",  4 },
	{ "alcz1020",  2 }, { "alcz1021",  0 }, { "alcz1022", 14 }, { "alcz1023",  7 },
	{ "alcz1024",  0 }, { "alcz1025",  4 }, { "alcz1026",  0 }, { "alcz2001",  2 },
	{ "alcz2002",  0 }, { "alcz2003",  0 }, { "alcz2004",  0 }, { "alcz2005",  0 },
	{ "alcz2006",  0 }, { "alcz2007",  3 }, { "alcz2008",  1 }, { "alcz2009",  0 },
	{ "alcz2010",  0 }, { "alcz2011",  1 }, { "alcz2012",  0 }, { "alcz2013",  0 },
	{ "alcz2014",  5 }, { "alcz2015",  0 }, { "alcz2016",  0 }, { "alcz2017",  5 },
	{ "alcz2018",  0 }, { "alcz2019",  1 }, { "alcz2020a",  0 }, { "alcz2020b",  0 },
	{ "alcz2021",  0 }, { "alcz2022",  3 }, { "alcz2023", 11 }, { "alcz2024",  1 },
	{ "alcz2025",  0 }, { "alcz2026",  0 }, { "alcz2027",  0 }, { "alcz2028",  0 },
	{ "alcz2029",  4 }, { "alcz2030", 11 }, { "alcz2031",  3 }, { "alcz2032",  3 },
	{ "alcz2033",  8 }, { "alcz3001",  0 }, { "alcz3002",  3 }, { "alcz3003",  3 },
	{ "alcz3004",  7 }, { "alcz3005",  5 }, { "alcz3006",  4 }, { "alcz3007",  2 },
	{ "alcz3008",  0 }, { "alcz3009",  0 }, { "alcz3010",  0 }, { "alcz3011",  0 },
	{ "alcz3012",  4 }, { "alcz3014",  2 }, { "alcz3015",  4 }, { "alcz3016",  1 },
	{ "alcz3017",  0 }, { "alcz3018",  0 }, { "alcz3019",  0 }, { "alcz3020",  2 },
	{ "alcz3021",  0 }, { "alcz4001",  1 }, { "alcz4002",  0 }, { "alcz4003",  3 },
	{ "alcz4004",  4 }, { "alcz4005",  0 }, { "alcz4006",  0 }, { "alcz4007",  2 },
	{ "alcz4008",  1 }, { "alcz4009",  6 }, { "alcz4010",  0 }, { "alcz4011",  0 },
	{ "alcz5001",  2 }, { "alcz5002",  0 }, { "alcz5003",  0 }, { "alcz5004",  1 },
	{ "bliz001",  0 }, { "bliz002",  8 }, { "bliz003",  5 }, { "bliz004",  1 },
	{ "bliz005",  3 }, { "bliz006", 11 }, { "bliz007", 16 }, { "bliz008",  2 },
	{ "cat001",  8 }, { "cat002",  2 }, { "cat003",  2 }, { "cat004",  1 },
	{ "cat005", 13 }, { "cat006",  8 }, { "cat007",  6 }, { "cat008", 11 },
	{ "cat009", 12 }, { "cat010", 11 }, { "cat011",  7 }, { "cat012",  3 },
	{ "cat013",  7 }, { "cat014", 14 }, { "cat015", 13 }, { "cat016", 14 },
	{ "cat017",  7 }, { "cat018", 12 }, { "cat019",  2 }, { "cat020",  3 },
	{ "cat021",  1 }, { "cat022",  1 }, { "cat023", 13 }, { "cat024",  9 },
	{ "cat025",  5 }, { "cat026", 15 }, { "cat027", 14 }, { "cat028", 16 },
	{ "cat029",  6 }, { "cat030",  6 }, { "cat031",  4 }, { "cat032",  2 },
	{ "cat033",  2 }, { "cat034", 10 }, { "cat035",  5 }, { "cat036",  2 },
	{ "cat037", 12 }, { "cat038",  6 }, { "cat039",  0 }, { "cat040",  2 },
	{ "cat041",  5 }, { "cat042",  3 }, { "cat043",  2 }, { "cat044",  4 },
	{ "cat045",  6 }, { "cat046",  4 }, { "cat047",  7 }, { "catz101",  0 },
	{ "catz102",  7 }, { "catz103",  7 }, { "catz104",  0 }, { "catz105",  2 },
	{ "catz106",  0 }, { "catz107",  4 }, { "catz108",  6 }, { "catz109",  4 },
	{ "catz110",  5 }, { "catz111",  6 }, { "catz112",  2 }, { "catz113",  7 },
	{ "catz114",  9 }, { "catz115", 11 }, { "catz116",  4 }, { "catz117",  8 },
	{ "catz118",  2 }, { "catz119", 13 }, { "catz120",  3 }, { "catz121", 10 },
	{ "catz122", 15 }, { "catz123",  6 }, { "catz124",  4 }, { "catz125",  2 },
	{ "catz126",  7 }, { "catz127", 13 }, { "catz128",  2 }, { "catz129",  9 },
	{ "catz130", 14 }, { "catz131",  5 }, { "catz201", 13 }, { "catz202", 11 },
	{ "catz203",  1 }, { "catz204",  2 }, { "catz205",  4 }, { "catz206",  1 },
	{ "catz207",  4 }, { "catz208",  5 }, { "catz209", 15 }, { "catz210",  9 },
	{ "catz211",  2 }, { "catz212",  9 }, { "catz213",  9 }, { "catz214",  9 },
	{ "catz215",  5 }, { "catz216",  4 }, { "catz217", 16 }, { "catz218",  6 },
	{ "catz219",  3 }, { "catz220",  5 }, { "catz221", 13 }, { "catz222", 12 },
	{ "catz223",  4 }, { "catz224",  3 }, { "catz225",  7 }, { "catz226",  8 },
	{ "catz301",  3 }, { "catz302",  1 }, { "catz303",  0 }, { "catz304",  5 },
	{ "catz305",  7 }, { "catz306",  5 }, { "catz307", 10 }, { "catz308", 11 },
	{ "catz309",  7 }, { "catz310",  4 }, { "catz311",  0 }, { "catz312",  6 },
	{ "catz313", 12 }, { "catz314",  6 }, { "catz315", 13 }, { "catz316",  1 },
	{ "catz317",  6 }, { "catz318",  9 }, { "catz319", 11 }, { "catz320",  2 },
	{ "catz321",  5 }, { "catz322",  8 }, { "catz501",  8 }, { "catz502",  8 },
	{ "catz503",  0 }, { "catz504",  6 }, { "catz505",  5 }, { "catz506",  3 },
	{ "catz507",  9 }, { "catz508", 11 }, { "catz509", 15 }, { "catz510",  0 },
	{ "catz510a",  0 }, { "catz510b",  0 }, { "catz510c",  0 }, { "catz512", 10 },
	{ "catz513", 10 }, { "cpd001",  6 }, { "cpd002",  9 }, { "cpl001",  1 },
	{ "cpl002",  1 }, { "cpl003", 14 }, { "cpl004", 16 }, { "cpl005", 10 },
	{ "cpl006", 14 }, { "cpl007",  8 }, { "cpl008",  3 }, { "cpl009",  3 },
	{ "cpl010", 11 }, { "cpl011", 13 }, { "cpl012",  2 }, { "cpl013",  0 },
	{ "cpl014",  0 }, { "cpl015",  2 }, { "cpl016", 13 }, { "dch001",  5 },
	{ "dch002",  0 }, { "dch003",  2 }, { "dch004",  0 }, { "drms001",  1 },
	{ "drms002",  0 }, { "drms003", 10 }, { "drms004", 10 }, { "gn1001c",  6 },
	{ "gn2001e",  2 }, { "gn3001h",  1 }, { "gn4001a",  1 }, { "gn5001f",  3 },
	{ "go1001",  0 }, { "go1002", 10 }, { "go1003",  0 }, { "go1004",  8 },
	{ "go1005", 11 }, { "go1006",  5 }, { "go1007", 14 }, { "go1008",  7 },
	{ "go1009",  7 }, { "go1010",  4 }, { "go1011",  5 }, { "go1012",  7 },
	{ "go1013", 12 }, { "go1014", 15 }, { "go1015", 10 }, { "go1016",  2 },
	{ "go1017", 12 }, { "gry001",  4 }, { "gry002",  1 }, { "gry003",  0 },
	{ "gry004",  1 }, { "gry005",  9 }, { "gry006",  8 }, { "gry006a",  3 },
	{ "gry007", 12 }, { "gry008", 14 }, { "gry009",  4 }, { "gry010",  9 },
	{ "gry011",  8 }, { "gt1001",  1 }, { "gt1002",  4 }, { "gt2001",  8 },
	{ "gt2002",  8 }, { "gt3001", 11 }, { "gt3002", 12 }, { "gt3003", 10 },
	{ "gt4001",  5 }, { "gt4002",  6 }, { "jbwk001",  1 }, { "jbwk002", 15 },
	{ "jbwk003",  8 }, { "jbwk004",  4 }, { "jbwk005",  4 }, { "mhare001",  6 },
	{ "mhare002",  3 }, { "mhare003", 13 }, { "mhare004",  1 }, { "mhare005",  4 },
	{ "mhat001", 14 }, { "mhat002", 12 }, { "mhat003",  2 }, { "mhat004",  7 },
	{ "mhat005",  2 }, { "mhat006",  2 }, { "mhat007",  1 }, { "mhat008",  3 },
	{ "min001a",  0 }, { "min002e",  1 }, { "min003d",  1 }, { "min004b",  0 },
	{ "mkt001", 10 }, { "mkt002",  6 }, { "mkt003", 10 }, { "mkt004",  5 },
	{ "mkt005", 12 }, { "mkt006", 10 }, { "mkt007",  4 }, { "mkt008",  3 },
	{ "mkt009", 12 }, { "mkt010",  2 }, { "mkt011",  5 }, { "mkt012",  1 },
	{ "qnr001a",  0 }, { "qnr001b",  0 }, { "qnr001c",  0 }, { "qnr001d",  0 },
	{ "qnr002", 10 }, { "qnr002_long", 10 }, { "qnr003", 11 }, { "qnr003_long", 11 },
	{ "qnr004", 15 }, { "qnr004_long", 15 }, { "qnr004saftey", 15 }, { "rbt000",  1 },
	{ "rbt001",  1 }, { "rbt002",  5 }, { "rbt003", 14 }, { "rbt004",  8 },
	{ "snide1",  1 }, { "snide2",  1 }, { "snide3",  0 }, { "tde001", 15 },
	{ "tde002",  2 }, { "tde003",  7 }, { "tdm001",  6 }, { "tdm002",  0 },
	{ "water1",  6 }, { "water2",  2 }, { "water3",  1 }, { "wtk001",  9 },
	{ "wtk002",  1 }, { "wtk003",  1 }, { "wtk004", 12 }, { "wtk005",  9 },
	{ "wtk006",  3 },
};

static inline int vita_jp_tolower( int c ) {
	return ( c >= 'A' && c <= 'Z' ) ? ( c - 'A' + 'a' ) : c;
}

static inline int vita_jp_is_dialog_font_name( const char *name ) {
	if ( !name || vita_jp_tolower( (unsigned char)name[0] ) != 'j' ) {
		return 0;
	}
	if ( name[1] >= '0' && name[1] <= '1' && name[2] >= '0' && name[2] <= '9' &&
	     vita_jp_tolower( (unsigned char)name[3] ) == 'f' &&
	     vita_jp_tolower( (unsigned char)name[4] ) == 'o' &&
	     vita_jp_tolower( (unsigned char)name[5] ) == 'n' &&
	     vita_jp_tolower( (unsigned char)name[6] ) == 't' && name[7] == '\0' ) {
		int idx = ( name[1] - '0' ) * 10 + ( name[2] - '0' );
		return ( idx >= 0 && idx <= 16 ) ? 1 : 0;
	}
	return 0;
}

static inline int vita_jp_is_custom_font_name( const char *name ) {
	if ( vita_jp_is_dialog_font_name( name ) ) {
		return 1;
	}
	if ( !name || vita_jp_tolower( (unsigned char)name[0] ) != 'j' ) {
		return 0;
	}
	char lower[16];
	size_t n = 0;
	while ( name[n] && n + 1 < sizeof( lower ) ) {
		lower[n] = (char)vita_jp_tolower( (unsigned char)name[n] );
		n++;
	}
	lower[n] = '\0';
	return ( strcmp( lower, "jmapfont" ) == 0 || strcmp( lower, "jcfgfont" ) == 0 ) ? 1 : 0;
}

// Returns 0..16 for j00font..j16font, or -1 if wav_path is not in the Japanese table.
static inline int vita_jp_dialog_font_index( const char *wav_path ) {
	if ( !wav_path || !wav_path[0] ) {
		return -1;
	}
	const char *base = wav_path;
	for ( const char *p = wav_path; *p; p++ ) {
		if ( *p == '/' || *p == '\\' ) {
			base = p + 1;
		}
	}
	if ( !base[0] ) {
		return -1;
	}
	char stem[64];
	size_t len = 0;
	const char *dot = strrchr( base, '.' );
	size_t raw_len = dot ? (size_t)( dot - base ) : strlen( base );
	if ( raw_len == 0 || raw_len >= sizeof( stem ) ) {
		return -1;
	}
	for ( ; len < raw_len; len++ ) {
		stem[len] = (char)vita_jp_tolower( (unsigned char)base[len] );
	}
	stem[len] = '\0';

	size_t lo = 0;
	size_t hi = sizeof( kVitaJpDialogFonts ) / sizeof( kVitaJpDialogFonts[0] );
	while ( lo < hi ) {
		size_t mid = lo + ( hi - lo ) / 2;
		int cmp = strcmp( stem, kVitaJpDialogFonts[mid].stem );
		if ( cmp == 0 ) {
			return (int)kVitaJpDialogFonts[mid].font_idx;
		}
		if ( cmp < 0 ) {
			hi = mid;
		} else {
			lo = mid + 1;
		}
	}
	return -1;
}

#ifdef __cplusplus
}
#endif

#endif // ALICE_VITA_JP_DIALOG_FONT_H
