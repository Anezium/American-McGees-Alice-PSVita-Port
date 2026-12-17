#include "cl_ui.h"
#include "class.h"
#include "listener.h"
#include "keys.h"
#include "keycodes.h"
#include "uifloatingconsole.h"
#include "uiwindowmanager.h"
#include "menumanager.h"
#include "menu.h"
#include "uiwidget3d.h"
#include "cl_uiview3d.h"
#include "soundpickerclass.h"
#include "fakkminiconsole.h"
#include "maprunnerclass.h"
#include "uilayout.h"
#include "uidialog.h"
#include "uilist.h"
#include "alicehud.h"
#include "cl_uibind.h"
#include "inventory.h"
#include "bg_public.h"
extern "C" {
#include "client.h"
#include "alias.h"
#include "tiki.h"
}

static UIFloatingConsole *fakk_console;

Vector vec_zero = "0 0 0";

inventory_t client_inv;

bind_t client_bind;

class ConsoleHider : public Listener {
public:
	CLASS_PROTOTYPE( ConsoleHider );

	void DeadConsole( Event *ev );
	void HideConsole( Event *ev );
};

typedef struct
{
	int               stage;
	int               nexttime;
	float             scale;
	float             fadetime;
	float             fadestart;
	float             startalpha;
	float             endalpha;
	UIReggedMaterial *material;
} intro_t;

int            loadingStage;

class mapInfo_t {
public:
	int   zone;
	float scale;
	str   mapname;
	str   textname;
};

int              mapInfoNum;
extern mapInfo_t mapInfo[255];

void PickFile( const char *filename, Listener *listener, Event *ev );

const char       *CvarGetForUI( const char *name, const char *defval );
void              UI_Cvar_Set( const char *var_name, const char *value );
void              ListFilesForUI( const char *filespec );
void              UI_DrawPicStretched( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, bool nonscaled );
void              UI_DrawPicTiled( float x, float y, float w, float h, qhandle_t hShader, bool nonscaled );
qboolean          IsKeyDown( int key );
void              UI_WantsKeyboard( void );
const char       *TranslateWidgetName( const char *name );
int               UI_GetFrameTime( void );
int               UI_GetRealTime( void );
qboolean          UI_IsPlayerAlive( void );
UIReggedMaterial *UI_GetStaticMap( unsigned int index, const char *name );
void              UI_FlushStaticMaps( void );
int               UI_GetZoneForLocalName( const char *name );

void UI_UpdateMenus( void ) {
	menuManager.UpdateAllMenus();
}

void UI_SetLoadingStage( int stage ) {
	loadingStage = stage;
}

static ConsoleHider s_consolehider;

static const char *s_widgettrans[][2] = {
	{ "Label", "FakkLabel" },
	{ NULL, NULL }
};

cvar_t           *ui_consoleposition;
UIReggedMaterial *ui_static_materials[22];
View3D           *view3d;

#pragma warning( push )
#pragma warning( disable : 4189 )
static UIRect2D getDefaultConsoleRectangle( void ) {
	float  pos[4];
	int    i;
	float  w;
	float  h;
	float *pw = &w;
	float *ph = &h;
	USES_CLAMP_ZERO;

	if ( sscanf( ui_consoleposition->string, "%f %f %f %f", &pos[0], &pos[1], &pos[2], &pos[3] ) != 4 ) {
		w = cls.glconfig.vidWidth - 50;
		h = cls.glconfig.vidHeight / 2;
		return UIRect2D( 25, 25, w, h );
	}

	for ( i = 0; i < 4; i++ ) {
		pos[i] = floor( pos[i] );
	}

	SetLowestFloat( pos[0], 0 );
	SetLowestFloat( pos[1], 0 );
	SetLowestFloat( pos[2], 50.0 );
	SetLowestFloat( pos[3], 50.0 );

	SetHighestFloat( pos[0], cls.glconfig.vidWidth );
	SetHighestFloat( pos[1], cls.glconfig.vidHeight );

	return UIRect2D( pos[0], pos[1], pos[2], pos[3] );
}
#pragma warning( pop )

void UI_LoadMapList( const char *filename ) {
	char        name[MAX_OSPATH];
	char       *buffer;
	const char *p;
	const char *token;

	mapInfoNum = 0;

	strcpy( name, filename );
	COM_DefaultExtension( name, sizeof( name ), ".SCR" );
	if ( FS_ReadFileEx( name, (void **)&buffer, qtrue ) != -1 ) {
		p = buffer;
		while ( *p ) {
			token = COM_GetToken( &p, qtrue );
			if ( !*token ) {
				break;
			}

			mapInfo[mapInfoNum].zone = atoi( token );

			token = COM_GetToken( &p, qtrue );
			if ( !*token ) {
				Com_Error( ERR_DROP, "UI_LoadMapList: Missing scale param." );
			}
			mapInfo[mapInfoNum].scale = atof( token );

			token = COM_GetToken( &p, qtrue );
			if ( !*token ) {
				Com_Error( ERR_DROP, "UI_LoadMapList: Missing map file name." );
			}
			mapInfo[mapInfoNum].mapname = token;

			token = COM_GetToken( &p, qtrue );
			if ( !*token ) {
				Com_Error( ERR_DROP, "UI_LoadMapList: Missing text name." );
			}
			mapInfo[mapInfoNum].textname = token;

			mapInfoNum++;
		}

		FS_FreeFile( buffer );
	} else {
		Com_DPrintf( "Warning: UI_LoadMapList", "couldn't load map list text file %s", name );
	}
}

int UI_GetMapIndex( const char *name ) {
	int i;

	if ( !name ) {
		return -1;
	}

	for ( i = 0; i < mapInfoNum; i++ ) {
		if ( mapInfo[i].mapname == name ) {
			return i;
		}
	}

	return -1;
}

const char *UI_GetMapLongName( const char *name ) {
	int  i;
	bool found = false;

	if ( !name ) {
		return NULL;
	}

	for ( i = 0; i < mapInfoNum; i++ ) {
		found = !strcmp( mapInfo[i].mapname.c_str(), name );
		if ( found ) {
			break;
		}
	}

	if ( found ) {
		return mapInfo[i].textname.c_str();
	}

	return NULL;
}

void CL_FillUIImports( void ) {
	uii.DrawBox = re.DrawBox;
	uii.GetShaderHeight = re.GetShaderHeight;
	uii.GetShaderWidth = re.GetShaderWidth;
	uii.DrawString = re.DrawString;
	uii.LoadFont = re.LoadFont;
	uii.RegisterShaderNoMip = re.RegisterShaderNoMip;
	uii.RefreshShaderNoMip = re.RefreshShaderNoMip;
	uii.Scissor = re.Scissor;
	uii.Set2DWindow = re.Set2DWindow;
	uii.SetFull2DWindow = re.SetFull2DWindow;
	uii.SetColor = re.SetColor;
	uii.GetHandle = re.GetHandle;
	uii.ClearScene = re.ClearScene;
	uii.RenderScene = re.RenderScene;
	uii.AddRefEntityToScene = (int ( * )( refEntity_t *ent ))re.AddRefEntityToScene;
	uii.AddLightToScene = re.AddLightToScene;
	uii.Noise = re.Noise;
	uii.Cbuf_AddText = Cbuf_AddText;
	uii.Cvar_Get = CvarGetForUI;
	uii.Cvar_Reset = Cvar_Reset;
	uii.Cvar_Find = Cvar_FindVar;
	uii.Cvar_Set = UI_Cvar_Set;
	uii.PickFile = PickFile;
	uii.FreeFile = FS_FreeFile;
	uii.ListFiles = ListFilesForUI;
	uii.ReadFile = (int ( * )( const char *qpath, char **buffer, int quiet ))FS_ReadFileEx;
	uii.WriteTextFile = FS_WriteTextFile;
	uii.DrawPicStretched = UI_DrawPicStretched;
	uii.DrawPicTiled = UI_DrawPicTiled;
	uii.StartLocalSound = S_StartLocalSound;
	uii.RegisterSound = S_RegisterSound;
	uii.Alias_Add = Alias_Add;
	uii.Alias_FindRandom = Alias_FindRandom;
	uii.Error = Com_Error;
	uii.IsKeyDown = IsKeyDown;
	uii.Milliseconds = Sys_Milliseconds;
	uii.Printf = Com_Printf;
	uii.DPrintf = Com_DPrintf;
	uii.GetClipboard = Sys_GetWholeClipboard;
	uii.SetClipboard = Sys_SetClipboard;
	uii.CompleteCommandByNumber = Cmd_CompleteCommandByNumber;
	uii.CompleteVariableByNumber = Cvar_CompleteVariableByNumber;
	uii.WantsKeyboard = UI_WantsKeyboard;
	uii.TranslateWidgetName = TranslateWidgetName;
	uii.GetKeynameForCommand = Key_GetKeynameForCommand;
	uii.Key_GetBinding = Key_GetBinding;
	uii.Key_SetBinding = Key_SetBinding;
	uii.GetKeysForCommand = Key_GetKeysForCommand;
	uii.KeynumToString = Key_KeynumToString;
	uii.TIKI_Tag_NameToNum = TIKI_Tag_NameToNum;
	uii.TIKI_Anim_NumForName = TIKI_Anim_NumForName;
	uii.TIKI_Anim_NumFrames = TIKI_Anim_NumFrames;
	uii.TIKI_Anim_Time = TIKI_Anim_Time;
	uii.TIKI_Surface_NameToNum = TIKI_Surface_NameToNum;
	uii.ModelBounds = re.ModelBounds;
	uii.RegisterModel = re.RegisterModel;
	uii.DrawModel = CL_Draw3DModel;
	uii.GetFrameTime = UI_GetFrameTime;
	uii.GetRealTime = UI_GetRealTime;
	uii.IsPlayerAlive = UI_IsPlayerAlive;
	uii.GetStaticMap = UI_GetStaticMap;
	uii.FlushStaticMaps = UI_FlushStaticMaps;
	uii.GetMapLongName = UI_GetMapLongName;
	uii.GetMapTitle = UI_GetMapLongName;
	uii.GetZoneForLocalName = UI_GetZoneForLocalName;
	uii.RefreshStaticShaderNoMip = re.RefreshStaticShaderNoMip;
}

const char *s_mainmenuname = "main";

CLASS_DECLARATION( Listener, ConsoleHider, NULL ) {
	{ &UIFloatingWindow::W_ClosePressed, &ConsoleHider::HideConsole },
	{ &W_Destroyed, &ConsoleHider::DeadConsole },
	{ NULL, NULL }
};
void ConsoleHider::DeadConsole( Event *ev ) {
	if ( fakk_console && !fakk_console->IsDying() ) {
		delete fakk_console;
		fakk_console = NULL;
	}
}

void ConsoleCommandHandler( const char *text ) {
	Cbuf_AddText( text );
}


typedef struct
{
	int         x;
	int         y;
	int         w;
	int         h;
	const char *shader;
	int         zone;
} hiddenMap_t;

int         hiddenMapNum = 13;
hiddenMap_t hiddenMaps[] = {
	{ 107, 210, 256, 256, "ui/worldmap/region2_1.tga", 2 },
	{ 363, 210, 256, 256, "ui/worldmap/region2_2.tga", 2 },
	{ 97, 223, 128, 128, "ui/worldmap/region3.tga", 3 },
	{ 14, 207, 64, 128, "ui/worldmap/region4_1.tga", 4 },
	{ 78, 116, 256, 256, "ui/worldmap/region4_2.tga", 4 },
	{ 13, 36, 256, 256, "ui/worldmap/region5.tga", 5 },
	{ 13, 16, 256, 128, "ui/worldmap/region6_1.tga", 6 },
	{ 269, 16, 64, 128, "ui/worldmap/region6_2.tga", 6 },
	{ 269, 158, 256, 256, "ui/worldmap/region7.tga", 7 },
	{ 372, 210, 256, 256, "ui/worldmap/region8_1.tga", 8 },
	{ 372, 10, 256, 200, "ui/worldmap/region8_2.tga", 8 },
	{ 349, 16, 256, 256, "ui/worldmap/region9_1.tga", 9 },
	{ 222, 16, 128, 256, "ui/worldmap/region9_2.tga", 9 }
};

