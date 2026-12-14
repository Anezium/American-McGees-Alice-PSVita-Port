#include "menu.h"
#include "ui_init.h"
#include "menumanager.h"
#include "uiwindowmanager.h"
#include "uiwidget3d.h"

void Menu::SaveCVars( const char *name ) {
	int         num;
	int         i;
	UIWidget   *widget;
	const char *value;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->m_cvarName.length() ) {
			if ( name ) {
				if ( widget->m_groupId == name ) {
					value = UI_GetCvarString( widget->m_cvarName.c_str(), NULL );
					if ( value ) {
						widget->m_cvarValue = value;
					} else {
						widget->m_cvarValue = "";
					}
				}
			} else {
				value = UI_GetCvarString( widget->m_cvarName.c_str(), NULL );
				if ( value ) {
					widget->m_cvarValue = value;
				} else {
					widget->m_cvarValue = "";
				}
			}
		}
	}
}

void Menu::CopyCVars( Menu *menu ) {
	int       num;
	int       i;
	int       j;
	UIWidget *widget;
	UIWidget *other;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( !widget->m_cvarName.length() ) {
			continue;
		}

		for ( j = 1; j <= menu->m_widgets.NumObjects(); j++ ) {
			other = menu->m_widgets.ObjectAt( j );
			if ( other->m_cvarName == widget->m_cvarName ) {
				widget->m_cvarValue = other->m_cvarValue;
				break;
			}
		}
	}
}

#pragma warning( disable : 4716 )
bool Menu::RestoreCVars( const char *name ) {
	int       i;
	int       num;
	UIWidget *widget;
	cvar_t   *cvar;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->m_cvarName.length() ) {
			cvar = uii.Cvar_Find( widget->m_cvarName.c_str() );
			if ( cvar && ( cvar->flags & ( CVAR_LATCH | CVAR_SOUND_LATCH ) ) ) {
				if ( cvar->latchedString && ( !name || ( widget->m_groupId == name ) ) ) {
					uii.Cvar_Set( widget->m_cvarName.c_str(), cvar->string );
				}
				continue;
			}

			if ( name ) {
				if ( widget->m_groupId == name ) {
					uii.Cvar_Set( widget->m_cvarName.c_str(), widget->m_cvarValue.c_str() );
				}
			} else {
				uii.Cvar_Set( widget->m_cvarName.c_str(), widget->m_cvarValue.c_str() );
			}
		}
	}
	return true;
}
#pragma warning( default : 4716 )


void Menu::CheckRestart( void ) {
	qboolean  vid_restart;
	qboolean  snd_restart;
	int       num;
	int       i;
	UIWidget *widget;
	cvar_t   *cvar;

	vid_restart = qfalse;
	snd_restart = qfalse;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->m_cvarName.length() ) {
			cvar = uii.Cvar_Find( widget->m_cvarName.c_str() );
			if ( cvar && cvar->latchedString &&
				str::icmp( cvar->string, cvar->latchedString ) ) {
				if ( cvar->flags & CVAR_LATCH ) {
					vid_restart = qtrue;
				} else if ( cvar->flags & CVAR_SOUND_LATCH ) {
					snd_restart = qtrue;
				}
			}
		}
	}

	if ( vid_restart ) {
		uii.Cbuf_AddText( "vid_restart; in_restart\n" );
	}

	if ( snd_restart ) {
		uii.Cbuf_AddText( "snd_restart; in_restart\n" );
	}
}

#pragma warning( disable : 4716 )
bool Menu::ResetCVars( const char *name ) {
	int       i;
	int       num;
	UIWidget *widget;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->m_cvarName.length() ) {
			if ( name ) {
				if ( widget->m_groupId == name ) {
					uii.Cvar_Reset( widget->m_cvarName.c_str() );
				}
			} else {
				uii.Cvar_Reset( widget->m_cvarName.c_str() );
			}
		}
	}
	return true;
}
#pragma warning( default : 4716 )


void Menu::setName( str name ) {
	m_name = name;
}

void Menu::ForceShow( void ) {
	int       i;
	int       num;
	UIWidget *widget;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->isEnabled() ) {
			widget->setShow( true );
		}
	}
}

