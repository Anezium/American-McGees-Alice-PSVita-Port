#include "cl_uibind.h"
#include "uiwindowmanager.h"
#include "script.h"
#include "uiwidget3d.h"
#include "menumanager.h"
extern "C" {
#include "client.h"
}
#ifdef ALICE_VITA
#include "../../vita/jp_dialog_font.h"
#endif

extern cvar_t *ui_subtitles;

qboolean UI_IsServerLoading( void );

class bindlistener : public Listener {
public:
	CLASS_PROTOTYPE( bindlistener );
	bind_t *m_bind;

	bindlistener() {}
	bindlistener( bind_t *bind ) { m_bind = bind; }
	bool Load( Script &script );
	void NewItem( Event *ev );
	void Header( Event *ev );
	void Align( Event *ev );
	void Width( Event *ev );
	void Height( Event *ev );
	void FillWidth( Event *ev );
	void CommandWidth( Event *ev );
	void CommandHeight( Event *ev );
	void PrimaryKeyWidth( Event *ev );
	void PrimaryKeyHeight( Event *ev );
	void AlternateKeyWidth( Event *ev );
	void AlternateKeyHeight( Event *ev );
	void TitleBackgroundColor( Event *ev );
	void TitleForegroundColor( Event *ev );
	void ActiveForegroundColor( Event *ev );
	void ActiveBackgroundColor( Event *ev );
	void ActiveBorderColor( Event *ev );
	void InactiveForegroundColor( Event *ev );
	void InactiveBackgroundColor( Event *ev );
	void HighlightForegroundColor( Event *ev );
	void HighlightBackgroundColor( Event *ev );
	void SelectForegroundColor( Event *ev );
	void SelectBackgroundColor( Event *ev );
	void ChangeSound( Event *ev );
	void ActiveSound( Event *ev );
	void EnterSound( Event *ev );
};

class DemonHud : public UIWidget {
public:
	CLASS_PROTOTYPE( DemonHud );
	UIWidget   *m_DemonDiceBackground;
	UIWidget3D *m_Dice[3];

	virtual void Draw( void );

	DemonHud();
	void Create( const UISize2D &size, const UColor &fgColor, const UColor &bgColor, float alpha );
};

Event EV_Bind_Header( "header", EV_DEFAULT, "iss", "column_num name material", "Set the header of each column" );
Event EV_Bind_Width( "bind_width", EV_DEFAULT, "i", "width", "Width of the bind menu" );
Event EV_Bind_Height( "bind_height", EV_DEFAULT, "i", "height", "Height of the bind menu" );
Event EV_Bind_FillWidth( "bind_fillwidth", EV_DEFAULT, "iS", "width material", "Width of the filling between widgets" );
Event EV_Bind_CommandWidth( "bind_commandwidth", EV_DEFAULT, "i", "width", "Width of the command item" );
Event EV_Bind_CommandHeight( "bind_commandheight", EV_DEFAULT, "i", "height", "Height of the command item" );
Event EV_Bind_PrimaryKeyWidth( "bind_primarykeywidth", EV_DEFAULT, "i", "width", "Width of the primary key item" );
Event EV_Bind_PrimaryKeyHeight( "bind_primarykeyheight", EV_DEFAULT, "i", "height", "Height of the primary key item" );
Event EV_Bind_AlternateKeyWidth( "bind_alternatekeywidth", EV_DEFAULT, "i", "width", "Width of the alternate key item" );
Event EV_Bind_AlternateKeyHeight( "bind_alternatekeyheight", EV_DEFAULT, "i", "height", "Height of the alternate key item" );
Event EV_Bind_NewItem( "binditem", EV_DEFAULT, "ss", "name command", "Create a new bind item in the interface" );
Event EV_Bind_Align( "align", EV_DEFAULT, "sSSSSS", "arg1 arg2 arg3 arg4 arg5 arg6", "Set the alignment on the bind menu" );
Event EV_Bind_TitleForegroundColor( "titleforegroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the title foreground" );
Event EV_Bind_TitleBackgroundColor( "titlebackgroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the title background" );
Event EV_Bind_InactiveForegroundColor( "inactiveforegroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the inactive button foreground" );
Event EV_Bind_InactiveBackgroundColor( "inactivebackgroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the inactive button background" );
Event EV_Bind_ActiveForegroundColor( "activeforegroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the active button foreground" );
Event EV_Bind_ActiveBackgroundColor( "activebackgroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the active button background" );
Event EV_Bind_ActiveBorderColor( "activebordercolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the active button border" );
Event EV_Bind_HighlightForegroundColor( "highlightforegroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the highlighted button foreground" );
Event EV_Bind_HighlightBackgroundColor( "highlightbackgroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the highlighted button background" );
Event EV_Bind_SelectForegroundColor( "selectforegroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the selected button foreground" );
Event EV_Bind_SelectBackgroundColor( "selectbackgroundcolor", EV_DEFAULT, "ffff", "r g b a", "Set the color for the selected button background" );
Event EV_Bind_ChangeSound( "changesound", EV_DEFAULT, "s", "soundname", "Set the name of the sound to play when the highlighted item changes" );
Event EV_Bind_ActiveSound( "activesound", EV_DEFAULT, "s", "soundname", "Set the name of the sound to play when the item is made active" );
Event EV_Bind_EnterSound( "entersound", EV_DEFAULT, "s", "soundname", "Set the name of the sound to play when the key is entered" );