typedef struct
{
	int         x;
	int         y;
	const char *shader;
} zoneText_t;

zoneText_t zoneText[] = {
	{ 20, 318, "ui/worldmap/zone_1.tga" },
	{ 237, 354, "ui/worldmap/zone_2.tga" },
	{ 69, 225, "ui/worldmap/zone_3.tga" },
	{ 179, 188, "ui/worldmap/zone_4.tga" },
	{ 23, 135, "ui/worldmap/zone_5.tga" },
	{ 76, 1, "ui/worldmap/zone_6.tga" },
	{ 285, 219, "ui/worldmap/zone_7.tga" },
	{ 495, 243, "ui/worldmap/zone_8.tga" },
	{ 430, 40, "ui/worldmap/zone_9.tga" }
};
int zoneTextNum = 9;

static const char *mapLocalNames[][4] = {
	{ "Dementia", "La démence", "Demencia", "Dementia" },
	{ "Pandemonium", "Le tohu-bohu", "Pandemonium", "Pandemonium" },
	{ "Festung der Türen", "La forteresse des portes", "Fortaleza de las Puertas", "Fortress of Doors" },
	{ "Jenseits der Wand", "Derrière le mur", "Más allá del Muro", "Beyond the Wall" },
	{ "Schulschwindel", "A l'ékol", "Aturdimiento Eskolar", "Skool Daze" },
	{ "Schulschluss", "L'ékol est finie", "Fuera del Kolegio", "Skool's Out" },
	{ "Tränensee", "La mare de larmes", "Piscina de Lágrimas", "Pool of Tears" },
	{ "Versteck", "La cachette creuse", "Falso Escondite", "Hollow Hideaway" },
	{ "Gerechte Belohnung", "Juste du dessert", "A los Postres", "Just Desserts" },
	{ "Unterwasserwelt", "Le territoire uniforme", "Campo Alcachofado", "Wholly Morel Ground" },
	{ "Trockene Landung", "La terre ferme", "Aterrizaje en Seco", "Dry Landing" },
	{ "Krautland", "Le fossé herbu", "Frontera Herbácea", "Herbaceous Border" },
	{ "Rollende Steine", "Les pierres qui roulent", "Canto Rodado", "Rolling Stones" },
	{ "Eisiger Empfang", "Réception glaciale", "Gélida Recepción", "Icy Reception" },
	{ "Pilzwald", "La flore fongiféroce", "Flora Fungosa", "Fungiferous Flora" },
	{ "Reich des Tausendfüßlers", "Le sanctuaire du mille-pattes", "Santuario Cienpiés", "Centipede's Sanctum" },
	{ "Verschwörung der Raupe", "L'énigme du Bombyx", "Conspiración", "Caterpillar's Plot" },
	{ "Das weiße Königreich", "Le royaume blafard", "Reino Pálido", "Pale Realm" },
	{ "Rochade", "Roque", "Enrocar", "Castling" },
	{ "Schachmatt in Rot", "Echec et mat rouge", "Jaque Mate en Rojo", "Checkmate in Red" },
	{ "Spiegelbild", "Le reflet", "La Imagen del Espejo", "Mirror Image" },
	{ "Verrücktes Uhrwerk", "L'horloge démente", "Relojería Alocada", "Crazed Clockwork" },
	{ "Gesicht", "Face-à-face", "Sobre la Cara", "About Face" },
	{ "Brennende Neugier", "Brûlante curiosité", "Curiosidad Enfermiza", "Burning Curiosity" },
	{ "Jabberwockys Behausung", "La tanière du bredoulocheux", "Guarida de Fablistanón ", "Jabberwock's Lair" },
	{ "Majestätischer Irrgarten", "Le dédale majestueux", "Laberinto Majestuoso", "Majestic Maze" },
	{ "Terror in der Luft", "La terreur aérienne", "Terror Aéreo", "Airborne Terror" },
	{ "Rätselhafter Wahnsinn", "La folie mystique", "Locura Mística", "Mystifying Madness" },
	{ "Unter Wasser", "Le piège aquatique", "Waguas Navegables", "Water Logged" },
	{ "Labyrinthische Revanche", "La vengeance du labyrinthe", "Venganza Laberíntica", "Labyrinthine Revenge" },
	{ "Machenschaften", "Machinations", "Maquinaciones", "Machinations" },
	{ "Königliche Wut", "La fureur royale", "Furia Real", "Royal Rage" },
	{ "Königliche Schlacht", "La bataille royale", "Batalla Real", "Battle Royale" },
	{ "Himmelfahrt", "L'ascension", "Ascensión", "Ascension" },
	{ "Schlosswache", "Veille au château", "Guardar el Castillo", "Castle Keep" },
	{ "Im Herzen der Dunkelheit", "Le coeur des ténèbres", "Corazón de las Tinieblas", "Heart of Darkness" },
};

int UI_GetZoneForLocalName( const char *name ) {
	int i;
	int j;

	if ( !name ) {
		return -1;
	}

	for ( i = 0; i < mapInfoNum; i++ ) {
		for ( j = 0; j < 4; j++ ) {
			if ( strstr( name, mapLocalNames[i][j] ) ) {
				return mapInfo[i].zone - 1;
			}
		}
	}

	return -1;
}

qboolean UI_MenuActive( void ) {
	return (qboolean)( menuManager.CurrentMenu() != NULL );
}

qboolean UI_IsServerLoading( void ) {
	return (qboolean)( server_loading != 0 );
}

qboolean UI_ConsoleActive( void ) {
	return (qboolean)( fakk_console && fakk_console->getShow() );
}

void UI_OpenConsole( void ) {
	if ( fakk_console ) {
		fakk_console->setShow( true );
		uWinMan.ActivateControl( fakk_console );
		IN_MouseOn();
	}
}

#ifdef ALICE_VITA
#include "../../vita/levelselect_ui.inc"
#endif
void UI_KeyEvent( int key, unsigned int time ) {
#ifdef ALICE_VITA
	if ( LevelMenuActive() && LevelKey( key ) ) return;
#endif
	uWinMan.KeyEvent( key, time );
}

void UI_CharEvent( int ch ) {
	uWinMan.CharEvent( ch );
}

void UI_ClearBackground( void ) {
	re.SetFull2DWindow( qtrue );
	re.SetColor( g_color_table[0] );
	re.DrawBox( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight );
	re.SetColor( NULL );
	re.SetFull2DWindow( qfalse );
}

void UI_ActivateView3D( void ) {
	if ( view3d && !UI_MenuActive() ) {
		view3d->setShow( true );
		uWinMan.ActivateControl( view3d );
	}
}

static intro_t intro_stage;

void UI_DrawIntro( void ) {
	vec4_t color;
	float  frac;
	float  scale;
	float  right;
	float  bottom;
	float  w;
	float  h;

	if ( ( intro_stage.stage > 0 ) && intro_stage.material && intro_stage.material->hMat ) {
		color[0] = 1;
		color[1] = 1;
		color[2] = 1;
		color[3] = 1;

		if ( intro_stage.fadetime ) {
			frac = (float)( cls.realtime - intro_stage.fadestart ) / intro_stage.fadetime;
			if ( frac < 0 ) {
				frac = 0;
			} else if ( frac > 1 ) {
				frac = 1;
			}

			color[3] = intro_stage.startalpha + ( intro_stage.endalpha - intro_stage.startalpha ) * frac;
		}

		right = view3d->getFrame().getMaxX(), bottom = view3d->getFrame().getMaxY();

		scale = intro_stage.scale ? intro_stage.scale : 1;
		if ( cls.glconfig.vidHeight > 720 ) {
			scale *= cls.glconfig.vidHeight / 720.0;
		}

		w = re.GetShaderWidth( intro_stage.material->hMat ) * scale;
		h = re.GetShaderHeight( intro_stage.material->hMat ) * scale;
		if ( w > right ) {
			h *= right / w;
			w = right;
		}

		re.SetFull2DWindow( qtrue );
		re.SetColor( color );
		re.DrawStretchPic( ( right - w ) * 0.5, ( bottom - h ) * 0.5, w, h, 0, 0, 1, 1, intro_stage.material->hMat );
		re.SetColor( NULL );
		re.SetFull2DWindow( qfalse );
	}
}

qboolean UI_MenuUp( void ) {
	return (qboolean)( menuManager.CurrentMenu() != NULL );
}

char        msgBoxText[512] = "LOC No Save Device was chosen. Saving and Loading will not occur until a valid device is chosen. You can select a device from the Load-Save menu by pressing 'Back' on the controller.";
const char *msgBoxAccept = "Accept (A/X)";
const char *msgBoxDecline = "Decline (B/O)";
int         msgBoxIsNotification;
int         msgBoxTime;
int         msgBoxTimeout;
int         msgBoxQuickSaveIcon;
void ( *msgBoxCallback )( int accepted );
UIFont *msgBoxFont;

int msgBoxActive;

qboolean UI_MessageBoxResponse( qboolean accept, qboolean decline ) {
	if ( !msgBoxActive ) {
		return qtrue;
	}

	if ( Sys_Milliseconds() - msgBoxTime < 50 ) {
		return qfalse;
	}

	if ( msgBoxAccept && accept ) {
		msgBoxActive = 0;
		if ( msgBoxCallback ) {
			msgBoxCallback( 1 );
		}
		return qtrue;
	}

	if ( msgBoxDecline && decline ) {
		msgBoxActive = 0;
		if ( msgBoxCallback ) {
			msgBoxCallback( 0 );
		}
		return qtrue;
	}

	return qfalse;
}

void UI_ClearMessageBox( void ) {
	msgBoxActive = 0;
}

void UI_ShowMessageBox( const char *text, const char *accept, const char *decline, void ( *callback )( int accepted ) ) {
	if ( msgBoxActive ) {
		return;
	}

	msgBoxActive = 1;
	strcpy( msgBoxText, text );
	msgBoxAccept = accept;
	msgBoxDecline = decline;
	msgBoxCallback = callback;
	msgBoxTime = Sys_Milliseconds();
	msgBoxTimeout = 0;
	msgBoxQuickSaveIcon = 0;
	msgBoxIsNotification = 0;
}

void UI_ShowNotification( int index ) {
	UI_ShowMessageBox( Loc_GetString( index ), NULL, NULL, NULL );
	msgBoxIsNotification = 1;
	if ( ( index == 38 ) || ( index == 39 ) ) {
		msgBoxTimeout = 1000;
	}
}

void UI_ShowMessageOK( int index ) {
	UI_ShowMessageBox( Loc_GetString( index ), Loc_GetString( 35 ), NULL, NULL );
}

void UI_ShowMessageYesNo( int index, void ( *callback )( int accepted ) ) {
	UI_ShowMessageBox( Loc_GetString( index ), Loc_GetString( 37 ), Loc_GetString( 36 ), callback );
}

void UI_ListMenus_f( void ) {
	menuManager.ListMenus();
}

qboolean UI_BindActive( void ) {
	return (qboolean)( uWinMan.BindActive() != NULL );
}

void UI_ShowCursor( qboolean show ) {
	uWinMan.showCursor( show != 0 );
}

#ifdef ALICE_VITA
extern "C" int UI_VitaUpdateMenu( void ) {
	Menu *menu = menuManager.CurrentMenu();
	return cls.state == CA_DISCONNECTED && !server_loading && !msgBoxActive &&
	       !menuManager.isLocked() && !UI_ConsoleActive() && !UI_BindActive() && menu && menu->isVisible() &&
	       ( menu->m_name == "title" || menu->m_name == "main" );
}

