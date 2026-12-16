// Included by cl_ui.cpp alongside the engine's localized mapInfo table.
#include "levelselect.h"

static int levelIndex, levelTop, levelSkill;

static bool LevelMenuActive() {
	return menuManager.CurrentMenu() && menuManager.CurrentMenu()->m_name == "levelselect";
}

static void LevelOpen() {
	levelIndex = levelTop = 0;
	levelSkill = Cvar_VariableIntegerValue( "skill" );
	if ( levelSkill < 0 || levelSkill > 3 ) levelSkill = 1;
}

static const char *LevelTitle( int index ) {
	const char *names[255], *texts[255];
	int n = mapInfoNum < 255 ? mapInfoNum : 255;
	for ( int i = 0; i < n; ++i ) {
		names[i] = mapInfo[i].mapname.c_str();
		texts[i] = mapInfo[i].textname.c_str();
	}
	return level_display_name( index, names, texts, n );
}

static void LevelMove( int index ) {
	levelIndex = index;
	levelTop = level_top( levelTop, levelIndex, LEVEL_COUNT );
	uii.StartLocalSound( "sound/ui/loadsave_h.wav" );
}

static void LevelBack() {
	uii.StartLocalSound( "sound/ui/loadsave_c.wav" );
	Cbuf_AddText( "popmenu 0\n" );
}

extern "C" int UI_VitaSelect( void ) {
	if ( !menuManager.CurrentMenu() || UI_ConsoleActive() || UI_BindActive() ) return 0;
	if ( LevelMenuActive() ) LevelBack();
	else if ( menuManager.CurrentMenu()->m_name == "main" ) Cbuf_AddText( "pushmenu levelselect\n" );
	else return 0;
	return 1;
}

