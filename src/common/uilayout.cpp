#include "uilayout.h"
#include "script.h"
#include "uiwidget3d.h"

Event EV_Layout_Menu( "menu", EV_DEFAULT, "sffsF", "name width height direction motion_time", "Sets up the layout of the menu." );

void UILayout::CreateWidgetContainer( Event *ev ) {
	str   name;
	str   direction;
	float width;
	float height;

	name = ev->GetString( 1 );
	width = ev->GetFloat( 2 );
	height = ev->GetFloat( 3 );
	direction = ev->GetString( 4 );
	m_currentContainer = new UIWidgetContainer;
	m_currentContainer->setName( name );
	if ( !Q_stricmp( direction.c_str(), "from_bottom" ) ) {
		m_currentContainer->setDirection( D_FROM_BOTTOM );
	} else if ( !Q_stricmp( direction.c_str(), "from_top" ) ) {
		m_currentContainer->setDirection( D_FROM_TOP );
	} else if ( !Q_stricmp( direction.c_str(), "from_left" ) ) {
		m_currentContainer->setDirection( D_FROM_LEFT );
	} else if ( !Q_stricmp( direction.c_str(), "from_right" ) ) {
		m_currentContainer->setDirection( D_FROM_RIGHT );
	} else {
		m_currentContainer->setDirection( D_NONE );
	}

	if ( ev->NumArgs() == 5 ) {
		m_currentContainer->setMotionTime( ev->GetFloat( 5 ) );
	}

	m_currentContainer->setAlwaysOnBottom( true );
	m_currentContainer->InitFrame( NULL, 0, 0, width, height, -1, "courier-14" );
	m_currentWidget = m_currentContainer;
}

enum {
	UILAYOUT_ERROR_TOKEN,
	UILAYOUT_ERROR_CLASS,
	UILAYOUT_ERROR_SCRIPT,
	UILAYOUT_ERROR_WIDGET
};

void UILayout::ProcessCommands( void ) {
	str       token;
	str       unused;
	ClassDef *cls;
	Listener *widget;
	Event    *ev;

	try {
		while ( m_script->TokenAvailable( true ) ) {
			token = m_script->GetToken( true );
			if ( token == "end." ) {
				break;
			}

			if ( token == "include" ) {
				if ( m_script->TokenAvailable( false ) ) {
					m_scriptStack.Push( m_script );
					Load( m_script->GetToken( false ) );
					m_script = m_scriptStack.Pop();
					if ( !m_script ) {
						throw UILAYOUT_ERROR_SCRIPT;
					}
				}
			} else if ( token != "resource" ) {
				if ( ValidEvent( token.c_str() ) ) {
					ev = new Event( token );
					while ( m_script->TokenAvailable( false ) ) {
						ev->AddToken( m_script->GetToken( false ) );
					}

					ProcessEvent( ev );
				} else if ( m_currentWidget && m_currentWidget->ValidEvent( token.c_str() ) ) {
					ev = new Event( token );
					while ( m_script->TokenAvailable( false ) ) {
						ev->AddToken( m_script->GetToken( false ) );
					}

					m_currentWidget->ProcessEvent( ev );
				}
			} else {
				str         name;
				const char *alias;

				name = m_script->GetToken( true );
				alias = uii.TranslateWidgetName( name.c_str() );
				if ( alias ) {
					name = alias;
				}

				cls = getClass( ( "UI" + name ).c_str() );
				if ( !cls ) {
					throw UILAYOUT_ERROR_CLASS;
				}

				widget = (Listener *)cls->newInstance();
				if ( !widget ) {
					throw UILAYOUT_ERROR_WIDGET;
				}

				token = m_script->GetToken( true );
				if ( token != "{" ) {
					throw UILAYOUT_ERROR_TOKEN;
				}

				( (UIWidget *)widget )->InitFrame( m_currentContainer, 10.0f, 10.0f, 100.0f, 64.0f, -1, "courier-14" );
				do {
					token = m_script->GetToken( true );
					if ( !( token != "}" ) ) {
						break;
					}

					if ( token.length() && widget->ValidEvent( token.c_str() ) ) {
						ev = new Event( token );
						while ( m_script->TokenAvailable( false ) ) {
							ev->AddToken( m_script->GetToken( false ) );
						}

						widget->ProcessEvent( ev );
					} else if ( token.length() ) {
						uii.Printf( ( "UI: Invalid token '" + token + "' on line %d of %s" ).c_str(), m_script->GetLineNumber(), m_script->Filename() );
					}
				} while ( m_script->TokenAvailable( true ) );
			}
		}
	} catch ( int err ) {
		uii.Printf( "UI: File '%s' around line '%d': ", m_script->Filename(), m_script->GetLineNumber() );
		switch ( err ) {
		case UILAYOUT_ERROR_TOKEN:
			uii.Printf( "Invalid token in file\n" );
			break;

		case UILAYOUT_ERROR_CLASS:
			uii.Printf( "Tried to instantiate a widget that doesn't exist\n" );
			break;

		case UILAYOUT_ERROR_SCRIPT:
			uii.Printf( "Lost script in an include file" );
			break;

		default:
			uii.Printf( "Unknown error\n" );
			break;
		}
	}
}

void UILayout::Load( const char *name ) {
	if ( name ) {
		m_script = new Script;

		str filename( name );

		if ( !strcmp( name, "ui/controls.urc" ) ) {
			switch ( g_eLanguage ) {
			case LANGUAGE_GERMAN:
				filename = "controls_pc_deu.urc";
				break;
			case LANGUAGE_FRENCH:
				filename = "controls_pc_fra.urc";
				break;
			case LANGUAGE_SPANISH:
				filename = "controls_pc_esn.urc";
				break;
			default:
				filename = "controls_pc_int.urc";
				break;
			}
#ifdef ALICE_VITA
			if ( strcmp( filename.c_str(), "controls_pc_int.urc" ) &&
			     FS_ReadFile( filename.c_str(), NULL ) <= 0 ) {
				filename = "controls_pc_int.urc";
			}
#endif
		}

		m_script->LoadFile( filename.c_str() );
		ProcessCommands();
		delete m_script;
		m_script = NULL;
	}
}

UILayout::UILayout( const char *name ) {
	m_currentContainer = NULL;
	m_currentWidget = NULL;
	m_script = NULL;
	if ( name ) {
		Load( name );
	}
}

CLASS_DECLARATION( Listener, UILayout, NULL ) {
	{ &EV_Layout_Menu, &UILayout::CreateWidgetContainer },
	{ NULL, NULL }
};
UIWidget *UILayout::getCurrentWidget( void ) {
	return m_currentWidget;
}

void UILayout::SkipLine( Event *ev ) {
	m_script->SkipToEOL();
}

void UILayout::SkipToEndif( Event *ev ) {
	m_script->GetSpecific( "#endif" );
}

void UILayout::StartBlock( Event *ev ) {
}

void UILayout::EndBlock( Event *ev ) {
	m_currentWidget = NULL;
}

void UILayout::SkipBlock( Event *ev ) {
	m_script->GetSpecific( "END" );
}