extern "C" int UI_VitaLoadSave( void ) {
	Menu *menu = menuManager.CurrentMenu();
	return menu && menu->m_name == "loadsave";
}

extern "C" int UI_VitaGameOptions( void ) {
	Menu *menu = menuManager.CurrentMenu();
	return menu && menu->m_name == "controls" && active_group == "group_game";
}
#endif

qboolean UI_TitleMenuActive( void ) {
	if ( menuManager.CurrentMenu() && ( menuManager.CurrentMenu()->m_name == "title" ) ) {
		return qtrue;
	}

	return qfalse;
}

qboolean UI_IsPlayerAlive( void ) {
	return (qboolean)( cls.state >= CA_ACTIVE && ( cl.snap.ps.stats[STAT_HEALTH] > 0 || cl.snap.ps.pm_type != PM_DEAD ) );
}

void UI_UpdateConnectionString( void ) {
}

void UI_ParseServerInfoMessage( void ) {
}

void UI_DrawConnectText( void ) {
}

void UI_DrawConnect( void ) {
}

void CL_PingServers_f( void ) {
	int      i;
	netadr_t adr;
	char     name[32];
	char    *adrstring;
	cvar_t  *noudp;
	cvar_t  *noipx;

	Com_Printf( "pinging broadcast...\n" );

	noudp = Cvar_Get( "noudp", "0", CVAR_INIT );
	if ( !noudp->integer ) {
		adr.type = NA_BROADCAST;
		adr.port = BigShort( PORT_SERVER );
		NET_OutOfBandPrint( NS_CLIENT, adr, "info %i", PROTOCOL_VERSION );
	}

	noipx = Cvar_Get( "noipx", "0", CVAR_INIT );
	if ( !noipx->integer ) {
		adr.type = NA_BROADCAST_IPX;
		adr.port = BigShort( PORT_SERVER );
		NET_OutOfBandPrint( NS_CLIENT, adr, "info %i", PROTOCOL_VERSION );
	}

	for ( i = 0; i < 16; i++ ) {
		Com_sprintf( name, sizeof( name ), "adr%i", i );
		adrstring = Cvar_VariableString( name );
		if ( !adrstring || !adrstring[0] ) {
			continue;
		}

		Com_Printf( "pinging %s...\n", adrstring );
		if ( !NET_StringToAdr( adrstring, &adr ) ) {
			Com_Printf( "Bad address: %s\n", adrstring );
			continue;
		}

		if ( !adr.port ) {
			adr.port = BigShort( PORT_SERVER );
		}

		NET_OutOfBandPrint( NS_CLIENT, adr, "info %i", PROTOCOL_VERSION );
	}
}

void UI_SoundPicker_f( void ) {
	new SoundPickerClass;
}

bool UI_LoadNotepadFile( const char *name );

void UI_Notepad_f( void ) {
	UI_LoadNotepadFile( ( Cmd_Argc() > 1 ) ? Cmd_Argv( 1 ) : NULL );
}

const char *CvarGetForUI( const char *name, const char *defval ) {
	cvar_t *cvar;

	cvar = Cvar_FindVar( name );
	if ( cvar ) {
		if ( cvar->latchedString && cvar->latchedString[0] ) {
			return cvar->latchedString;
		}

		return cvar->string;
	}

	return defval;
}

void ListFilesForUI( const char *filespec ) {
	int    i;
	int    numfiles;
	char **filelist;

	filelist = FS_ListFiles( "", filespec, &numfiles );
	for ( i = 0; i < numfiles; i++ ) {
		uii.AddFileToList( filelist[i] );
	}

	FS_FreeFileList( filelist );
}

qboolean IsKeyDown( int key ) {
	return keys[key].down;
}

void UI_WantsKeyboard( void ) {
	cls.keyCatchers |= KEYCATCH_UI;
}

const char *TranslateWidgetName( const char *name ) {
	int i;

	for ( i = 0; s_widgettrans[i][0]; i++ ) {
		if ( !strcmp( s_widgettrans[i][0], name ) ) {
			return s_widgettrans[i][1];
		}
	}

	return NULL;
}

int UI_GetFrameTime( void ) {
	return cls.frametime;
}

int UI_GetRealTime( void ) {
	return cls.realtime;
}

void UI_Cvar_Set( const char *var_name, const char *value ) {
	Cvar_Set2( var_name, value, qfalse );
}

void UI_DrawPicStretched( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, bool nonscaled ) {
	float xscale;
	float yscale;

	if ( !nonscaled ) {
		xscale = UI_GetWidthScale();
		yscale = UI_GetHeightScale();
		x *= xscale;
		y *= yscale;
		w *= xscale;
		h *= yscale;
	}

	re.DrawStretchPic( x, y, w, h, s1, t1, s2, t2, hShader );
}

void UI_DrawPicTiled( float x, float y, float w, float h, qhandle_t hShader, bool nonscaled ) {
	float xscale;
	float yscale;

	if ( !nonscaled ) {
		xscale = UI_GetWidthScale();
		yscale = UI_GetHeightScale();
		x *= xscale;
		y *= yscale;
		w *= xscale;
		h *= yscale;
	}

	re.DrawTilePic( x, y, w, h, hShader );
}

static qboolean ui_controllerMenus;
static int      ui_mouseMove;
static int      ui_mouseMoveTime;
#ifdef ALICE_VITA
static qboolean ui_vitaCursor;

extern "C" void UI_SetVitaCursor( qboolean show ) {
	ui_vitaCursor = show;
}
#endif

void UI_SetControllerMenus( qboolean controller ) {
#ifdef ALICE_VITA
	(void)controller;
	ui_controllerMenus = qtrue;
#else
	ui_controllerMenus = controller;
#endif
	ui_mouseMove = 0;
}

void UI_MouseEvent( int dx, int dy ) {
#ifdef ALICE_VITA
	if ( dx || dy ) {
		ui_vitaCursor = qtrue;
	}
	return;
#endif
	if ( cls.realtime - ui_mouseMoveTime > 500 ) {
		ui_mouseMove = 0;
	}

	ui_mouseMoveTime = cls.realtime;
	ui_mouseMove += abs( dx ) + abs( dy );
	if ( ui_mouseMove > 16 ) {
		UI_SetControllerMenus( qfalse );
	}
}

void CL_FillUIDef( void ) {
	CL_GetMouseState( &uii.mouseX, &uii.mouseY, &uii.mouseButtons );
#ifdef ALICE_VITA
	if ( !ui_vitaCursor ) {
		uii.mouseX = 0;
		uii.mouseY = cls.glconfig.vidHeight / 2;
	}
#else
	if ( uii.mouseButtons ) {
		UI_SetControllerMenus( qfalse );
	}

	if ( menuManager.isController() ) {
		uii.mouseX = 0;
		uii.mouseY = cls.glconfig.vidHeight / 2;
	}
#endif

	uii.guiMouse = (qboolean)( in_guimouse != 0 );
	uii.realtime = cls.realtime;
	uii.vidHeight = cls.glconfig.vidHeight;
	uii.vidWidth = cls.glconfig.vidWidth;
	uii.wideScreen = cls.glconfig.wideScreen;
}

void CL_BeginRegistration( void ) {
	cvar_t *maxfps;

	re.BeginRegistration( &cls.glconfig );
	maxfps = Cvar_Get( "com_maxfps", "85", CVAR_ARCHIVE );
	if ( !strcmp( maxfps->string, maxfps->resetString ) && Cvar_VariableIntegerValue( "r_swapInterval" ) && ( cls.glconfig.displayFrequency > maxfps->integer ) && ( cls.glconfig.displayFrequency <= 360 ) ) {
		Cvar_SetValue( "com_maxfps", cls.glconfig.displayFrequency );
	}
	CL_UpdateLoadingScreen();
	uWinMan.RegisterShadersFromList();
}

void CL_EndRegistration( void ) {
	S_EndRegistration();
	re.EndRegistration();
	Com_TouchMemory();
}

static int ui_paused;

qboolean UI_MenuPaused( void ) {
	return (qboolean)( ui_paused == 1 );
}

void UI_ServerLoaded( void ) {
	ui_paused = 0;
	if ( paused->integer ) {
		Com_Pause_f();
	}

	server_loading = 0;
	UI_ActivateView3D();
}

void UI_UpdateCenterPrint( const char *s, float alpha ) {
	view3d->UpdateCenterPrint( s, alpha );
}

void UI_UpdateLocationPrint( int x, int y, const char *s, float alpha, int width, int height ) {
	view3d->UpdateLocationPrint( x, y, s, alpha, width, height );
}

void UI_CenterPrint_f( void ) {
	float alpha;

	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "Usage: centerprint string [alpha]\n" );
		return;
	}

	alpha = 1;
	if ( Cmd_Argc() > 2 ) {
		alpha = atof( Cmd_Argv( 2 ) );
	}

	UI_UpdateCenterPrint( Cmd_Argv( 1 ), alpha );
}

void UI_LocationPrint_f( void ) {
	int   x;
	int   y;
	float alpha;
	int   width;
	int   height;

	height = width = -1;

	if ( Cmd_Argc() < 4 ) {
		Com_Printf( "Usage: locationprint x y string [alpha]\n" );
		return;
	}

	alpha = 1;
	x = atol( Cmd_Argv( 1 ) );
	y = atol( Cmd_Argv( 2 ) );
	if ( Cmd_Argc() > 4 ) {
		alpha = atof( Cmd_Argv( 4 ) );
	}

	if ( Cmd_Argc() > 6 ) {
		width = atol( Cmd_Argv( 5 ) );
		height = atol( Cmd_Argv( 6 ) );
	}

	UI_UpdateLocationPrint( x, y, Cmd_Argv( 3 ), alpha, width, height );
}

cvar_t *ui_inventoryfile;

void UI_LoadInventory_f( void ) {
	UI_CloseInventory();
	CL_LoadInventory( ui_inventoryfile->string, &client_inv );
}

void UI_ClearState( void ) {
	S_FadeSound( 0 );
}

cvar_t                 *ui_console;
cvar_t                 *ui_minicon;
static FakkMiniconsole *mini_console;
mapInfo_t               mapInfo[255];

void UI_CheckRestart( void ) {
	if ( ui_console->integer && !fakk_console ) {
		fakk_console = new UIFloatingConsole;
		fakk_console->Create( NULL, getDefaultConsoleRectangle(), "FAKK2 Console", UBlue, UWhite );
		fakk_console->setConsoleHandler( ConsoleCommandHandler );
		fakk_console->setConsoleBackground( UBlack, 0.8f );
		fakk_console->setShow( false );
		fakk_console->setNoRescale( true );
		fakk_console->Connect( &s_consolehider, UIFloatingWindow::W_ClosePressed, UIFloatingWindow::W_ClosePressed );
		fakk_console->Connect( &s_consolehider, W_Destroyed, W_Destroyed );
	}

	if ( !ui_console->integer && fakk_console && !developer->integer ) {
		fakk_console->SendSignal( W_Destroyed );
	}

	if ( ui_minicon->integer && !mini_console ) {
		mini_console = new FakkMiniconsole;
		mini_console->Create( UISize2D( 500, 100 ), UWhite, UColor( 0, 0.5f, 1, 1 ), 0.2f );
		mini_console->setAlwaysOnBottom( true );
		mini_console->setNoRescale( true );
		mini_console->setBorderStyle( BORDER_NONE );
	}

	if ( !ui_minicon->integer && mini_console ) {
		delete mini_console;
		mini_console = NULL;
	}

	menuManager.CheckRestart();
}

void UI_ResetCvars( void ) {
	if ( Cmd_Argc() > 1 ) {
		menuManager.ResetCVars( Cmd_Argv( 1 ) );
	} else {
		menuManager.ResetCVars( NULL );
	}
}