CLASS_DECLARATION( Listener, bindlistener, NULL ) {
	{ &EV_Bind_Width, &bindlistener::Width },
	{ &EV_Bind_Height, &bindlistener::Height },
	{ &EV_Bind_FillWidth, &bindlistener::FillWidth },
	{ &EV_Bind_CommandWidth, &bindlistener::CommandWidth },
	{ &EV_Bind_CommandHeight, &bindlistener::CommandHeight },
	{ &EV_Bind_PrimaryKeyWidth, &bindlistener::PrimaryKeyWidth },
	{ &EV_Bind_PrimaryKeyHeight, &bindlistener::PrimaryKeyHeight },
	{ &EV_Bind_AlternateKeyWidth, &bindlistener::AlternateKeyWidth },
	{ &EV_Bind_AlternateKeyHeight, &bindlistener::AlternateKeyHeight },
	{ &EV_Bind_Header, &bindlistener::Header },
	{ &EV_Bind_NewItem, &bindlistener::NewItem },
	{ &EV_Bind_Align, &bindlistener::Align },
	{ &EV_Bind_TitleForegroundColor, &bindlistener::TitleForegroundColor },
	{ &EV_Bind_TitleBackgroundColor, &bindlistener::TitleBackgroundColor },
	{ &EV_Bind_InactiveForegroundColor, &bindlistener::InactiveForegroundColor },
	{ &EV_Bind_InactiveBackgroundColor, &bindlistener::InactiveBackgroundColor },
	{ &EV_Bind_ActiveForegroundColor, &bindlistener::ActiveForegroundColor },
	{ &EV_Bind_ActiveBackgroundColor, &bindlistener::ActiveBackgroundColor },
	{ &EV_Bind_ActiveBorderColor, &bindlistener::ActiveBorderColor },
	{ &EV_Bind_HighlightForegroundColor, &bindlistener::HighlightForegroundColor },
	{ &EV_Bind_HighlightBackgroundColor, &bindlistener::HighlightBackgroundColor },
	{ &EV_Bind_SelectForegroundColor, &bindlistener::SelectForegroundColor },
	{ &EV_Bind_SelectBackgroundColor, &bindlistener::SelectBackgroundColor },
	{ &EV_Bind_ChangeSound, &bindlistener::ChangeSound },
	{ &EV_Bind_ActiveSound, &bindlistener::ActiveSound },
	{ &EV_Bind_EnterSound, &bindlistener::EnterSound },
	{ NULL, NULL }
};
void bindlistener::Header( Event *ev ) {
	int index;

	index = ev->GetInteger( 1 );
	index--;
	if ( ( index >= 0 ) && ( index <= 3 ) ) {
		m_bind->headers[index] = ev->GetString( 2 );
		if ( ev->NumArgs() > 2 ) {
			m_bind->headermats[index] = uWinMan.RegisterShader( ev->GetString( 3 ) );
		}
	}
}

