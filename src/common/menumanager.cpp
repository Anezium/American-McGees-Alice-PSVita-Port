#include "menu.h"
#include "menumanager.h"
#include "uiwidget3d.h"

MenuManager menuManager;

Event EV_PushMenu( "pushmenu", EV_DEFAULT, "s", "menuname", "Pushes the menu on the stack" );

Event EV_LockMenus( "lock", EV_DEFAULT, NULL, NULL, "Lock out the menu from receiving input" );
Event EV_UnlockMenus( "unlock", EV_DEFAULT, NULL, NULL, "Unlock the menu from receiving input" );
Event EV_ShowMenu( "showmenu", EV_DEFAULT, "B", "activate", "Shows the menu." );

Event EV_HideMenu( "hidemenu", EV_DEFAULT, NULL, NULL, "Hides the menu." );

void MenuManager::DeleteAllMenus( void ) {
	int   i;
	Menu *menu;

	for ( i = m_menus.NumObjects(); i > 0; i-- ) {
		menu = m_menus.ObjectAt( i );
		m_menus.RemoveObjectAt( i );
		if ( menu ) {
			delete menu;
		}
	}
}

void MenuManager::ListMenus( void ) {
	int   i;
	int   num;
	Menu *menu;

	num = m_menus.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		menu = m_menus.ObjectAt( i );
		uii.Printf( "%s\n", menu->m_name.c_str() );
	}
}

void MenuManager::UpdateAllMenus( void ) {
	int   i;
	int   num;
	Menu *menu;

	num = m_menus.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		menu = m_menus.ObjectAt( i );
		menu->Update();
	}
}

Menu *MenuManager::CurrentMenu( void ) {
	Menu *menu;

	menu = m_showMenuStack.Top();
	if ( menu ) {
		return menu;
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		return menu;
	}

	return NULL;
}

void MenuManager::Lock( Event *ev ) {
	m_locked = true;
}

void MenuManager::ResetCVars( const char *name ) {
	Menu *menu;

	menu = m_showMenuStack.Top();
	if ( menu ) {
		menu->ResetCVars( name );
		return;
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		menu->ResetCVars( name );
		return;
	}
}

void MenuManager::SaveCVars( const char *name ) {
	Menu *menu;

	menu = m_showMenuStack.Top();
	if ( menu ) {
		menu->CheckRestart();
		menu->SaveCVars( name );
		return;
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		menu->CheckRestart();
		menu->SaveCVars( name );
	}
}

MenuManager::MenuManager() {
	m_locked = false;
	m_controller = false;
}

MenuManager::~MenuManager() {
}

void MenuManager::PassEventToWidget( str name, Event *ev ) {
	Menu *menu;

	menu = m_showMenuStack.Top();
	if ( menu ) {
		menu->PassEventToWidget( name, *ev );
		return;
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		menu->PassEventToWidget( name, *ev );
	}
}

#pragma warning( push )
#pragma warning( disable : 4715 )
bool MenuManager::RestoreCVars( const char *name ) {
	Menu *menu;

	menu = m_showMenuStack.Top();
	if ( menu ) {
		return menu->ResetCVars( name );
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		return menu->RestoreCVars( name );
	}
	return false;
}
#pragma warning( pop )

void MenuManager::PopMenu( qboolean restore_cvars ) {
	Menu *menu;
	float delay;

	delay = 0;

	if ( m_locked ) {
		return;
	}

	menu = m_showMenuStack.Pop();
	if ( menu ) {
		if ( restore_cvars ) {
			menu->RestoreCVars( NULL );
		}

		delay = menu->GetMaxMotionTime();
		menu->ProcessEvent( new Event( "hidemenu" ) );
	} else {
		menu = m_pushMenuStack.Pop();
		if ( menu ) {
			if ( restore_cvars ) {
				menu->RestoreCVars( NULL );
			}

			delay = menu->GetMaxMotionTime();
			menu->ProcessEvent( new Event( "hidemenu" ) );
		}

		menu = m_pushMenuStack.Top();
		if ( menu ) {
			menu->PostEvent( new Event( "showmenu" ), delay );
		}

		Lock( NULL );
		PostEvent( EV_UnlockMenus, delay );
	}
}

void MenuManager::CheckRestart( void ) {
	Menu *menu;

	menu = m_showMenuStack.Top();
	if ( menu ) {
		menu->CheckRestart();
		return;
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		menu->CheckRestart();
	}
}

Menu *MenuManager::FindMenu( str name ) {
	Menu *menu;

	menu = FindMenu( name, m_controller );
	if ( !menu ) {
		menu = FindMenu( name, !m_controller );
	}

	return menu;
}

Menu *MenuManager::FindMenu( str name, bool controller ) {
	int   i;
	int   num;
	Menu *menu;

	num = m_menus.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		menu = m_menus.ObjectAt( i );
		if ( menu->m_controller == controller && !str::icmp( menu->m_name.c_str(), name.c_str() ) ) {
			return menu;
		}
	}

	return NULL;
}

Menu *MenuManager::SwapMenu( Menu *menu, bool visible ) {
	Menu *swap;

	swap = FindMenu( menu->m_name );
	if ( swap != menu ) {
		swap->SaveCVars( NULL );
		swap->CopyCVars( menu );
		if ( visible ) {
			menu->ForceHide();
			swap->ProcessEvent( new Event( "showmenu" ) );
		}
	}

	return swap;
}