void UI_RestoreCvars( void ) {
	if ( Cmd_Argc() > 1 ) {
		menuManager.RestoreCVars( Cmd_Argv( 1 ) );
	} else {
		menuManager.RestoreCVars( NULL );
	}
}

void UI_SetCvars( void ) {
	if ( Cmd_Argc() > 1 ) {
		menuManager.SaveCVars( Cmd_Argv( 1 ) );
	} else {
		menuManager.SaveCVars( NULL );
	}
#ifdef ALICE_VITA
	Com_WriteConfiguration();
	if ( Cmd_Argc() > 1 && !Q_stricmp( Cmd_Argv( 1 ), "group_game" ) ) {
		if ( !( cvar_modifiedFlags & CVAR_ARCHIVE ) &&
		     Loc_PreviewChoiceChanged( Cvar_VariableString( "vita_lang" ), Vita_GetSystemLanguage() ) ) {
			UI_ShowMessageBox( Loc_GetRestartNotice(), Loc_GetString( 35 ), NULL, NULL );
		}
	}
#endif
}

void UI_ShowMouse_f( void ) {
	if ( view3d->IsActive() ) {
		uWinMan.DeactivateCurrentControl();
	}
}

void UI_HideMouse_f( void ) {
	if ( !view3d->IsActive() ) {
		uWinMan.ActivateControl( view3d );
		IN_MouseOff();
	}
}

void UI_ToggleConsole_f( void ) {
	if ( !ui_console->integer && fakk_console && !developer->integer ) {
		if ( fakk_console->IsThisOrChildActive() ) {
			UI_CloseConsole();
		}
		delete fakk_console;
		fakk_console = NULL;
	} else if ( ui_console->integer && !fakk_console ) {
		fakk_console = new UIFloatingConsole;
		fakk_console->Create( NULL, getDefaultConsoleRectangle(), "Alice Console", URed, UWhite );
		fakk_console->setConsoleHandler( ConsoleCommandHandler );
		fakk_console->setConsoleBackground( UColor( 0, 0, 0, 1 ), 0.6f );
		fakk_console->setConsoleColor( UWhite );
		fakk_console->setShow( false );
		fakk_console->setNoRescale( true );
		fakk_console->Connect( &s_consolehider, UIFloatingWindow::W_ClosePressed, UIFloatingWindow::W_ClosePressed );
		fakk_console->Connect( &s_consolehider, W_Destroyed, W_Destroyed );
	}
}

cvar_t   *ui_hud;
AliceHud *alicehud;

void UI_Hud_f( void ) {
	int hide;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: ui_hud [1|0]" );
		return;
	}

	hide = !atoi( Cmd_Argv( 1 ) );
	ui_hud->integer = !hide;
	if ( alicehud ) {
		alicehud->setShow( !hide );
	}
}

void UI_ClearConsole_f( void ) {
	if ( fakk_console ) {
		fakk_console->Clear();
	}
}

void SetIntroStage( int stage ) {
	intro_stage.stage = stage;
}

int GetIntroStage( void ) {
	return intro_stage.stage;
}

void SaveConsoleRectangle( void ) {
	bool minimized;

	if ( !fakk_console ) {
		return;
	}

	minimized = fakk_console->IsMinimized();
	if ( minimized ) {
		fakk_console->ProcessEvent( UIFloatingWindow::W_MinimizePressed );
	}

	if ( !fakk_console->IsMinimized() ) {
		UIRect2D frame = fakk_console->getFrame();
		Cvar_Set( "ui_consoleposition", va( "%d %d %d %d", (int)frame.getMinX(), (int)frame.pos.y, (int)frame.size.width, (int)frame.size.height ) );
		if ( minimized ) {
			fakk_console->ProcessEvent( UIFloatingWindow::W_MinimizePressed );
		}
	}
}

void LoadConsoleRectangle( void ) {
	bool minimized;

	if ( !fakk_console ) {
		return;
	}

	minimized = fakk_console->IsMinimized();
	if ( minimized ) {
		fakk_console->ProcessEvent( UIFloatingWindow::W_MinimizePressed );
	}

	if ( !fakk_console->IsMinimized() && minimized ) {
		fakk_console->ProcessEvent( UIFloatingWindow::W_MinimizePressed );
	}
}

const char *CL_GetCurrentWeaponsStringCommand( void ) {
	static char str[1024];
	const char *left = "";
	const char *right = "";

	str[0] = 0;

	if ( cl.snap.ps.activeItems[ITEM_NAME_WEAPON_DUAL] >= 0 ) {
		left = CL_ConfigString( cl.snap.ps.activeItems[ITEM_NAME_WEAPON_DUAL] + CS_ITEMS );
		if ( strpbrk( left, "\";\r\n" ) ) {
			return "holster\n";
		}
		Com_sprintf( str, sizeof( str ), "use \"%s\" dual", left );
		return str;
	}

	if ( cl.snap.ps.activeItems[ITEM_NAME_WEAPON_LEFT] >= 0 ) {
		left = CL_ConfigString( cl.snap.ps.activeItems[ITEM_NAME_WEAPON_LEFT] + CS_ITEMS );
	}

	if ( cl.snap.ps.activeItems[ITEM_NAME_WEAPON_RIGHT] >= 0 ) {
		right = CL_ConfigString( cl.snap.ps.activeItems[ITEM_NAME_WEAPON_RIGHT] + CS_ITEMS );
	}

	if ( strpbrk( left, "\";\r\n" ) || strpbrk( right, "\";\r\n" ) ) {
		return "holster\n";
	}

	if ( strlen( left ) && strlen( right ) ) {
		Com_sprintf( str, sizeof( str ), "dualwield \"%s\" \"%s\"\n", left, right );
	} else if ( strlen( left ) ) {
		Com_sprintf( str, sizeof( str ), "use \"%s\" left\n", left );
	} else if ( strlen( right ) ) {
		Com_sprintf( str, sizeof( str ), "use \"%s\" right\n", right );
	} else {
		return "holster\n";
	}

	return str;
}

#pragma inline_depth( 0 )
UIReggedMaterial *UI_GetStaticMap( unsigned int index, const char *name ) {
	if ( index <= 19 ) {
		if ( ui_static_materials[index + 1] ) {
			ui_static_materials[index + 1] = uWinMan.RefreshStaticShader( ui_static_materials[index + 1]->name, name );
			return ui_static_materials[index + 1];
		}

		ui_static_materials[index + 1] = uWinMan.RefreshStaticShader( str( "<static" ) + (int)index + str( ">" ), name );
		ui_static_materials[index + 1] = uWinMan.RefreshStaticShader( ui_static_materials[index + 1]->name, name );
		return ui_static_materials[index + 1];
	}

	Com_Error( ERR_DROP, "UI_GetStaticMap( %d ) out of range.\n", index );
	return NULL;
}
#pragma inline_depth()


void UI_FlushStaticMaps( void ) {
	int i;

	for ( i = 1; i < 21; i++ ) {
		if ( ui_static_materials[i] ) {
			ui_static_materials[i] = uWinMan.RefreshStaticShader( ui_static_materials[i]->name, "ui/flush.tga" );
		}
	}
}

void UI_DrawStaticScreen( const char *name ) {
	float             xscale;
	float             yscale;
	UIReggedMaterial *map;

	xscale = UI_GetWidthScale();
	yscale = UI_GetHeightScale();

	re.SetColor( colorWhite );
	map = UI_GetStaticMap( 0, "ui/worldmap/worldmapA" );
	re.DrawStretchPic( 0.0 * xscale, 0.0 * yscale, xscale * 256.0, yscale * 256.0, 0, 0, 1, 1, map->hMat );
	map = UI_GetStaticMap( 1, "ui/worldmap/worldmapB" );
	re.DrawStretchPic( xscale * 256.0, 0.0 * yscale, xscale * 256.0, yscale * 256.0, 0, 0, 1, 1, map->hMat );
	map = UI_GetStaticMap( 2, "ui/worldmap/worldmapC" );
	re.DrawStretchPic( xscale * 512.0, 0.0 * yscale, xscale * 128.0, yscale * 256.0, 0, 0, 1, 1, map->hMat );
	map = UI_GetStaticMap( 3, "ui/worldmap/worldmapD" );
	re.DrawStretchPic( 0.0 * xscale, yscale * 256.0, xscale * 256.0, yscale * 224.0, 0, 0, 1, 1, map->hMat );
	map = UI_GetStaticMap( 4, "ui/worldmap/worldmapE" );
	re.DrawStretchPic( xscale * 256.0, yscale * 256.0, xscale * 256.0, yscale * 224.0, 0, 0, 1, 1, map->hMat );
	map = UI_GetStaticMap( 5, "ui/worldmap/worldmapF" );
	re.DrawStretchPic( xscale * 512.0, yscale * 256.0, xscale * 128.0, yscale * 224.0, 0, 0, 1, 1, map->hMat );
}

void UI_DrawZoneText( int map ) {
	float             xscale;
	float             yscale;
	vec4_t            color;
	int               zone;
	int               i;
	UIReggedMaterial *mat;
	float             x;
	float             y;

	xscale = UI_GetWidthScale();
	yscale = UI_GetHeightScale();

	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 0.5f;

	if ( map == -1 ) {
		return;
	}

	zone = mapInfo[map].zone - 1;
	if ( ( zone < 0 ) || ( zone >= zoneTextNum ) ) {
		Com_DPrintf( "UI_DrawZoneText( %i ) Zone out of range.\n", zone );
		return;
	}

	for ( i = 0; i <= zone; i++ ) {
		mat = uWinMan.RegisterShader( zoneText[i].shader );
		x = zoneText[i].x;
		y = zoneText[i].y;
		if ( i == zone ) {
			color[3] = 1;
		}

		re.SetColor( color );
		if ( mat ) {
			re.DrawStretchPic( xscale * x, yscale * y, xscale * 128.0, yscale * 128.0, 0, 0, 1, 1, mat->hMat );
		}
	}
}

void UI_DrawHiddenMaps( int map ) {
	float             xscale;
	float             yscale;
	int               i;
	float             x;
	float             y;
	float             w;
	float             h;
	UIReggedMaterial *mat;

	xscale = UI_GetWidthScale();
	yscale = UI_GetHeightScale();

	re.SetColor( colorWhite );
	for ( i = 0; i < hiddenMapNum; i++ ) {
		if ( hiddenMaps[i].zone > mapInfo[map].zone ) {
			x = hiddenMaps[i].x;
			y = hiddenMaps[i].y;
			w = hiddenMaps[i].w;
			h = hiddenMaps[i].h;
			mat = uWinMan.RegisterShader( hiddenMaps[i].shader );
			if ( mat ) {
				re.DrawStretchPic( xscale * x, yscale * y, xscale * w, yscale * h, 0, 0, 1, 1, mat->hMat );
			}
		}
	}
}

void UI_DrawLoadingIndicator( int map, float x, float y, float w, float h ) {
	float             xscale = UI_GetWidthScale();
	float             yscale = UI_GetHeightScale();
	float             stagex[9] = { 426, 444, 462, 479, 496, 514, 532, 550, 567 };
	static UIFont     f( "asrafel" );
	UIReggedMaterial *mat;
	int               numstages;
	int               i;
	const char       *longname;

	mat = uWinMan.RegisterShader( "ui/worldmap/indicator" );
	if ( mat ) {
		re.DrawStretchPic( xscale * x, yscale * y, xscale * w, yscale * h, 0, 0, 1, 1, mat->hMat );
	}

	mat = uWinMan.RegisterShader( "ui/worldmap/indicator_glow" );
	if ( mat ) {
		numstages = loadingStage;
		if ( numstages >= 9 ) {
			numstages = 9;
		}

		for ( i = 0; i < numstages; i++ ) {
			re.DrawStretchPic( xscale * stagex[i], yscale * 418.0, xscale * 16.0, yscale * 16.0, 0, 0, 1, 1, mat->hMat );
		}
	}

	if ( map != -1 ) {
		longname = UI_GetMapLongName( mapInfo[map].mapname.c_str() );
		if ( longname ) {
			f.setColor( UColor( 0.1f, 0.04f, 0.04f, 1 ) );
			f.Print( 400, 440, longname, -1, 0, 1, 0, mapInfo[map].scale, mapInfo[map].scale );
		}
	}
}