void bindlistener::ChangeSound( Event *ev ) {
	m_bind->changesound = ev->GetString( 1 );
}

void bindlistener::ActiveSound( Event *ev ) {
	m_bind->activesound = ev->GetString( 1 );
}

void bindlistener::EnterSound( Event *ev ) {
	m_bind->entersound = ev->GetString( 1 );
}

void bindlistener::SelectForegroundColor( Event *ev ) {
	m_bind->selectfgcolor.r = ev->GetFloat( 1 );
	m_bind->selectfgcolor.g = ev->GetFloat( 2 );
	m_bind->selectfgcolor.b = ev->GetFloat( 3 );
	m_bind->selectfgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::SelectBackgroundColor( Event *ev ) {
	m_bind->selectbgcolor.r = ev->GetFloat( 1 );
	m_bind->selectbgcolor.g = ev->GetFloat( 2 );
	m_bind->selectbgcolor.b = ev->GetFloat( 3 );
	m_bind->selectbgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::TitleForegroundColor( Event *ev ) {
	m_bind->titlefgcolor.r = ev->GetFloat( 1 );
	m_bind->titlefgcolor.g = ev->GetFloat( 2 );
	m_bind->titlefgcolor.b = ev->GetFloat( 3 );
	m_bind->titlefgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::TitleBackgroundColor( Event *ev ) {
	m_bind->titlebgcolor.r = ev->GetFloat( 1 );
	m_bind->titlebgcolor.g = ev->GetFloat( 2 );
	m_bind->titlebgcolor.b = ev->GetFloat( 3 );
	m_bind->titlebgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::ActiveBorderColor( Event *ev ) {
	m_bind->activebordercolor.r = ev->GetFloat( 1 );
	m_bind->activebordercolor.g = ev->GetFloat( 2 );
	m_bind->activebordercolor.b = ev->GetFloat( 3 );
	m_bind->activebordercolor.a = ev->GetFloat( 4 );
}

void bindlistener::ActiveForegroundColor( Event *ev ) {
	m_bind->activefgcolor.r = ev->GetFloat( 1 );
	m_bind->activefgcolor.g = ev->GetFloat( 2 );
	m_bind->activefgcolor.b = ev->GetFloat( 3 );
	m_bind->activefgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::ActiveBackgroundColor( Event *ev ) {
	m_bind->activebgcolor.r = ev->GetFloat( 1 );
	m_bind->activebgcolor.g = ev->GetFloat( 2 );
	m_bind->activebgcolor.b = ev->GetFloat( 3 );
	m_bind->activebgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::InactiveForegroundColor( Event *ev ) {
	m_bind->inactivefgcolor.r = ev->GetFloat( 1 );
	m_bind->inactivefgcolor.g = ev->GetFloat( 2 );
	m_bind->inactivefgcolor.b = ev->GetFloat( 3 );
	m_bind->inactivefgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::InactiveBackgroundColor( Event *ev ) {
	m_bind->inactivebgcolor.r = ev->GetFloat( 1 );
	m_bind->inactivebgcolor.g = ev->GetFloat( 2 );
	m_bind->inactivebgcolor.b = ev->GetFloat( 3 );
	m_bind->inactivebgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::HighlightForegroundColor( Event *ev ) {
	m_bind->highlightfgcolor.r = ev->GetFloat( 1 );
	m_bind->highlightfgcolor.g = ev->GetFloat( 2 );
	m_bind->highlightfgcolor.b = ev->GetFloat( 3 );
	m_bind->highlightfgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::HighlightBackgroundColor( Event *ev ) {
	m_bind->highlightbgcolor.r = ev->GetFloat( 1 );
	m_bind->highlightbgcolor.g = ev->GetFloat( 2 );
	m_bind->highlightbgcolor.b = ev->GetFloat( 3 );
	m_bind->highlightbgcolor.a = ev->GetFloat( 4 );
}

void bindlistener::Align( Event *ev ) {
	int i;

	for ( i = 1; i <= ev->NumArgs(); i++ ) {
		str side = ev->GetString( i );

		if ( !Q_stricmp( side, "left" ) ) {
			m_bind->align |= WA_LEFT;
		} else if ( !Q_stricmp( side, "right" ) ) {
			m_bind->align |= WA_RIGHT;
		} else if ( !Q_stricmp( side, "top" ) ) {
			m_bind->align |= WA_TOP;
		} else if ( !Q_stricmp( side, "bottom" ) ) {
			m_bind->align |= WA_BOTTOM;
		} else if ( !Q_stricmp( side, "centerx" ) ) {
			m_bind->align |= WA_CENTERX;
		} else if ( !Q_stricmp( side, "centery" ) ) {
			m_bind->align |= WA_CENTERY;
		}
	}
}

void bindlistener::Width( Event *ev ) {
	m_bind->width = ev->GetInteger( 1 );
}

void bindlistener::Height( Event *ev ) {
	m_bind->height = ev->GetInteger( 1 );
}

void bindlistener::FillWidth( Event *ev ) {
	m_bind->fillwidth = ev->GetInteger( 1 );
}

void bindlistener::CommandWidth( Event *ev ) {
	m_bind->commandwidth = ev->GetInteger( 1 );
}

void bindlistener::CommandHeight( Event *ev ) {
	m_bind->commandheight = ev->GetInteger( 1 );
}

void bindlistener::PrimaryKeyWidth( Event *ev ) {
	m_bind->primarykeywidth = ev->GetInteger( 1 );
}

void bindlistener::PrimaryKeyHeight( Event *ev ) {
	m_bind->primarykeyheight = ev->GetInteger( 1 );
}

void bindlistener::AlternateKeyWidth( Event *ev ) {
	m_bind->alternatekeywidth = ev->GetInteger( 1 );
}

void bindlistener::AlternateKeyHeight( Event *ev ) {
	m_bind->alternatekeyheight = ev->GetInteger( 1 );
}

bind_t::bind_t()
	: titlebgcolor( 0, 0, 0, 1 ), titlefgcolor( 0, 0, 0, 1 ), activefgcolor( 0, 0, 0, 1 ), activebgcolor( 0, 0, 0, 1 ), activebordercolor( 0, 0, 0, 1 ), inactivefgcolor( 0, 0, 0, 1 ), inactivebgcolor( 0, 0, 0, 1 ), highlightfgcolor( 0, 0, 0, 1 ), highlightbgcolor( 0, 0, 0, 1 ), selectfgcolor( 0, 0, 0, 1 ), selectbgcolor( 0, 0, 0, 1 ) {
	commandwidth = 100;
	commandheight = 20;
	primarykeywidth = 100;
	primarykeyheight = 20;
	alternatekeywidth = 100;
	alternatekeyheight = 20;
	fillwidth = 16;
	fillmaterial = NULL;
	memset( headermats, 0, sizeof( headermats ) );
}

void bindlistener::NewItem( Event *ev ) {
	str               anim = "";
	float             yaw = 0;
	bool              loop = false;
	UIReggedMaterial *material = NULL;

	if ( ev->NumArgs() > 2 ) {
		anim = ev->GetString( 3 );
	}

	if ( ( ev->NumArgs() > 3 ) && !Q_stricmp( ev->GetString( 4 ), "true" ) ) {
		loop = true;
	}

	if ( ev->NumArgs() > 4 ) {
		yaw = atof( ev->GetString( 5 ) );
	}

	if ( ev->NumArgs() > 5 ) {
		material = uWinMan.RegisterShader( ev->GetString( 3 ) );
	}

	bind_item_t *item = new bind_item_t( ev->GetString( 1 ), ev->GetString( 2 ), material, anim, loop, yaw );
	m_bind->binds.AddObject( item );
}

void bind_t::Clear( void ) {
	int          i;
	bind_item_t *item;

	for ( i = binds.NumObjects(); i > 0; i-- ) {
		item = binds.ObjectAt( i );
		binds.RemoveObjectAt( i );
		if ( item ) {
			delete item;
		}
	}
}

bool bindlistener::Load( Script &script ) {
	str token;
	str errortext;

	try {
		while ( script.TokenAvailable( true ) ) {
			token = script.GetToken( true );
			if ( !token.length() || !ValidEvent( token.c_str() ) ) {
				throw "invalid token";
			}

			Event *ev = new Event( token );
			while ( script.TokenAvailable( false ) ) {
				ev->AddToken( script.GetToken( false ) );
			}

			ProcessEvent( ev );
		}
	} catch ( const char *err ) {
		Com_Printf( "bind: error on line %d: %s\n", script.GetLineNumber(), err );
		m_bind->Clear();
		return false;
	}

	return true;
}

bool CL_LoadBind( const char *filename, bind_t *bind ) {
	Script script;

	bind->Clear();

	bindlistener listener( bind );
	script.LoadFile( filename );
	return listener.Load( script );
}

bind_t::~bind_t() {
	Clear();
}


CLASS_DECLARATION( UIWidget, DemonHud, NULL ) {
	{ NULL, NULL }
};
DemonHud::DemonHud( void ) {
}

void DemonHud::Draw( void ) {
}

void DemonHud::Create( const UISize2D &size, const UColor &fgColor, const UColor &bgColor, float alpha ) {
	int    top;
	int    i;
	char   name[16];
	vec3_t angles;
	Event *ev;

	top = uii.vidHeight - 128;
	InitFrame( NULL, 0, top, 192, 128, BORDER_NONE, "courier-14" );
	setBackgroundColor( bgColor, true );
	setForegroundColor( fgColor );
	setBackgroundAlpha( alpha );

	m_DemonDiceBackground = new UIWidget;
	m_DemonDiceBackground->InitFrame( this, 0, 0, 192, 128, -1, "courier-14" );
	m_DemonDiceBackground->setName( "m_DemonDiceBackground" );
	ev = new Event( EV_Layout_Shader );
	ev->AddString( "ui/demondice" );
	m_DemonDiceBackground->ProcessEvent( ev );
	m_DemonDiceBackground->setBackgroundAlpha( 0 );

	for ( i = 0; i < 3; i++ ) {
		sprintf( name, "Dice%d", i + 1 );
		m_Dice[i] = new UIWidget3D;
		m_Dice[i]->InitFrame( this, 0, 0, 24, 24, BORDER_NONE, "courier-14" );
		m_Dice[i]->setName( name );
		m_Dice[i]->setWidgetType( 1 );
		m_Dice[i]->setSize( 24, 24 );
		m_Dice[i]->setModelName( "models/ui_dice.tik" );
		m_Dice[i]->setAnim( "6", false, 0 );
		m_Dice[i]->setBackgroundAlpha( 0 );
	}

	angles[PITCH] = 180;
	angles[YAW] = 0;
	angles[ROLL] = 140;
	m_Dice[0]->setPos( 47, top + 49 );
	m_Dice[0]->setAngles( angles );
	m_Dice[0]->setAnim( "spin", false, 0 );

	angles[ROLL] = 180;
	m_Dice[1]->setPos( 86, top + 71 );
	m_Dice[1]->setAngles( angles );

	angles[ROLL] = 200;
	m_Dice[2]->setPos( 130, top + 80 );
	m_Dice[2]->setAngles( angles );
}


CLASS_DECLARATION( UIWidget, AliceDialogText, NULL ) {
	{ &W_SizeChanged, &AliceDialogText::OnSizeChanged },
	{ NULL, NULL }
};
#ifdef ALICE_VITA
static float Vita_DialogLineHeight( UIFont *font, bool jpFont ) {
	float h = jpFont ? (float)font->getHeight() : (float)( font->getHeight() - 10 );
	return ( h > 1.0f ) ? h : 16.0f;
}
#endif

void AliceDialogText::OnSizeChanged( Event *ev ) {
	float height = m_frame.size.height;

#ifdef ALICE_VITA
	m_maxlines = (int)( height / Vita_DialogLineHeight( m_font, m_jpFont ) );
#else
	m_maxlines = height / ( m_font->getHeight() - 10 );
#endif
}

void AliceDialogText::Create( const UISize2D &size, const UColor &fgColor, const UColor &bgColor, float alpha ) {
	InitFrame( NULL, (int)( ( 640.0 - size.width ) * 0.5 ), (int)( 480.0 - size.height - 10.0 ), size.width,
		size.height, BORDER_NONE, "courier-14" );
	setForegroundColor( fgColor );
	setBackgroundColor( bgColor, true );
	m_flags &= ~WF_TILESHADER;
	m_font->setFont( "asrafel" );
	m_maxwidth = size.width - 88.0;
	Connect( this, W_SizeChanged, W_SizeChanged );
	OnSizeChanged( NULL );
}

void AliceDialogText::Draw( void ) {
	float color[4];
	int   elapsed;
	float time;
	float lineheight;
	float y;
	int   num;
	int   lines;
	int   last;
	int   i;

	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 1;

	if ( !ui_subtitles->integer ) {
		return;
	}

	if ( UI_MenuActive() || menuManager.isLocked() ) {
		return;
	}

	if ( UI_IsServerLoading() ) {
		return;
	}

	elapsed = ( cls.state == CA_CINEMATIC ) ? ( Sys_Milliseconds() - m_starttime ) : ( cl.serverTime - m_starttime );
	if ( elapsed < 0 ) {
		m_textalpha = 0;
		m_visible = false;
		m_lastlines = -1;
		return;
	}

	time = elapsed;
	if ( time < m_fadeinspeed ) {
		m_textalpha = time / m_fadeinspeed;
	} else if ( time < m_fadetime ) {
		m_textalpha = 1;
	} else if ( time < m_fadespeed + m_fadetime ) {
		m_textalpha = 1 - (float)( time - m_fadetime ) / m_fadespeed;
	} else {
		m_textalpha = 0;
		m_visible = false;
		m_lastlines = -1;
		return;
	}

	color[3] = m_textalpha;
	uii.SetColor( color );

	if ( m_leftframe ) {
		DrawPicStretched( 0, 0, m_frame.size.width * 0.5, m_frame.size.height, 0, 0, 1, 1, m_leftframe->hMat );
	}

	if ( m_rightframe ) {
		DrawPicStretched( m_frame.size.width * 0.5, 0, m_frame.size.width * 0.5, m_frame.size.height, 0, 0, 1, 1,
			m_rightframe->hMat );
	}

#ifdef ALICE_VITA
	lineheight = Vita_DialogLineHeight( m_font, m_jpFont );
	float textX = m_jpFont ? 30.0f : 40.0f;
#else
	lineheight = m_font->getHeight() - 10;
	float textX = 40.0f;
#endif
	num = m_lines.NumObjects();
	if ( !num ) {
		return;
	}

	m_font->setColor( m_foregroundColor );
	m_font->setAlpha( m_textalpha );

	if ( m_maxlines >= m_lines.NumObjects() ) {
		i = m_lines.NumObjects();
		y = m_frame.size.height - lineheight;
		while ( ( y > -lineheight ) && ( i >= 1 ) ) {
			m_font->Print( textX, y, m_lines.ObjectAt( i ).c_str(), -1, 0, 0, 0, 1, 1 );
			y -= lineheight;
			i--;
		}
	} else {
		lines = floor( ( num - m_maxlines ) * ( time / m_fadetime ) ) + 1.0;
		last = lines + m_maxlines - 1;
		if ( last >= num ) {
			last = num - 1;
			lines = num - m_maxlines;
		}

#ifdef ALICE_VITA
		y = ( m_jpFont ? 5.0f : 0.0f ) - ( lines - 1 ) * lineheight;
#else
		y = 0 - ( lines - 1 ) * lineheight;
#endif
		if ( ( lines != 1 ) && ( lines != m_lastlines ) ) {
			m_scrolloffset = 500;
		}

		if ( m_scrolloffset > 0 ) {
			y += ( m_scrolloffset / 500.0 ) * lineheight;
		}

		for ( i = 1; i <= last; i++ ) {
			if ( !( y < -lineheight ) && !( y > m_frame.size.height + lineheight ) ) {
				m_font->Print( textX, y, m_lines.ObjectAt( i ).c_str(), -1, 0, 0, 0, 1, 1 );
			}
			y += lineheight;
		}

		m_lastlines = lines;
		m_scrolloffset -= cls.frametime;
	}
}

void AliceDialogText::SpecialCommand( const char *text ) {
	float value;
	int   i;

	if ( !Q_stricmpn( text, "*fadetime", 9 ) ) {
		value = atof( text + 10 ) * 1000.0;
		if ( value > 0 ) {
			m_fadetime = value;
		}
	} else if ( !Q_stricmpn( text, "*fadespeed", 10 ) ) {
		value = atof( text + 11 ) * 1000.0;
		if ( value > 0 ) {
			m_fadespeed = value;
		}
	} else if ( !Q_stricmpn( text, "*fadeinspeed", 12 ) ) {
		value = atof( text + 13 ) * 1000.0;
		if ( value > 0 ) {
			m_fadeinspeed = value;
		}
	} else if ( !Q_stricmpn( text, "*position", 9 ) ) {
		i = atoi( text + 10 );
		if ( ( i >= 1 ) && ( i <= 10 ) ) {
			m_position = i;
		}
	} else if ( !Q_stricmpn( text, "*cleartext", 10 ) ) {
		m_lastlines = 0;
		m_scrolloffset = 0;
		for ( i = 0; i < m_lines.NumObjects(); i++ ) {
			m_lines.RemoveObjectAt( 1 );
		}
	} else if ( !Q_stricmpn( text, "*resetdialog", 12 ) ) {
		m_starttime = -99999;
	} else if ( !Q_stricmpn( text, "*time", 5 ) ) {
		value = atof( text + 6 ) * 1000.0;
		if ( value > 0 ) {
			m_time = value;
			m_fadeinspeed = 200;
			m_fadetime = value + 200.0;
			m_fadespeed = 1000;
		} else {
			m_time = 0;
			m_fadeinspeed = 200;
			m_fadetime = 5000;
			m_fadespeed = 1000;
		}
#ifdef ALICE_VITA
	} else if ( !Q_stricmpn( text, "*font ", 6 ) ) {
		const char *src = text + 6;
		char fname[64];
		size_t flen = 0;
		while ( *src && (unsigned char)*src <= ' ' ) {
			src++;
		}
		while ( *src && (unsigned char)*src > ' ' && flen + 1 < sizeof( fname ) ) {
			fname[flen++] = *src++;
		}
		fname[flen] = '\0';
		if ( fname[0] ) {
			m_font->setFont( fname );
			m_jpFont = ( vita_jp_is_dialog_font_name( fname ) != 0 );
			m_maxwidth = m_jpFont ? (int)( m_frame.size.width - 60.0f )
			                      : (int)( m_frame.size.width - 88.0f );
			OnSizeChanged( NULL );
		}
#endif
	}
}

AliceDialogText::AliceDialogText() {
	m_starttime = -99999;
	m_name = "aliceDialog";
	m_textalpha = 1.0f;
	m_fadeinspeed = 200;
	m_fadetime = 5000;
	m_fadespeed = 1000;
	m_leftframe = uWinMan.RegisterShader( "ui/dialog/leftFrame.tga" );
	m_rightframe = uWinMan.RegisterShader( "ui/dialog/rightFrame.tga" );
	m_scrolloffset = 0;
	m_lastlines = -1;
#ifdef ALICE_VITA
	m_jpFont = false;
#endif
	m_noInput = true;
	m_forceScissor = true;
}

void AliceDialogText::Print( const char *text ) {
	char *buf;
	char *buf_orig;
	int   width;
	int   lastspace;
	int   charwidth;
	int   i;
	str  *line;

	if ( *text == '*' ) {
		SpecialCommand( text );
		return;
	}

	m_lines.ClearObjectList();
	m_lines.AddObject( str( "" ) );

	if ( *text && text[strlen( text ) - 1] == '\n' ) {
		buf = (char *)malloc( strlen( text ) + 1 );
		strcpy( buf, text );
	} else {
		buf = (char *)malloc( strlen( text ) + 2 );
		strcpy( buf, text );
		strcat( buf, "\n" );
	}
	buf_orig = buf;

#ifdef ALICE_VITA
	if ( m_jpFont ) {
		// Japanese .tlk lines encode explicit author line breaks as 0x80.
		for ( i = 0; buf[i]; i++ ) {
			if ( (unsigned char)buf[i] == 0x80 ) {
				buf[i] = '\n';
			}
		}
	} else
#endif
	{
		width = 0;
		lastspace = -1;
		for ( i = 0; buf[i]; i++ ) {
			if ( buf[i] == ' ' ) {
				lastspace = i;
				if ( !width ) {
					continue;
				}
			}

			width += m_font->getCharWidth( buf[i] );
			if ( width > m_maxwidth ) {
				if ( buf[i] == ' ' ) {
					buf[i] = '\n';
					width = 0;
				} else if ( lastspace > -1 ) {
					i = lastspace;
					buf[lastspace] = '\n';
					width = 0;
					lastspace = -1;
				} else {
					width = 0;
				}
			} else if ( buf[i] == '\n' ) {
				width = 0;
				lastspace = -1;
			}
		}
	}

	width = 0;
	line = &m_lines.ObjectAt( m_lines.NumObjects() );
	for ( ; *buf; buf++ ) {
		charwidth = m_font->getCharWidth( *buf );
		width += charwidth;
		if ( width > m_maxwidth ) {
			m_lines.AddObject( str( "" ) );
			line = &m_lines.ObjectAt( m_lines.NumObjects() );
			*line += *buf;
			width = charwidth;
		} else if ( *buf == '\n' ) {
			m_lines.AddObject( str( "" ) );
			line = &m_lines.ObjectAt( m_lines.NumObjects() );
			width = 0;
		} else {
			*line += *buf;
		}
	}
	free( buf_orig );

	if ( line && ( line->length() > 128 ) ) {
		Print( "\n" );
	}

	if ( m_maxlines < 0 ) {
		m_maxlines = 1;
	}

	if ( cls.state == CA_CINEMATIC ) {
		m_starttime = Sys_Milliseconds();
	} else {
		m_starttime = cl.serverTime;
	}
	m_visible = true;
}