bool MenuManager::SetController( bool controller ) {
	Stack<Menu *> menus;
	Menu         *menu;
	Menu         *top;

	if ( m_locked || m_controller == controller ) {
		return false;
	}

	m_controller = controller;

	while ( !m_showMenuStack.Empty() ) {
		menus.Push( m_showMenuStack.Pop() );
	}

	while ( !menus.Empty() ) {
		m_showMenuStack.Push( SwapMenu( menus.Pop(), true ) );
	}

	top = m_pushMenuStack.Top();
	while ( !m_pushMenuStack.Empty() ) {
		menus.Push( m_pushMenuStack.Pop() );
	}

	while ( !menus.Empty() ) {
		menu = menus.Pop();
		m_pushMenuStack.Push( SwapMenu( menu, menu == top ) );
	}

	return true;
}

int MenuManager::AddMenu( Menu *menu ) {
	return m_menus.AddObject( menu );
}

void MenuManager::DeleteMenu( Menu *menu ) {
	m_menus.RemoveObject( menu );
}

bool MenuManager::ForceMenu( str name ) {
	Menu  *menu;
	Menu  *current;
	Event *ev;

	menu = FindMenu( name );
	if ( !menu ) {
		uii.Printf( "Couldn't find menu %s\n", name.c_str() );
		return false;
	}

	current = m_pushMenuStack.Top();
	if ( current == menu ) {
		return false;
	}

	menu->SaveCVars( NULL );
	if ( current ) {
		current->ForceHide();
	}

	ev = new Event( "showmenu" );
	menu->ProcessEvent( ev );
	m_pushMenuStack.Push( menu );
	return true;
}

bool MenuManager::PushMenu( str name ) {
	Menu  *menu;
	Menu  *current;
	Event *ev;
	float  motiontime;
	float  menutime;

	motiontime = 0;
	if ( m_locked ) {
		return false;
	}

	menu = FindMenu( name );
	if ( !menu ) {
		uii.Printf( "Couldn't find menu %s\n", name.c_str() );
		return false;
	}

	current = m_pushMenuStack.Top();
	if ( current == menu ) {
		return false;
	}

	menu->SaveCVars( NULL );
	if ( current ) {
		motiontime = current->GetMaxMotionTime();
		ev = new Event( "hidemenu" );
		current->ProcessEvent( ev );
	}

	ev = new Event( "showmenu" );
	if ( motiontime != 0 ) {
		menu->PostEvent( ev, motiontime );
	} else {
		menu->ProcessEvent( ev );
	}

	menutime = menu->GetMaxMotionTime();
	Lock( NULL );
	PostEvent( EV_UnlockMenus, menutime + motiontime );
	m_pushMenuStack.Push( menu );
	return true;
}

bool MenuManager::ShowMenu( str name ) {
	Menu  *menu;
	Event *ev;
	float  menutime;

	if ( m_locked ) {
		return false;
	}

	menu = FindMenu( name );
	if ( !menu ) {
		uii.Printf( "Couldn't find menu %s\n", name.c_str() );
		return false;
	}

	menu->SaveCVars( NULL );
	ev = new Event( "showmenu" );
	menu->ProcessEvent( ev );
	menutime = menu->GetMaxMotionTime();
	Lock( NULL );
	PostEvent( EV_UnlockMenus, menutime );
	m_showMenuStack.Push( menu );
	return true;
}

void MenuManager::PushMenu( Event *ev ) {
	str name( ev->GetString( 1 ) );

	PushMenu( name );
}

void MenuManager::RealignMenus( void ) {
	int i;
	int num;

	num = m_menus.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		m_menus.ObjectAt( i )->RealignWidgets();
	}
}

bool MenuManager::ClearMenus( unsigned char force ) {
	Menu  *menu;
	Event *ev;
	float  motiontime;

	if ( m_locked && !force ) {
		return false;
	}

	menu = m_pushMenuStack.Top();
	if ( menu ) {
		motiontime = menu->GetMaxMotionTime();
		while ( !m_pushMenuStack.Empty() ) {
			menu = m_pushMenuStack.Pop();
			if ( force ) {
				menu->CancelEventsOfType( EV_ShowMenu );
				menu->ForceHide();
			} else {
				ev = new Event( "hidemenu" );
				menu->ProcessEvent( ev );
			}
		}

		if ( !force ) {
			Lock( NULL );
			PostEvent( EV_UnlockMenus, motiontime );
		}
	}

	return true;
}

CLASS_DECLARATION( Listener, MenuManager, NULL ) {
	{ &EV_PushMenu, &MenuManager::PushMenu },
	{ &EV_LockMenus, &MenuManager::Lock },
	{ &EV_UnlockMenus, &MenuManager::Unlock },
	{ NULL, NULL }
};

CLASS_DECLARATION( Listener, Menu, NULL ) {
	{ &EV_HideMenu, &Menu::HideMenu },
	{ &EV_ShowMenu, &Menu::ShowMenu },
	{ NULL, NULL }
};

void MenuManager::Unlock( Event *ev ) {
	m_locked = false;
}