void UI_DrawMessageBox( void ) {
	float             xscale;
	float             yscale;
	float             x;
	float             y;
	float             w;
	float             h;
	UIReggedMaterial *mat;
	int               len;
	int               i;
	int               linestart;
	int               lastspace;
	char              c;

	if ( msgBoxTimeout > 0 ) {
		int t;

		t = Sys_Milliseconds() - msgBoxTime;
		if ( ( t > 0 ) && ( t < 100000 ) ) {
			msgBoxTimeout -= t;
		}

		msgBoxTime = Sys_Milliseconds();
	}

	if ( ( !msgBoxIsNotification || ( msgBoxTimeout <= 0 ) ) && !msgBoxActive ) {
		return;
	}

	xscale = UI_GetWidthScale();
	yscale = UI_GetHeightScale();
	x = 80;
	y = 120;
	w = 480;
	h = 240;
	if ( msgBoxIsNotification ) {
		x = 200;
		y = 210;
		w = 240;
		h = 60;
	}

	re.SetFull2DWindow( qfalse );
	re.Scissor( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight );

	mat = uWinMan.RegisterShader( "notification_dialog.tga" );
	re.SetColor( colorWhite );
	re.DrawStretchPic( xscale * x, yscale * y, xscale * w, yscale * h, 0, 0, 1, 1, mat->hMat );

	if ( msgBoxQuickSaveIcon ) {
		UIRect2D  q;
		qhandle_t shader;

		q.pos.x = x + 20.0;
		q.pos.y = y + h - 20.0;
		q.size.width = w - 40.0;
		mat = uWinMan.RegisterShader( "ui/quicksavecam/quicksavecam" );
		shader = mat->hMat;
		re.SetColor( colorWhite );
		re.DrawStretchPic( ( q.size.width + q.pos.x - re.GetShaderWidth( shader ) ) * xscale, ( q.pos.y - re.GetShaderHeight( shader ) ) * yscale,
			re.GetShaderWidth( shader ) * xscale, re.GetShaderHeight( shader ) * yscale, 0, 0, 1, 1, mat->hMat );
	}

	if ( !msgBoxFont ) {
		msgBoxFont = new UIFont( "asrafel" );
		msgBoxFont->setNonScaled( false );
	}

	UIRect2D textrect( x + 30.0, y + 20.0, w - 40.0, h - 40.0 );

	len = strlen( msgBoxText );
	linestart = 0;
	lastspace = 0;
	for ( i = 0; i < len; i++ ) {
		if ( ( msgBoxText[i] == ' ' ) || ( msgBoxText[i] == '\n' ) ) {
			if ( ( msgBoxFont->getWidth( &msgBoxText[linestart], i - linestart + 1 ) >= textrect.size.width - 40.0 ) || ( msgBoxText[i] == '\n' ) ) {
				c = msgBoxText[lastspace];
				msgBoxText[lastspace] = 0;
				msgBoxFont->PrintJustified( textrect, msgBoxIsNotification ? JUSTIFY_CENTER : JUSTIFY_LEFT, JUSTIFY_TOP, &msgBoxText[linestart], 0, 0, 0, 1, 1 );
				msgBoxText[lastspace] = c;
				textrect.pos.y += 20.0;
				linestart = lastspace;
			}

			lastspace = i + 1;
			if ( msgBoxText[i] == '\n' ) {
				linestart = lastspace;
			}
		}
	}

	if ( ( msgBoxFont->getWidth( &msgBoxText[linestart], len - linestart + 1 ) >= textrect.size.width - 40.0 ) || ( msgBoxText[len] == '\n' ) ) {
		c = msgBoxText[lastspace];
		msgBoxText[lastspace] = 0;
		msgBoxFont->PrintJustified( textrect, msgBoxIsNotification ? JUSTIFY_CENTER : JUSTIFY_LEFT, JUSTIFY_TOP, &msgBoxText[linestart], 0, 0, 0, 1, 1 );
		msgBoxText[lastspace] = c;
		textrect.pos.y += 20.0;
		linestart = lastspace;
	}

	lastspace = len + 1;
	c = msgBoxText[len];
	if ( c == '\n' ) {
		linestart = lastspace;
	}

	if ( linestart != len ) {
		msgBoxText[len] = 0;
		msgBoxFont->PrintJustified( textrect, msgBoxIsNotification ? JUSTIFY_CENTER : JUSTIFY_LEFT, JUSTIFY_TOP, &msgBoxText[linestart], 0, 0, 0, 1, 1 );
		msgBoxText[len] = c;
	}

	h -= 10.0;
	if ( msgBoxAccept ) {
		UIRect2D accept( x + 30.0, y + h - ( 15.0 + h / 5.0 ), w * 0.5 - 60.0, h / 5.0 );

		mat = uWinMan.RegisterShader( "notification_dialog.tga" );
		re.SetColor( colorWhite );
		re.DrawStretchPic( xscale * accept.pos.x, yscale * accept.pos.y, xscale * accept.size.width, yscale * accept.size.height, 0, 0, 1, 1, mat->hMat );
		accept.pos.x += 16.0;
		accept.pos.y += 10.0;
		mat = uWinMan.RegisterShader( "a_button_xbox" );
		re.SetColor( colorWhite );
		re.DrawStretchPic( xscale * accept.pos.x, yscale * ( accept.pos.y - 5.0 ), xscale * 32.0, yscale * 32.0, 0, 0, 1, 1, mat->hMat );
		accept.pos.x += xscale * 32.0;
		msgBoxFont->PrintJustified( accept, JUSTIFY_LEFT, JUSTIFY_TOP, msgBoxAccept, 0, 0, 0, 1, 1 );
	}

	if ( msgBoxDecline ) {
		UIRect2D decline( x + 30.0 + w * 0.5, y + h - ( 15.0 + h / 5.0 ), w * 0.5 - 60.0, h / 5.0 );

		mat = uWinMan.RegisterShader( "notification_dialog.tga" );
		re.SetColor( colorWhite );
		re.DrawStretchPic( xscale * decline.pos.x, yscale * decline.pos.y, xscale * decline.size.width, yscale * decline.size.height, 0, 0, 1, 1, mat->hMat );
		decline.pos.x += 16.0;
		decline.pos.y += 10.0;
		mat = uWinMan.RegisterShader( "b_button_xbox" );
		re.SetColor( colorWhite );
		re.DrawStretchPic( xscale * decline.pos.x, yscale * ( decline.pos.y - 5.0 ), xscale * 32.0, yscale * 32.0, 0, 0, 1, 1, mat->hMat );
		decline.pos.x += xscale * 32.0;
		msgBoxFont->PrintJustified( decline, JUSTIFY_LEFT, JUSTIFY_TOP, msgBoxDecline, 0, 0, 0, 1, 1 );
	}
}

void UI_DrawTitleBackground( void ) {
	float             scale;
	float             w;
	float             h;
	UIReggedMaterial *mat;

	if ( !menuManager.FindMenu( "title" ) || !menuManager.FindMenu( "title" )->isVisible() ) {
		return;
	}

	scale = UI_GetHeightScale();
	if ( cls.glconfig.vidWidth > scale * 853.33331f ) {
		scale = cls.glconfig.vidWidth / 853.33331f;
	}

	mat = uWinMan.RegisterShader( "title_bg.tga" );
	if ( !mat ) {
		return;
	}

	w = scale * 853.33331f;
	h = scale * 480.0;
	re.SetColor( colorWhite );
	re.SetFull2DWindow( qtrue );
	re.DrawStretchPic( ( cls.glconfig.vidWidth - w ) * 0.5, ( cls.glconfig.vidHeight - h ) * 0.5, w, h, 0, 0, 1, 1, mat->hMat );
	re.SetFull2DWindow( qfalse );
}

extern "C" char sv_worldmapName[];

static int alicehudCycle;

void UI_Update( void ) {
	Menu *currentMenu;
	int   map;

	re.SetRenderTime( cls.realtime );
	CL_FillUIDef();
	if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) {
		UI_CloseInventory();
	}

	uWinMan.ServiceEvents();
	if ( ui_console->modified ) {
		ui_console->modified = qfalse;
		UI_ToggleConsole_f();
	}

	if ( cls.takingScreenshot && ( cls.state == CA_ACTIVE ) ) {
		view3d->setShow( true );
		view3d->Display( uWinMan.getFrame(), 1 );
		return;
	}

	if ( fakk_console ) {
		if ( !ui_minicon->integer ) {
			if ( mini_console ) {
				mini_console->setRealShow( false );
			}
		} else if ( mini_console ) {
			mini_console->setRealShow( !fakk_console->getShow() );
		}
	}

	currentMenu = menuManager.CurrentMenu();
	if ( !UI_BindActive() && menuManager.SetController( ui_controllerMenus != qfalse ) ) {
		currentMenu = menuManager.CurrentMenu();
		if ( currentMenu && ( currentMenu->m_name == "controls" ) && ( active_group != "group_main" ) ) {
			if ( active_group == "group_control_pc" ) {
				active_group = "group_control";
			}

			Cbuf_AddText( va( "widgetcommand TitleBar activategroup %s\n", active_group.c_str() ) );
		}
	}

	if ( server_loading ) {
		view3d->setShow( false );
		UI_ClearBackground();
		UI_DrawStaticScreen( "ui/worldmap/worldmap" );
		map = UI_GetMapIndex( sv_worldmapName );
		UI_DrawZoneText( map );
		UI_DrawHiddenMaps( map );
		UI_DrawLoadingIndicator( map, 370, 401, 256, 64 );
		UI_DrawPillarboxes();
		return;
	}

	if ( currentMenu && currentMenu->getFullscreen() ) {
		intro_stage.stage = -1;
		if ( !ui_paused ) {
			if ( !paused->integer ) {
				Com_Pause_f();
				ui_paused = 1;
			} else {
				ui_paused = 2;
			}
		}

		view3d->setShow( false );
		S_Respatialize( 0, vec3_origin, axisDefault );
	} else if ( cls.state < CA_ACTIVE ) {
		view3d->setShow( false );
		UI_ClearBackground();
		UI_DrawIntro();
	} else if ( cls.state == CA_ACTIVE ) {
		intro_stage.stage = -1;
		if ( ui_paused ) {
			if ( ( ui_paused == 1 ) && paused->integer ) {
				Com_Pause_f();
			}

			ui_paused = 0;
		}

		view3d->setShow( true );
	} else if ( cls.state == CA_CINEMATIC ) {
		if ( ui_paused ) {
			if ( ( ui_paused == 1 ) && paused->integer ) {
				Com_Pause_f();
			}

			ui_paused = 0;
		}

		view3d->setShow( true );
	} else {
		UI_ClearBackground();
		view3d->setShow( false );
	}

	if ( !( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) && ui_hud->integer && ( cls.state == CA_ACTIVE ) && !view3d->LetterboxActive() && !UI_IsServerLoading() &&
		!( currentMenu && currentMenu->getFullscreen() ) ) {
		if ( alicehudCycle < 550 ) {
			alicehudCycle += cls.frametime;
			alicehud->setShow( false );
		} else {
			alicehud->setShow( true );
		}
	} else {
		alicehudCycle = 0;
		alicehud->setShow( false );
	}

#ifdef ALICE_VITA
	uWinMan.showCursor( ui_vitaCursor && ( !menuManager.FindMenu( "title" ) || !menuManager.FindMenu( "title" )->isVisible() ) );