static void LevelLaunch_f() {
	if ( Cmd_Argc() != 3 || !*Cmd_Argv( 1 ) || strlen( Cmd_Argv( 1 ) ) > 3 ||
	     strspn( Cmd_Argv( 1 ), "0123456789" ) != strlen( Cmd_Argv( 1 ) ) ||
	     strlen( Cmd_Argv( 2 ) ) != 1 || !strchr( "0123", Cmd_Argv( 2 )[0] ) ) return;
	int index = atoi( Cmd_Argv( 1 ) ), difficulty = atoi( Cmd_Argv( 2 ) );
	if ( index < 0 || index >= LEVEL_COUNT ) return;
	const char *map = level_campaign[index].mapname;
	if ( !*map || strlen( map ) >= MAX_QPATH ||
	     strspn( map, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-" ) != strlen( map ) ) return;
	// These BSPs list their return visit before the first campaign entrance.
	char command[MAX_QPATH + 8];
	if ( !strcmp( map, "fortress1" ) || !strcmp( map, "skool1" ) || !strcmp( map, "wforest" ) )
		Com_sprintf( command, sizeof( command ), "spmap %s$%s_start1", map, map );
	else
		Com_sprintf( command, sizeof( command ), "spmap %s", map );
	UI_ForceMenuOff( qfalse );
	Cvar_Get( "skill", "1", CVAR_ARCHIVE );
	Cvar_SetValue( "skill", difficulty );
	Cvar_Get( "nextmap", "", CVAR_ARCHIVE );
	Cvar_Set( "nextmap", "" );
	Cvar_Get( "vita_selected_level", "-1", CVAR_ROM );
	Cvar_SetValue( "vita_selected_level", index );
	Cmd_ExecuteString( command );
	Cvar_Set( "vita_selected_level", "-1" );
}

static bool LevelKey( int key ) {
	if ( key == K_ESCAPE || key == K_TAB ) {
		LevelBack();
		return true;
	}
	switch ( key ) {
	case K_UPARROW: case K_DOWNARROW:
		LevelMove( level_step( levelIndex, key == K_UPARROW ? -1 : 1, LEVEL_COUNT ) );
		break;
	case K_LEFTARROW: case K_RIGHTARROW:
		levelSkill = level_step( levelSkill, key == K_LEFTARROW ? -1 : 1, 4 );
		uii.StartLocalSound( "sound/ui/loadsave_h.wav" );
		break;
	case K_JOY9: case K_JOY10: {
		int zones[LEVEL_COUNT];
		for ( int i = 0; i < LEVEL_COUNT; ++i ) zones[i] = level_campaign[i].zone;
		LevelMove( level_chapter( zones, LEVEL_COUNT, levelIndex, key == K_JOY9 ? -1 : 1 ) );
		break;
	}
	case K_ENTER:
		uii.StartLocalSound( "sound/ui/loadsave_c.wav" );
		Cbuf_AddText( va( "vita_levelselect %d %d\n", levelIndex, levelSkill ) );
		break;
	default: return false;
	}
	return true;
}

static Event levelTextEvent( "leveltext", EV_DEFAULT, "is", "index text", "Localized level selector labels" );

class UIVitaLevelSelect : public UIWidget {
	enum { Difficulty, Easy, Zone = Easy + 4, Footer = Zone + 9, Labels = Footer + 5 };
	str labels[Labels];
	void Text( int x, int y, int width, float scale, const char *text, UColor color, bool center = false );
	void Icon( const char *name, int x );
	void Pointer( Event *ev, bool click );
public:
	CLASS_PROTOTYPE( UIVitaLevelSelect );
	void Draw();
	void Label( Event *ev ) {
		int i = ev->GetInteger( 1 );
		if ( i >= 0 && i < Labels ) labels[i] = ev->GetString( 2 );
	}
	void Hover( Event *ev ) { Pointer( ev, false ); }
	void Click( Event *ev ) { Pointer( ev, true ); }
};

CLASS_DECLARATION( UIWidget, UIVitaLevelSelect, NULL ) {
	{ &levelTextEvent, &UIVitaLevelSelect::Label },
	{ &W_MouseMoved, &UIVitaLevelSelect::Hover },
	{ &W_LeftMouseDown, &UIVitaLevelSelect::Click },
	{ NULL, NULL }
};

static const int levelTabs[] = { 16, 126, 246, 388, 522, 624 };

void UIVitaLevelSelect::Pointer( Event *ev, bool click ) {
	if ( !LevelMenuActive() ) return;
	UIPoint2D p = MouseEventToClientPoint( ev );
	if ( p.x >= 74 && p.x < 566 && p.y >= 126 && p.y < 396 ) {
		int row = levelTop + (int)( p.y - 126 ) / 27;
		if ( row >= LEVEL_COUNT ) return;
		if ( row != levelIndex ) LevelMove( row );
		else if ( click ) LevelKey( K_ENTER );
	} else if ( click && p.y >= 53 && p.y < 90 && p.x >= 74 && p.x < 566 ) {
		LevelKey( p.x < 320 ? K_LEFTARROW : K_RIGHTARROW );
	} else if ( click && p.y >= 414 && p.y < 458 ) {
		const int keys[] = { K_ENTER, K_DOWNARROW, K_RIGHTARROW, K_JOY10, K_ESCAPE };
		for ( int i = 0; i < 5; ++i )
			if ( p.x >= levelTabs[i] && p.x < levelTabs[i+1] )
				LevelKey( i == 3 && p.x < levelTabs[i] + 26 ? K_JOY9 : keys[i] );
	}
}

void UIVitaLevelSelect::Text( int x, int y, int width, float scale, const char *text, UColor color, bool center ) {
	int pixels = m_font->getWidth( text, -1 );
	if ( pixels * scale > width ) scale = (float)width / pixels;
	if ( center ) x += (int)( ( width - pixels * scale ) / 2 );
	m_font->setColor( color );
	m_font->Print( x, y, text, -1, 0, 0, 0, scale, scale );
}

void UIVitaLevelSelect::Icon( const char *name, int x ) {
	UIReggedMaterial *mat = uWinMan.RegisterShader( name );
	uii.SetColor( NULL );
	if ( mat ) DrawPicStretched( x, 424, 24, 24, 0, 0, 1, 1, mat->hMat );
}

void UIVitaLevelSelect::Draw() {
	const UColor ink( .12f, .045f, .025f, 1 ), red( .34f, .035f, .025f, 1 );
	const UColor gold( .93f, .73f, .39f, 1 ), paper( .93f, .82f, .61f, 1 );
	DrawBox( 53, 12, 534, 396, ink, .94f );
	DrawBox( 56, 15, 528, 390, gold, .8f );
	// Sample the unwritten portion of the retail credits page, below its heading.
	UIReggedMaterial *page = uWinMan.RegisterShader( "ui/credits/pageA" );
	uii.SetColor( NULL );
	if ( page ) DrawPicStretched( 58, 17, 524, 386, .12f, .47f, .99f, .99f, page->hMat );
	DrawBox( 58, 17, 524, 386, paper, .42f );
	Text( 74, 22, 492, 1.1f, m_title.c_str(), red, true );
	DrawBox( 74, 53, 492, 37, red, .96f );
	Text( 81, 62, 478, .86f, va( "<   %s:   %s   >", labels[Difficulty].c_str(), labels[Easy+levelSkill].c_str() ), paper, true );
	{
		int zone = level_campaign[levelIndex].zone;
		const char *chapter = zone >= 1 && zone <= 9 ? labels[Zone+zone-1].c_str() : "";
		Text( 83, 95, 370, .8f, va( "%d/9 - %s", zone, chapter ), red );
		Text( 463, 95, 94, .78f, va( "(%02d / %02d)", levelIndex + 1, LEVEL_COUNT ), red, true );
		DrawBox( 74, 122, 492, 1, red, .7f );
		for ( int row = 0; row < LEVEL_ROWS && levelTop + row < LEVEL_COUNT; ++row ) {
			int i = levelTop + row, y = 126 + row * 27;
			bool current = i == levelIndex;
			if ( current ) DrawBox( 74, y, 478, 27, red, .96f );
			Text( 90, y + 3, 450, .82f, va( "%02d.  %s", i+1, LevelTitle( i ) ), current ? paper : ink );
		}
		if ( LEVEL_COUNT > LEVEL_ROWS ) {
			int thumb = 270 * LEVEL_ROWS / LEVEL_COUNT;
			DrawBox( 560, 126, 2, 270, ink, .4f );
			DrawBox( 558, 126 + (270-thumb)*levelTop/(LEVEL_COUNT-LEVEL_ROWS), 6, thumb, red, 1 );
		}
	}
	const char *icons[] = { "ui/vita/btn_cross", "ui/vita/btn_dpad", "ui/vita/btn_dpad", "ui/vita/btn_l", "ui/vita/btn_circle" };
	for ( int i = 0; i < 5; ++i ) {
		int x = levelTabs[i], w = levelTabs[i+1] - x - 3;
		DrawBox( x, 416, w, 40, ink, .96f );
		DrawBox( x, 416, w, 1, gold, .85f );
		Icon( icons[i], x + 4 );
		// Illuminate the two relevant arms of each D-pad.
		if ( i == 1 || i == 2 ) {
			for ( int sign = -1; sign <= 1; sign += 2 ) {
				for ( int k = 0; k < 3; ++k ) {
					int d = sign * ( 9 - k );
					if ( i == 1 ) DrawBox( x+16-k, 436+d, 2*k+1, 1, gold, 1 );
					else DrawBox( x+16+d, 436-k, 1, 2*k+1, gold, 1 );
				}
			}
		}
		if ( i == 3 ) Icon( "ui/vita/btn_r", x + 27 );
		int offset = i == 3 ? 54 : 30;
		Text( x + offset, 426, w - offset - 4, .72f, labels[Footer+i].c_str(), paper, true );
	}
	uii.SetColor( NULL );
}
