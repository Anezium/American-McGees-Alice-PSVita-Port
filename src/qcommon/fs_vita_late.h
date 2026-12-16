// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Keep only packed bytes. Parsing a camera or registering a TIKI early
// changes script execution or handle order, even across map transitions.
static struct {
	const char *map, *path;
	unsigned char *data;
	int length;
} vitaLateFiles[] = {
	{ "maps/potears3.bsp", "models/altar_flash.cik", NULL, 0 },
	{ "maps/potears3.bsp", "models/w_me_super.cik", NULL, 0 },
	{ "maps/potears3.bsp", "models/weapons/metaessence/me_super_grow.tan", NULL, 0 },
	{ "maps/potears3.bsp", "models/weapons/metaessence/me_super_idle.tan", NULL, 0 },
	{ "maps/potears3.bsp", "models/weapons/metaessence/me_super_morph.tan", NULL, 0 },
	{ "maps/fortress1.bsp", "models/altar_flash.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/null.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "cams/path_getsmart.cam", NULL, 0 },
	{ "maps/fortress2.bsp", "cams/getsmart_complete.cam", NULL, 0 },
	{ "maps/fortress2.bsp", "cams/archpath1.cam", NULL, 0 },
	{ "maps/fortress2.bsp", "cams/path_jdm1.cam", NULL, 0 },
	{ "maps/fortress2.bsp", "cams/path_jdm2.cam", NULL, 0 },
	{ "maps/fortress2.bsp", "cams/fortress2_archroom.cam", NULL, 0 },
	// Rage Box pickup, HUD and the delayed gas emitter share one cold burst.
	{ "maps/fortress2.bsp", "models/fx_ragebox_light.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "gfx/light/ragebox_lightning.tga", NULL, 0 },
	{ "maps/fortress2.bsp", "gfx/light/ragebox_lightning_fade.tga", NULL, 0 },
	{ "maps/fortress2.bsp", "models/a_rage_back_left.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/alice/rage_back_left.tan", NULL, 0 },
	{ "maps/fortress2.bsp", "models/a_rage_back_right.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/alice/rage_back_right.tan", NULL, 0 },
	{ "maps/fortress2.bsp", "models/a_rage_hair.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/alice/rage_hair.tan", NULL, 0 },
	{ "maps/fortress2.bsp", "models/a_rage_claw.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/alice/rage_claw.tan", NULL, 0 },
	{ "maps/fortress2.bsp", "models/hud_foldout_ragebox.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/ui/hud/itemfoldout/folding.tan", NULL, 0 },
	{ "maps/fortress2.bsp", "models/fx_ragegas.cik", NULL, 0 },
	{ "maps/fortress2.bsp", "models/fx/fx_ragegas/ragegas.tan", NULL, 0 }
};

static void vita_late_load( const char *map ) {
	int budget = 144 * 1024;
	for ( unsigned i = 0; i < sizeof( vitaLateFiles ) / sizeof( vitaLateFiles[0] ); ++i ) {
		free( vitaLateFiles[i].data );
		vitaLateFiles[i].data = NULL;
		if ( !map || Q_stricmp( map, vitaLateFiles[i].map ) ) continue;
		fileHandle_t f;
		int n = FS_FOpenFileRead( vitaLateFiles[i].path, &f, qfalse, qtrue );
		if ( !f ) continue;
		if ( n > 0 && n <= budget && FS_VitaPacked( f ) ) {
			unsigned char *data = malloc( n );
			if ( data && FS_Read( data, n, f ) == n ) {
				vitaLateFiles[i].data = data;
				vitaLateFiles[i].length = n;
				budget -= n;
			} else {
				free( data );
			}
		}
		FS_FCloseFile( f );
	}
}

// The caller owns the returned allocation. Subsequent reads use normal FS.
static unsigned char *vita_late_take( const char *path, int *length ) {
	for ( unsigned i = 0; i < sizeof( vitaLateFiles ) / sizeof( vitaLateFiles[0] ); ++i ) {
		unsigned char *data = vitaLateFiles[i].data;
		if ( !data || strcmp( path, vitaLateFiles[i].path ) ) continue;
		*length = vitaLateFiles[i].length;
		vitaLateFiles[i].data = NULL;
		return data;
	}
	return NULL;
}