#else
	uWinMan.showCursor( !menuManager.isController() && ( !menuManager.FindMenu( "title" ) || !menuManager.FindMenu( "title" )->isVisible() ) );
#endif
	UI_DrawTitleBackground();
	uWinMan.UpdateViews();
	UI_DrawMessageBox();
}

void UI_PushMenu( const char *name ) {
	Menu *currentMenu;

	currentMenu = menuManager.CurrentMenu();
	if ( !currentMenu || ( currentMenu->m_name != str( name ) ) ) {
#ifdef ALICE_VITA
		if ( !Q_stricmp( name, "levelselect" ) ) LevelOpen();
#endif
		menuManager.PushMenu( name );
	}

	UI_FocusMenuIfExists();
}

void UI_ForceMenu( const char *name ) {
	Menu *currentMenu;

	currentMenu = menuManager.CurrentMenu();
	if ( !currentMenu || ( currentMenu->m_name != str( name ) ) ) {
		menuManager.ForceMenu( name );
	}

	UI_FocusMenuIfExists();
}

void UI_ShowMenu( const char *name ) {
	menuManager.ShowMenu( name );
	UI_FocusMenuIfExists();
}

void UI_PushMenu_f( void ) {
	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "Usage: pushmenu <menuname>\n" );
		return;
	}

	UI_PushMenu( Cmd_Argv( 1 ) );
}

void UI_ForceMenu_f( void ) {
	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "Usage: forcemenu <menuname>\n" );
		return;
	}

	UI_ForceMenu( Cmd_Argv( 1 ) );
}

void UI_ShowMenu_f( void ) {
	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "Usage: showmenu <menuname>\n" );
		return;
	}

	UI_ShowMenu( Cmd_Argv( 1 ) );
}

void UI_RestoreMenuCvars( qboolean restore_cvars ) {
	if ( restore_cvars ) {
		str command( "ui_restorecvars " );

		command += active_group;
		command += "; widgetcommand TitleBar activategroup group_main \n";
		uii.Cbuf_AddText( command.c_str() );
	}
}

void UI_MenuEscape( const char *name ) {
#ifdef ALICE_VITA
	if ( LevelMenuActive() ) {
		LevelBack();
		return;
	}
#endif
	if ( UI_TitleMenuActive() ) {
		UI_PushMenu( name );
		return;
	}

	if ( uWinMan.BindActive() ) {
		UI_KeyEvent( K_ESCAPE, 0 );
		return;
	}

	if ( server_loading ) {
		return;
	}

	if ( ( menuManager.CurrentMenu() == menuManager.FindMenu( s_mainmenuname ) ) && ( cls.state == CA_DISCONNECTED ) ) {
		return;
	}

	if ( server_loading && ( ( cls.state == CA_LOADING ) || ( cls.state == CA_PRIMED ) ) ) {
		return;
	}

	if ( ( cls.state == CA_ACTIVE ) && ( menuManager.CurrentMenu() == menuManager.FindMenu( s_mainmenuname ) ) && !UI_IsPlayerAlive() ) {
		return;
	}

	if ( UI_CloseInventory() ) {
		return;
	}

	if ( menuManager.CurrentMenu() ) {
		if ( menuManager.CurrentMenu()->m_name == "controls" ) {
			if ( active_group == "group_main" ) {
				menuManager.PopMenu( qtrue );
			} else {
				UI_RestoreMenuCvars( qtrue );
			}
		} else {
			menuManager.PopMenu( qtrue );
		}
	} else {
		UI_PushMenu( name );
	}

	UI_FocusMenuIfExists();
}

void UI_MapList_f( void ) {
	str             mappath( "maps" );
	const char     *dir;
	MapRunnerClass *picker;

	if ( Cmd_Argc() == 2 ) {
		dir = Cmd_Argv( 1 );
		if ( strcmp( dir, "." ) ) {
			mappath += "/";
			mappath += dir;
		}
	}

	picker = new MapRunnerClass;
	picker->Setup( "maps", mappath.c_str(), ".bsp" );
}

void UI_ViewSpawnList_f( void ) {
	str               modelpath( "models" );
	ViewSpawnerClass *picker;

	picker = new ViewSpawnerClass;
	picker->Setup( "models", modelpath.c_str(), ".tik" );
}

void UI_EditScript_f( void ) {
	str         mapname;
	const char *s;
	char       *info;

	if ( cls.state != CA_ACTIVE ) {
		Com_Printf( "You need to load a map to edit its script\n" );
		return;
	}

	info = cl.gameState.stringData + cl.gameState.stringOffsets[CS_SERVERINFO];
	s = Info_ValueForKey( info, "mapname" );
	mapname = s;
	if ( strchr( s, '$' ) ) {
		mapname[strchr( s, '$' ) - s] = 0;
	}

	if ( mapname == "" ) {
		Com_Printf( "No map loaded?\n" );
		return;
	}

	mapname = "maps/" + mapname + ".scr";
	if ( !UI_LoadNotepadFile( mapname.c_str() ) ) {
		Com_Printf( "Couldn't load/find script file for %s \n", mapname.c_str() );
	}
}

void UI_EditShader_f( void ) {
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: Editshader <file>\n" );
		return;
	}

	if ( !UI_LoadNotepadFile( ( str( "scripts/" ) + Cmd_Argv( 1 ) + ".shader" ).c_str() ) ) {
		Com_Printf( "Couldn't open shader named %s\n", Cmd_Argv( 1 ) );
	}
}

void UI_CreateDialog( const char *title, const char *cvarname, const char *command, int width, int height, const char *labelshader, const char *okshader, const char *cancelshader ) {
	UIDialog *dlg;

	dlg = new UIDialog;
	dlg->Create( NULL, UIRect2D( ( cls.glconfig.vidWidth - width ) >> 1, ( cls.glconfig.vidHeight - height ) >> 1, width, height ), title, UBlue, UWhite );
	dlg->LinkCvar( cvarname );
	dlg->SetOKCommand( command );
	if ( labelshader && strlen( labelshader ) ) {
		dlg->SetLabelMaterial( uWinMan.RegisterShader( labelshader ) );
	}

	if ( okshader && strlen( okshader ) ) {
		dlg->SetOkMaterial( uWinMan.RegisterShader( okshader ) );
	}

	if ( cancelshader && strlen( cancelshader ) ) {
		dlg->SetCancelMaterial( uWinMan.RegisterShader( cancelshader ) );
	}

	uWinMan.ActivateControl( dlg );
}

void UI_ResolutionChange( void ) {
	CL_FillUIImports();
	CL_FillUIDef();
	if ( uii.ResolutionChanged ) {
		if ( fakk_console ) {
			fakk_console->setFrame( getDefaultConsoleRectangle() );
		}

		uii.ResolutionChanged();
		menuManager.RealignMenus();
		if ( view3d ) {
			view3d->setFrame( UIRect2D( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight ) );
		}
	}
}

class TestListItem : public UIListCtrlItem {
public:
	str m_strings[3];

	TestListItem( str string1, str string2, str string3 );
	virtual int  getListItemType( int index );
	virtual str  getListItemString( int index );
	virtual int  getListItemValue( int index );
	virtual void DrawListItem( int index, const UIRect2D &drawRect, bool selected );
};

TestListItem::TestListItem( str string1, str string2, str string3 ) {
	m_strings[0] = string1;
	m_strings[1] = string2;
	m_strings[2] = string3;
}

str TestListItem::getListItemString( int index ) {
	return m_strings[index];
}

void UI_TestListCtrl_f( void ) {
	UIFloatingWindow *wnd;
	UIListCtrl       *listctrl;
	UIWidget         *parent;
	int               i;

	wnd = new UIFloatingWindow;
	wnd->Create( NULL, UIRect2D( 20, 20, 400, 300 ), "Test list control", UBlue, UWhite );
	listctrl = new UIListCtrl;
	parent = wnd->getChildSpace();
	listctrl->InitFrame( parent, parent->getClientFrame(), BORDER_NONE, "courier-14" );
	listctrl->setBackgroundColor( UWhite, true );
	listctrl->AddColumn( "Name", 0, 100, false, false );
	listctrl->AddColumn( "Ping", 1, 64, false, false );
	listctrl->AddColumn( "IP", 2, 64, false, false );

	for ( i = 0; i < 100; i++ ) {
		listctrl->AddItem( new TestListItem( "Item 1", "123", "1" ) );
		listctrl->AddItem( new TestListItem( "Item 2", "60", "2" ) );
		listctrl->AddItem( new TestListItem( "Item 3", "-5", "3" ) );
	}
}

void UI_SetInvertPitch( qboolean invert ) {
	Menu     *menu;
	UIWidget *widget;
	int       i;

	if ( !invert ) {
		m_invert_pitch->integer = 0;
		if ( m_pitch->value < 0 ) {
			m_pitch->value *= -1.0;
		}
	} else {
		m_invert_pitch->integer = 1;
		if ( m_pitch->value > 0 ) {
			m_pitch->value *= -1.0;
		}
	}

	menu = menuManager.FindMenu( "controls" );
	for ( i = 0; i < menu->m_widgets.NumObjects(); i++ ) {
		widget = menu->m_widgets.ObjectAt( i + 1 );
		if ( widget->getLinkCvarName() && !strcmp( widget->getLinkCvarName(), "m_invert_pitch" ) ) {
			widget->UpdateData();
			return;
		}
	}
}

cvar_t *ui_introvideos;
cvar_t *ui_skiptitle;

void UI_DoIntro_f( void ) {
	int wait;

	if ( intro_stage.stage > 0 && cls.realtime < intro_stage.nexttime ) {
		Cbuf_AddText( "wait; _intro\n" );
		return;
	}

	wait = 0;
	switch ( intro_stage.stage ) {
	case 0:
		wait = 5000;
		break;

	case 1:
		intro_stage.endalpha = 1;
		intro_stage.startalpha = 0;
		wait = 1000;
		intro_stage.fadetime = 1000;
		intro_stage.fadestart = cls.realtime;
		intro_stage.material = ui_static_materials[21];
		break;

	case 2:
		wait = 5000;
		intro_stage.endalpha = 1;
		intro_stage.startalpha = 1;
		intro_stage.fadetime = 0;
		intro_stage.fadestart = 0;
		intro_stage.material = ui_static_materials[21];
		break;

	case 3:
		intro_stage.endalpha = 0;
		intro_stage.startalpha = 1;
		wait = 1000;
		intro_stage.fadetime = 1000;
		intro_stage.fadestart = cls.realtime;
		intro_stage.material = ui_static_materials[21];
		break;

	case 4:
		if ( ui_introvideos->integer ) {
			Cvar_Set( "nextmap", "" );
			CL_PlayCinematic( "ealogo.roq", "25" );
			if ( cls.state == CA_CINEMATIC ) {
				return;
			}
		}
		break;

	case 5:
		if ( ui_introvideos->integer ) {
			Cvar_Set( "nextmap", "" );
			CL_PlayCinematic( "roguelogo.roq", "26" );
			if ( cls.state == CA_CINEMATIC ) {
				return;
			}
		}
		break;

	case 6:
	case 100:
		if ( ui_skiptitle->integer || cls.glconfig.vidWidth > cls.glconfig.vidHeight * 2 || cls.glconfig.vidWidth < cls.glconfig.vidHeight || !menuManager.FindMenu( "title" ) ) {
			UI_PushMenu( s_mainmenuname );
		} else {
			UI_PushMenu( "title" );
		}

	case -1:
		MUSIC_NewSoundtrack( "sound/music/intro" );
		intro_stage.endalpha = 0;
		intro_stage.startalpha = 0;
		intro_stage.fadetime = 0;
		intro_stage.fadestart = 0;
		intro_stage.material = NULL;
		intro_stage.stage = 0;
		return;
	}

	intro_stage.stage++;
	intro_stage.nexttime = cls.realtime + wait;
	Cbuf_AddText( "_intro\n" );
}