void Menu::RealignWidgets( void ) {
	int i;
	int n;

	n = m_widgets.NumObjects();
	for ( i = 1; i <= n; i++ ) {
		m_widgets.ObjectAt( i )->Realign();
	}
}

void Menu::ForceHide( void ) {
	int       i;
	int       num;
	UIWidget *widget;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		widget->ExecuteHideCommands();
		widget->setShow( false );
	}
}

void Menu::ShowMenu( Event *ev ) {
	int       num;
	int       i;
	UIWidget *widget;
	int       activate;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->isEnabled() ) {
			widget->setShow( true );
			widget->ResetMotion( MOTION_IN );
			widget->UpdateUIElement();
			widget->UpdateData();
			widget->ExecuteShowCommands();
		}
	}

	if ( ev && ev->NumArgs() > 0 ) {
		activate = ev->GetInteger( 1 ) != 0;
	} else {
		activate = true;
	}

	if ( num && activate ) {
		widget = m_widgets.ObjectAt( 1 );
		uWinMan.ActivateControl( widget );
		( (UIWidgetContainer *)widget )->SetLastActiveWidgetOrderNum();
	}

	uWinMan.setFirstResponder( NULL );
}

void Menu::ActivateMenu( void ) {
	UIWidget *widget;

	if ( m_widgets.NumObjects() ) {
		widget = m_widgets.ObjectAt( 1 );
		uWinMan.ActivateControl( widget );
		( (UIWidgetContainer *)widget )->SetLastActiveWidgetOrderNum();
		uWinMan.setFirstResponder( NULL );
	}
}

float Menu::GetMaxMotionTime( void ) {
	float     max;
	int       num;
	int       i;
	UIWidget *widget;

	max = 0;
	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->getMotionTime() > max ) {
			max = widget->getMotionTime();
		}
	}

	return max;
}

void Menu::Update( void ) {
	int       i;
	int       num;
	UIWidget *widget;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		widget->UpdateUIElement();
		widget->UpdateData();
	}
}

UIWidget *Menu::GetContainerWidget( void ) {
	if ( m_widgets.NumObjects() > 0 ) {
		return m_widgets.ObjectAt( 1 );
	}

	return NULL;
}

void Menu::PassEventToWidget( str name, Event &ev ) {
	int       i;
	int       num;
	UIWidget *widget;

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( !strcmp( widget->m_name.c_str(), name.c_str() ) ) {
			if ( widget->ValidEvent( ev.getName() ) ) {
				widget->ProcessEvent( &ev );
				break;
			}
		}
	}
}

qboolean Menu::isVisible( void ) {
	UIWidget *widget;

	widget = GetContainerWidget();
	if ( widget ) {
		return (qboolean)widget->m_visible;
	}

	return qfalse;
}

Menu::Menu() {
	menuManager.AddMenu( this );
	m_fullscreen = 0;
	m_controller = false;
}

Menu::~Menu() {
	menuManager.DeleteMenu( this );
}

Menu::Menu( str name ) {
	m_name = name;
	m_fullscreen = 0;
	m_controller = false;
	menuManager.AddMenu( this );
}

void Menu::AddMenuItem( UIWidget *widget ) {
	int                    i;
	int                    num;
	Container<UIWidget *> *list;

	m_widgets.AddObject( widget );
	list = &widget->m_children;
	num = list->NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = list->ObjectAt( i );
		m_widgets.AddObject( widget );
	}
}

void Menu::HideMenu( Event *ev ) {
	bool      now;
	float     time;
	int       num;
	int       i;
	UIWidget *widget;

	now = false;
	time = GetMaxMotionTime();
	if ( ev->NumArgs() >= 1 ) {
		now = ev->GetInteger( 1 ) != 0;
	}

	num = m_widgets.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		widget = m_widgets.ObjectAt( i );
		if ( widget->m_motionType != MOTION_OUT ) {
			widget->ResetMotion( MOTION_OUT );
			if ( now ) {
				widget->setShow( false );
			} else {
				widget->PostEvent( new Event( "hide" ), time );
			}
		}
	}
}