void UI_StartIntro_f( void ) {
	intro_stage.stage = 0;
	IN_MouseOff();
	UI_DoIntro_f();
}

void UI_SaveWeapons_f( void ) {
	const char *command;
	char        text[1024];

	if ( !Cmd_Argc() ) {
		Com_Printf( "Usage: saveweaps <groupnum>\n" );
	}

	command = CL_GetCurrentWeaponsStringCommand();
	if ( command && strlen( command ) ) {
		str alias;

		alias = "weapgroup";
		alias += Cmd_Argv( 1 );
		Cmd_Alias( alias.c_str(), command );
	}

	Com_sprintf( text, sizeof( text ), "centerprint \"Saved Weapon Group %d\"\n", atoi( Cmd_Argv( 1 ) ) );
	Cmd_ExecuteString( text );
}

static str *s_intermediateconsole;

void CL_ShutdownUI( void ) {
	if ( !cls.uiStarted ) {
		return;
	}

	if ( s_intermediateconsole ) {
		delete s_intermediateconsole;
		s_intermediateconsole = NULL;
	}

	Cmd_RemoveCommand( "pushmenu" );
#ifdef ALICE_VITA
	Cmd_RemoveCommand( "vita_levelselect" );
#endif
	Cmd_RemoveCommand( "forcemenu" );
	Cmd_RemoveCommand( "popmenu" );
	Cmd_RemoveCommand( "showmenu" );
	Cmd_RemoveCommand( "widgetcommand" );
	Cmd_RemoveCommand( "listmenus" );
	Cmd_RemoveCommand( "togglemenu" );
	Cmd_RemoveCommand( "loadmenu" );
	Cmd_RemoveCommand( "maplist" );
	Cmd_RemoveCommand( "viewspawnlist" );
	Cmd_RemoveCommand( "soundpicker" );
	Cmd_RemoveCommand( "notepad" );
	Cmd_RemoveCommand( "editscript" );
	Cmd_RemoveCommand( "editshader" );
	Cmd_RemoveCommand( "inventory" );
	Cmd_RemoveCommand( "warpinv" );
	Cmd_RemoveCommand( "nextinv" );
	Cmd_RemoveCommand( "previnv" );
	Cmd_RemoveCommand( "inv_restart" );
	Cmd_RemoveCommand( "ui_showmouse" );
	Cmd_RemoveCommand( "ui_hidemouse" );
	Cmd_RemoveCommand( "ui_saveconsolepos" );
	Cmd_RemoveCommand( "ui_loadconsolepos" );
	Cmd_RemoveCommand( "ui_testlist" );
	Cmd_RemoveCommand( "clear" );
	Cmd_RemoveCommand( "ui_hud" );
	Cmd_RemoveCommand( "ui_resetcvars" );
	Cmd_RemoveCommand( "ui_restorecvars" );
	Cmd_RemoveCommand( "ui_setcvars" );
	Cmd_RemoveCommand( "ui_checkrestart" );
	Cmd_RemoveCommand( "dointro" );
	Cmd_RemoveCommand( "_intro" );
	Cmd_RemoveCommand( "centerprint" );
	Cmd_RemoveCommand( "locationprint" );
	Cmd_RemoveCommand( "saveweaps" );

	if ( view3d ) {
		delete view3d;
		view3d = NULL;
	}

	if ( fakk_console ) {
		delete fakk_console;
		fakk_console = NULL;
	}

	if ( mini_console ) {
		delete mini_console;
		mini_console = NULL;
	}

	client_inv.Clear();
	uii.Shutdown();
	menuManager.DeleteAllMenus();
	cls.uiStarted = qfalse;
}

void UI_PrintConsole( const char *text ) {
	if ( *text == 7 ) {
		text++;
		if ( mini_console ) {
			mini_console->Print( text );
			return;
		}
	}

	if ( !fakk_console ) {
		if ( cls.uiStarted ) {
			return;
		}

		if ( !s_intermediateconsole ) {
			s_intermediateconsole = new str;
		}

		s_intermediateconsole->append( text );
		return;
	}

	if ( s_intermediateconsole ) {
		fakk_console->AddText( s_intermediateconsole->c_str() );
		delete s_intermediateconsole;
		s_intermediateconsole = NULL;
	}

	fakk_console->AddText( text );
	if ( mini_console ) {
		mini_console->Print( text );
	}
}

void UI_ToggleMenu( str name ) {
	Menu *currentMenu;

	currentMenu = menuManager.CurrentMenu();
	if ( currentMenu ) {
		if ( currentMenu->m_name == name ) {
			UI_ForceMenuOff( (qboolean)menuManager.isLocked() );
		} else {
			UI_ForceMenuOff( qfalse );
			UI_PushMenu( name.c_str() );
		}
	} else {
		UI_PushMenu( name.c_str() );
	}

	UI_FocusMenuIfExists();
}

void UI_ToggleMenu_f( void ) {
	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "Usage: togglemenu <menuname>\n" );
		return;
	}

	UI_ToggleMenu( Cmd_Argv( 1 ) );
}

void UI_WidgetPrint( const char *name, const char *text ) {
	UIWidget *widget;

	for ( widget = uWinMan.getFirstChild(); widget; widget = uWinMan.getNextChild( widget ) ) {
		if ( !Q_stricmp( widget->getName(), name ) ) {
			widget->Print( text );
			return;
		}
	}

	Com_Printf( "WARNING: UI_WidgetPrint couldn't find widget named %s\n", name );
	UI_PrintConsole( text );
}

void UI_WidgetCommand_f( void ) {
	str    name;
	str    command;
	Event *event;
	int    i;

	if ( Cmd_Argc() < 3 ) {
		Com_Printf( "Usage: widgetcommand <name> <args1...argsN>\n" );
		return;
	}

	name = Cmd_Argv( 1 );
	event = new Event( Cmd_Argv( 2 ) );
	for ( i = 3; i < Cmd_Argc(); i++ ) {
		event->AddToken( Cmd_Argv( i ) );
	}

	menuManager.PassEventToWidget( name, event );
}

cvar_t          *ui_drawcoords;
class ClientUIItem {
public:
	int reserved[3];
	int index;

	int getItemIndex( void );
};

class ClientUIEntry {
public:
	int reserved[3];
	int id;

	int getEntryId( void );
};

int ClientUIEntry::getEntryId( void ) {
	return id;
}

int ClientUIItem::getItemIndex( void ) {
	return index;
}

cvar_t *ui_newvidmode;

void UI_FocusMenuIfExists( void ) {
	Menu *currentMenu;
	int   r_mode;

	currentMenu = menuManager.CurrentMenu();
	r_mode = Cvar_VariableValue( "r_mode" );

	if ( !currentMenu ) {
		UI_ActivateView3D();
		IN_MouseOff();
		Cvar_SetValue( "ui_newvidmode", -1 );
	} else {
		IN_MouseOn();
		if ( view3d->IsActive() ) {
			uWinMan.DeactivateCurrentControl();
		}

		currentMenu->ActivateMenu();
		if ( ui_newvidmode->integer == -1 ) {
			Cvar_Get( "ui_newvidmode", va( "%d", r_mode ), CVAR_RESETSTRING );
			Cvar_SetValue( "ui_newvidmode", r_mode );
		}
	}
}

void UI_CloseConsole( void ) {
	if ( fakk_console && fakk_console->getShow() ) {
		fakk_console->setShow( false );
	}

	UI_FocusMenuIfExists();
}

void UI_ToggleConsole( void ) {
	if ( fakk_console ) {
		if ( fakk_console->IsThisOrChildActive() ) {
			UI_CloseConsole();
		} else {
			UI_OpenConsole();
		}
	}
}

void UI_PopMenu( qboolean restore_cvars ) {
	if ( menuManager.CurrentMenu() ) {
		menuManager.PopMenu( restore_cvars );
	}

	UI_FocusMenuIfExists();
}

void UI_PopMenu_f( void ) {
	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "Usage: popmenu <restore_cvars - set to 1 if you want all cvars restored to their original values>" );
	}

	UI_PopMenu( (qboolean)atoi( Cmd_Argv( 1 ) ) );
}

void UI_ForceMenuOff( qboolean restore_cvars ) {
	menuManager.ClearMenus( restore_cvars );
	UI_FocusMenuIfExists();
}

void UI_LoadMenu( const char *name ) {
	char buffer[MAX_OSPATH];

	Com_sprintf( buffer, sizeof( buffer ), "ui/%s", name );
	COM_StripExtension( buffer, buffer );
	Q_strcat( buffer, sizeof( buffer ), ".urc" );
	new UILayout( buffer );
	uWinMan.CreateMenus();
	UI_FocusMenuIfExists();
}

void UI_LoadMenu_f( void ) {
	UI_LoadMenu( Cmd_Argv( 1 ) );
}

void UI_ServerLoading( void ) {
	intro_stage.stage = -1;
	server_loading = 1;
	UI_ClearState();
	view3d->ClearPrint();
}

int TestListItem::getListItemType( int index ) {
	return 0;
}

int TestListItem::getListItemValue( int index ) {
	return atol( m_strings[index].c_str() );
}

void TestListItem::DrawListItem( int index, const UIRect2D &drawRect, bool selected ) {
}

void ConsoleHider::HideConsole( Event *ev ) {
	UI_CloseConsole();
}

cvar_t          *ui_subtitles;
cvar_t          *ui_skipDepthClear;
cvar_t          *ui_crosshair;
cvar_t          *ui_jumpreticle;
cvar_t          *ui_letterbox;
AliceDialogText *alice_dialog_console;

static const char *controllerMenuFiles[] = {
	"controls2.urc",
	"credits2.urc",
	"loadsave2.urc",
	"main2.urc",
#ifdef ALICE_VITA
	"levelselect2.urc",
#endif
	"newgame2.urc",
	"quit2.urc",
	"title_console.urc",
	NULL
};

void CL_InitializeUI( void ) {
	char    **filelist;
	int       numfiles;
	int       i;
	int       j;
	int       k;
	int       maxfps;
	int       numfreq;
	char      filename[MAX_QPATH];
	Menu     *menu;
	UIWidget *widget;
	UILayout *layout;

	ui_drawcoords = Cvar_Get( "ui_drawcoords", "0", 0 );
	ui_minicon = Cvar_Get( "ui_minicon", "0", CVAR_ARCHIVE );
	ui_consoleposition = Cvar_Get( "ui_consoleposition", "", CVAR_ARCHIVE );
	ui_inventoryfile = Cvar_Get( "ui_inventoryfile", "global/inventory.scr", 0 );
	ui_console = Cvar_Get( "ui_console", "0", CVAR_ARCHIVE );
	ui_newvidmode = Cvar_Get( "ui_newvidmode", "-1", 0 );
	ui_hud = Cvar_Get( "ui_hud", "1", CVAR_ARCHIVE );
	ui_subtitles = Cvar_Get( "ui_subtitles", "1", CVAR_ARCHIVE );
	ui_skipDepthClear = Cvar_Get( "ui_skipDepthClear", "1", 0 );
	ui_crosshair = Cvar_Get( "ui_crosshair", "1", CVAR_ARCHIVE );
	ui_jumpreticle = Cvar_Get( "ui_jumpreticle", "1", CVAR_ARCHIVE );
	ui_letterbox = Cvar_Get( "ui_letterbox", "1", CVAR_ARCHIVE );
	ui_introvideos = Cvar_Get( "ui_introvideos", "0", CVAR_ARCHIVE );
	ui_skiptitle = Cvar_Get( "ui_skiptitle", "0", CVAR_ARCHIVE );
	Cvar_Get( "dlg_badsave", "This save game is invalid", 0 );
	Cvar_Get( "ui_consolehud", "0", CVAR_ARCHIVE );
	Cvar_Get( "ui_scalecursor", "1", CVAR_ARCHIVE );

	CL_FillUIDef();
	CL_FillUIImports();
	UI_InitExports();
	uii.Init();
	UI_LoadInventory_f();

	Cmd_AddCommand( "pushmenu", UI_PushMenu_f );
#ifdef ALICE_VITA
	Cmd_AddCommand( "vita_levelselect", LevelLaunch_f );
#endif
	Cmd_AddCommand( "forcemenu", UI_ForceMenu_f );
	Cmd_AddCommand( "popmenu", UI_PopMenu_f );
	Cmd_AddCommand( "showmenu", UI_ShowMenu_f );
	Cmd_AddCommand( "widgetcommand", UI_WidgetCommand_f );
	Cmd_AddCommand( "listmenus", UI_ListMenus_f );
	Cmd_AddCommand( "togglemenu", UI_ToggleMenu_f );
	Cmd_AddCommand( "loadmenu", UI_LoadMenu_f );
	Cmd_AddCommand( "maplist", UI_MapList_f );
	Cmd_AddCommand( "viewspawnlist", UI_ViewSpawnList_f );
	Cmd_AddCommand( "soundpicker", UI_SoundPicker_f );
	Cmd_AddCommand( "notepad", UI_Notepad_f );
	Cmd_AddCommand( "editscript", UI_EditScript_f );
	Cmd_AddCommand( "editshader", UI_EditShader_f );
	Cmd_AddCommand( "inventory", UI_DoInventory_f );
	Cmd_AddCommand( "warpinv", UI_WarpInventory );
	Cmd_AddCommand( "nextinv", UI_NextInventory );
	Cmd_AddCommand( "previnv", UI_PrevInventory );
	Cmd_AddCommand( "inv_restart", UI_LoadInventory_f );
	Cmd_AddCommand( "ui_showmouse", UI_ShowMouse_f );
	Cmd_AddCommand( "ui_hidemouse", UI_HideMouse_f );
	Cmd_AddCommand( "ui_saveconsolepos", SaveConsoleRectangle );
	Cmd_AddCommand( "ui_loadconsolepos", LoadConsoleRectangle );
	Cmd_AddCommand( "ui_testlist", UI_TestListCtrl_f );
	Cmd_AddCommand( "clear", UI_ClearConsole_f );
	Cmd_AddCommand( "ui_resetcvars", UI_ResetCvars );
	Cmd_AddCommand( "ui_restorecvars", UI_RestoreCvars );
	Cmd_AddCommand( "ui_setcvars", UI_SetCvars );
	Cmd_AddCommand( "ui_checkrestart", UI_CheckRestart );
	Cmd_AddCommand( "dointro", UI_StartIntro_f );
	Cmd_AddCommand( "_intro", UI_DoIntro_f );
	Cmd_AddCommand( "centerprint", UI_CenterPrint_f );
	Cmd_AddCommand( "locationprint", UI_LocationPrint_f );
	Cmd_AddCommand( "saveweaps", UI_SaveWeapons_f );
	Cmd_AddCommand( "toggleconsole", UI_ToggleConsole_f );

	view3d = new View3D;
	view3d->setAlwaysOnBottom( true );
	view3d->InitFrame( NULL, 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight, -1, "courier-14" );

	memset( &intro_stage, 0, sizeof( intro_stage ) );
	intro_stage.stage = 0;
	memset( ui_static_materials, 0, sizeof( ui_static_materials ) );

	{
		const char *legalPath = "INT/legalplate.tga";
		switch ( g_eLanguage ) {
		case LANGUAGE_GERMAN:  legalPath = "DEU/legalplate.tga"; break;
		case LANGUAGE_FRENCH:  legalPath = "FRA/legalplate.tga"; break;
		case LANGUAGE_SPANISH: legalPath = "ESN/legalplate.tga"; break;
		default: break;
		}
#ifdef ALICE_VITA
		if ( FS_ReadFile( legalPath, NULL ) <= 0 ) {
			legalPath = "INT/legalplate.tga";
		}
#endif
		ui_static_materials[21] = uWinMan.RegisterShader( legalPath );
	}

	UI_LoadMapList( "ui/maplist.scr" );

	{
		const char *keybindPath = "ui/keybind.scr";
		switch ( g_eLanguage ) {
		case LANGUAGE_GERMAN:  keybindPath = "keybind_pc_deu.scr"; break;
		case LANGUAGE_FRENCH:  keybindPath = "keybind_pc_fra.scr"; break;
		case LANGUAGE_SPANISH: keybindPath = "keybind_pc_esn.scr"; break;
		default: break;
		}
#ifdef ALICE_VITA
		if ( FS_ReadFile( keybindPath, NULL ) <= 0 ) {
			keybindPath = "ui/keybind.scr";
		}
#endif
		UI_LoadTransTable( keybindPath );
	}

	if ( ui_console->integer || developer->integer > 0 ) {
		fakk_console = new UIFloatingConsole;
		fakk_console->Create( NULL, getDefaultConsoleRectangle(), "Alice Console", URed, UWhite );
		fakk_console->setConsoleHandler( ConsoleCommandHandler );
		fakk_console->setConsoleBackground( UColor( 0, 0, 0, 1 ), 0.6f );
		fakk_console->setConsoleColor( UWhite );
		fakk_console->setShow( false );
		fakk_console->setNoRescale( true );
		fakk_console->Connect( &s_consolehider, UIFloatingWindow::W_ClosePressed, UIFloatingWindow::W_ClosePressed );
		fakk_console->Connect( &s_consolehider, W_Destroyed, W_Destroyed );

		mini_console = new FakkMiniconsole;
		mini_console->Create( UISize2D( 500, 100 ), UWhite, UColor( 0, 0.5f, 1, 1 ), 0.2f );
		mini_console->setAlwaysOnBottom( true );
		mini_console->setNoRescale( true );
		mini_console->setBorderStyle( BORDER_NONE );
	}

	alice_dialog_console = new AliceDialogText;
	alice_dialog_console->Create( UISize2D( 384, 64 ), UColor( 0.1242f, 0.0984f, 0.0164f, 1 ), UColor( 0, 0, 0, 0 ), 1 );
	alice_dialog_console->setShow( false );

	alicehud = new AliceHud;
	alicehud->Create( UISize2D( 0, 0 ), UBlack, UBlack, 0 );
	alicehud->setShow( ui_hud->integer != 0 );
	alicehud->setBorderStyle( BORDER_NONE );

	filelist = FS_ListFiles( "ui", "urc", &numfiles );
	for ( i = 0; i < numfiles; i++ ) {
		Com_sprintf( filename, sizeof( filename ), "ui/%s", filelist[i] );
		new UILayout( filename );
	}

	Com_sprintf( filename, sizeof( filename ), "%s/title.urc", Loc_GetLanguageName() );
#ifdef ALICE_VITA
	if ( FS_ReadFile( filename, NULL ) <= 0 ) {
		Com_sprintf( filename, sizeof( filename ), "INT/title.urc" );
	}
#endif
	if ( FS_ReadFile( filename, NULL ) > 0 ) {
		new UILayout( filename );
	}

	for ( i = 0; controllerMenuFiles[i]; i++ ) {
		Com_sprintf( filename, sizeof( filename ), "%s/%s", Loc_GetLanguageName(), controllerMenuFiles[i] );
#ifdef ALICE_VITA
		if ( FS_ReadFile( filename, NULL ) <= 0 ) {
			Com_sprintf( filename, sizeof( filename ), "INT/%s", controllerMenuFiles[i] );
		}
#endif
		if ( FS_ReadFile( filename, NULL ) > 0 ) {
			layout = new UILayout( filename );
			if ( layout->m_currentContainer ) {
				layout->m_currentContainer->m_controller = true;
			}
		}
	}

	FS_FreeFileList( filelist );
	uWinMan.CreateMenus();
#ifdef ALICE_VITA
	UI_SetControllerMenus( qtrue );
	menuManager.SetController( true );
#endif

	for ( k = 0; k < 2; k++ ) {
		menu = menuManager.FindMenu( "controls", k != 0 );
		if ( !menu ) {
			continue;
		}

		for ( i = 0; i < menu->m_widgets.NumObjects(); i++ ) {
			widget = menu->m_widgets.ObjectAt( i + 1 );
			if ( !widget->getLinkCvarName() ) {
				continue;
			}

			if ( !strcmp( widget->getLinkCvarName(), "r_mode" ) ) {
				for ( j = 0; j < g_NumValidRes; j++ ) {
					str res( g_ValidResolutions[j].width );

					res += " x ";
					res += str( g_ValidResolutions[j].height );
					( (UIList *)widget )->AddItem( str( j ), res );
				}
			} else if ( !strcmp( widget->getLinkCvarName(), "r_multisamples" ) && ( cls.glconfig.maxSamples >= 16 || Cvar_VariableIntegerValue( "r_multisamples" ) == 16 ) ) {
				( (UIList *)widget )->AddItem( "16", "16x MSAA" );
#ifdef ALICE_VITA
			} else if ( !strcmp( widget->getLinkCvarName(), "vita_lang" ) ) {
				UIList *langList = (UIList *)widget;
				int packCount = Loc_GetPackCount();
				langList->AddItem( "auto", Loc_GetAutoLabel() );
				langList->AddItem( "english", "English" );
				for ( j = 0; j < packCount; j++ ) {
					const char *fname = Loc_GetPackFilename( j );
					const char *lbl = Loc_GetPackLabel( j );
					int dup = 0;
					for ( int m = 0; m < packCount; m++ ) {
						if ( m != j && !Q_stricmp( lbl, Loc_GetPackLabel( m ) ) ) {
							dup = 1;
							break;
						}
					}
					if ( dup ) {
						char disp[96];
						char stem[48];
						Q_strncpyz( stem, fname, sizeof( stem ) );
						size_t slen = strlen( stem );
						if ( slen > 4 && !Q_stricmp( stem + slen - 4, ".pk3" ) ) {
							stem[slen - 4] = '\0';
						}
						Com_sprintf( disp, sizeof( disp ), "%s (%s)", lbl, stem );
						langList->AddItem( fname, disp );
					} else {
						langList->AddItem( fname, lbl );
					}
				}
#endif
			} else if ( !strcmp( widget->getLinkCvarName(), "com_maxfps" ) ) {
				numfreq = 0;
				while ( numfreq < g_NumValidFreq && g_ValidFrequencies[numfreq] <= 360 ) {
					numfreq++;
				}

				maxfps = Cvar_VariableIntegerValue( "com_maxfps" );
				for ( j = 0; j < numfreq; j++ ) {
					if ( maxfps == g_ValidFrequencies[j] ) {
						break;
					}
				}

				if ( maxfps != 85 && j == numfreq ) {
					( (UIList *)widget )->AddItem( str( maxfps ), str( maxfps ) + " FPS" );
				}

				maxfps = 85;
				for ( j = 0; j < numfreq; j++ ) {
					if ( maxfps > 0 && maxfps < g_ValidFrequencies[j] ) {
						( (UIList *)widget )->AddItem( str( maxfps ), str( maxfps ) + " FPS" );
					}

					if ( maxfps <= g_ValidFrequencies[j] ) {
						maxfps = 0;
					}

					( (UIList *)widget )->AddItem( str( g_ValidFrequencies[j] ), str( g_ValidFrequencies[j] ) + " FPS" );
				}

				if ( maxfps > 0 ) {
					( (UIList *)widget )->AddItem( str( maxfps ), str( maxfps ) + " FPS" );
				}
			}
		}
	}

	if ( !developer->integer ) {
		Cbuf_AddText( "dointro\n" );
	} else {
		UI_ToggleConsole();
	}

	menuManager.RealignMenus();
	cls.uiStarted = qtrue;
}

float ( *sinf_float )( float ) = sinf;
