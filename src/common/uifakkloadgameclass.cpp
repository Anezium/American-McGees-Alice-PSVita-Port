#include "uifakkloadgameclass.h"
#include "keycodes.h"
#include "uiwindowmanager.h"
#include <locale.h>
#include "uiwidget3d.h"
#include "cl_ui.h"
extern "C" {
#include "client.h"
}

Event EV_FAKKLoadGame_LoadGame
	(
	"loadgame",
	EV_DEFAULT,
	NULL,
	NULL,
	"Load the currently selected game"
	);
Event EV_FAKKLoadGame_RemoveGame( "removegame", EV_DEFAULT, NULL, NULL, "Delete the currently selected game" );
Event EV_FAKKLoadGame_CheckErrorState( "CheckErrorState", EV_DEFAULT, NULL, NULL, "Save the currently selected game" );
Event EV_FAKKLoadGame_SaveGame( "savegame", EV_DEFAULT, NULL, NULL, "Save the currently selected game" );
Event EV_FAKKLoadGame_NextPage( "nextpage", EV_DEFAULT, NULL, NULL, "Scrolls to next page of saved games" );
Event EV_FAKKLoadGame_PrevPage( "prevpage", EV_DEFAULT, NULL, NULL, "Scrolls to previous page of saved games" );
Event EV_FAKKLoadGame_ResetPage( "resetpage", EV_DEFAULT, NULL, NULL, "Scrolls to specified page of saved games" );
Event EV_FAKKLoadGame_SelectTab( "selecttab", EV_DEFAULT, "i", "tab", "Selects a particular savegame slot" );

Event EV_FAKKLoadGame_RefreshTab( "refreshtab", EV_DEFAULT, NULL, NULL, "Refresh info display for selected tab" );

UIFAKKLoadGameClass::~UIFAKKLoadGameClass() {
}

void UIFAKKLoadGameClass::setMaterial( UIReggedMaterial *shader ) {
	m_material = shader;
}

void UIFAKKLoadGameClass::setStaticShader( int index, const char *name ) {
	m_staticShaderIndex = index;
	m_staticShaderName = name;
}

int UIFAKKLoadGameClass::getStaticShaderIndex( void ) {
	return m_staticShaderIndex;
}

static const char *month_names[12] = {
	"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

int SaveDateToSeconds( const char *date ) {
	int i;
	int month;
	int year;
	int day;
	int hour;
	int minute;
	int second;

	if ( !date ) {
		return 0;
	}

	month = 0;
	year = atoi( date + 20 ) - 1970;
	for ( i = 0; i < 12; i++ ) {
		if ( strstr( date, month_names[i] ) ) {
			month = i;
		}
	}

	if ( date[8] == ' ' ) {
		day = 0;
	} else {
		day = ( date[8] - '0' ) * 10;
	}

	day += date[9] - '0';
	hour = ( date[11] - '0' ) * 10 + ( date[12] - '0' );
	minute = ( date[14] - '0' ) * 10 + ( date[15] - '0' );
	second = ( date[17] - '0' ) * 10 + ( date[18] - '0' );
	return ( ( ( ( ( year * 12 + month ) * 31 + day ) * 24 + hour ) * 60 + minute ) * 60 + second );
}

void UIFAKKLoadGameClass::SaveGame( Event *ev ) {
	UIWidget *sibling;

	Cbuf_ExecuteText( EXEC_NOW, "savegame" );
	if ( savegame_result == SAVE_OK ) {
		SetupFiles();
		SelectLastGame();
		UI_ForceMenuOff( qtrue );
		return;
	}

	if ( savegame_result == SAVE_NOSPACE ) {
		sibling = findSibling( str( "MsgBackground" ) );
		if ( sibling ) {
			sibling->Enable();
		}

		sibling = findSibling( str( "DiskFull" ) );
		if ( sibling ) {
			sibling->Enable();
		}
	}

	savegame_result = SAVE_OK;
}

int UIFAKKLoadGameClass::KeyEvent( int key, int time ) {
	UIWidget *widget;

	if ( key == K_DEL ) {
		RemoveGame( NULL );
		return 1;
	}

	if ( key == K_ENTER ) {
		widget = getParent()->getFirstChild();
		while ( widget ) {
			if ( !strcmp( widget->m_groupId.c_str(), "delete_group" ) ) {
				break;
			}

			widget = widget->getNextSibling();
		}

		if ( widget && widget->isEnabled() && widget->IsVisible() ) {
			uii.Cbuf_AddText( "widgetcommand LoadSaveList removegame; widgetcommand LoadSaveList disablegroup delete_group\n" );
		} else {
			LoadGame( NULL );
		}

		return 1;
	}

	if ( key == K_JOY16 ) {
		SaveGame( NULL );
		return 1;
	}

	if ( key == K_JOY13 ) {
		uii.Cbuf_AddText( "widgetcommand LoadSaveList enablegroup delete_group \n" );
		return 1;
	}

	if ( key == K_UPARROW ) {
		m_selectedTab -= 2;
		if ( m_selectedTab < 0 ) {
			m_selectedTab += 6;
		}

		SelectTab( m_selectedTab );
		return 1;
	}

	if ( key == K_DOWNARROW ) {
		m_selectedTab = ( m_selectedTab + 2 ) % 6;
		SelectTab( m_selectedTab );
		return 1;
	}

	if ( key == K_LEFTARROW || key == K_RIGHTARROW ) {
		if ( m_selectedTab % 2 ) {
			m_selectedTab--;
		} else {
			m_selectedTab++;
		}

		SelectTab( m_selectedTab );
		return 1;
	}

	if ( key == K_JOY9 || key == K_JOY11 ) {
		PrevPage( NULL );
		return 1;
	}

	if ( key == K_JOY10 || key == K_JOY12 ) {
		NextPage( NULL );
		return 1;
	}

	return UIListBase::KeyEvent( key, time );
}

void UIFAKKLoadGameClass::UpdateUIElement( void ) {
	float width;

	RemoveAllColumns();
	width = getClientFrame().size.width;
	AddColumn( str( "Location" ), 0, (int)( width * 0.4f ), false, false );
	AddColumn( str( "Elapased Time" ), 1, (int)( width * 0.2f ), true, false );
	AddColumn( str( "Date & Time" ), 2, (int)( width * 0.4f ), true, false );
	uWinMan.ActivateControl( this );
	SetupFiles();
}

UIFAKKLoadGameClass::UIFAKKLoadGameClass() {
	m_selectedTab = 0;
	m_page = 0;
	m_lastNumItems = -1;
	setBackgroundColor( UWhite, true );
	Connect( this, EV_UIListBase_ItemDoubleClicked, EV_UIListBase_ItemDoubleClicked );
	Connect( this, EV_UIListBase_ItemSelected, EV_UIListBase_ItemSelected );
	AllowActivate( true );
}

CLASS_DECLARATION( UIListCtrl, UIFAKKLoadGameClass, NULL ) {
	{ &EV_UIListBase_ItemSelected, &UIFAKKLoadGameClass::SelectGame },
	{ &EV_UIListBase_ItemDoubleClicked, &UIFAKKLoadGameClass::LoadGame },
	{ &EV_FAKKLoadGame_RemoveGame, &UIFAKKLoadGameClass::RemoveGame },
	{ &EV_FAKKLoadGame_LoadGame, &UIFAKKLoadGameClass::LoadGame },
	{ &EV_FAKKLoadGame_SaveGame, &UIFAKKLoadGameClass::SaveGame },
	{ &EV_FAKKLoadGame_NextPage, &UIFAKKLoadGameClass::NextPage },
	{ &EV_FAKKLoadGame_PrevPage, &UIFAKKLoadGameClass::PrevPage },
	{ &EV_FAKKLoadGame_ResetPage, &UIFAKKLoadGameClass::ResetPage },
	{ &EV_FAKKLoadGame_SelectTab, &UIFAKKLoadGameClass::SelectTabEvent },
	{ &EV_FAKKLoadGame_RefreshTab, &UIFAKKLoadGameClass::RefreshTab },
	{ &EV_FAKKLoadGame_CheckErrorState, &UIFAKKLoadGameClass::CheckErrorState },
	{ NULL, NULL }
};
void UIFAKKLoadGameClass::SelectLastGame( void ) {
	if ( getNumItems() > 0 ) {
		m_page = ( getNumItems() - 1 ) / 6;
		m_selectedTab = ( getNumItems() - 1 ) % 6;
	}
}

FAKKLoadGameItem::FAKKLoadGameItem( str item0, str item1, str item2, str item3 ) {
	m_strings[0] = item0;
	m_strings[1] = item1;
	m_strings[2] = item2;
	m_strings[3] = item3;
}

int FAKKLoadGameItem::getListItemValue( int index ) {
	return atol( m_strings[index].c_str() );
}

void FAKKLoadGameItem::DrawListItem( int index, const UIRect2D &drawRect, bool selected ) {
}


str FAKKLoadGameItem::getListItemString( int index ) {
	str         result;
#ifndef ALICE_VITA
	str         timestring;
#endif
	int         seconds;
	int         hours;
	int         minutes;
	int         hmsec;
	time_t      t;
#ifndef ALICE_VITA
	const char *oldlocale;
	const char *newlocale;
	int         len;
	int         i;
#endif
	char        buffer[128];

	switch ( index ) {
	case 0:
	case 3:
		result = m_strings[index];
		break;

	case 1:
		seconds = atol( m_strings[1].c_str() );
		hours = seconds / 3600;
		result += str( hours );
		result += ":";
		seconds -= hours * 3600;
		minutes = seconds / 60;
		if ( minutes > 9 ) {
			result += str( minutes );
		} else {
			result += "0";
			result += str( minutes );
		}
		result += ":";
		hmsec = seconds % 60;
		if ( hmsec > 9 ) {
			result += str( hmsec );
		} else {
			result += "0";
			result += str( hmsec );
		}
		break;

	case 2:
		t = (unsigned int)atol( m_strings[2].c_str() );
#ifdef ALICE_VITA
		{
			// Newlib has no Windows language locales. Some emulated RTCs
			// also return an epoch date for a valid contemporary save.
			struct tm local, utc;
			if ( gmtime_r( &t, &utc ) ) {
				bool valid = localtime_r( &t, &local ) &&
				             abs( local.tm_year - utc.tm_year ) <= 1;
				if ( strftime( buffer, sizeof( buffer ), valid ? "%Y-%m-%d %H:%M" : "%Y-%m-%d %H:%M UTC",
				              valid ? &local : &utc ) ) {
					result = buffer;
				}
			}
		}
#else
		oldlocale = setlocale( LC_TIME, NULL );
		Com_Printf( "DEFAULT TIME LOCALE: %s \n", oldlocale );
		switch ( g_eLanguage ) {
		case LANGUAGE_GERMAN:
			newlocale = setlocale( LC_TIME, "deu" );
			break;

		case LANGUAGE_FRENCH:
			newlocale = setlocale( LC_TIME, "fra" );
			break;

		case LANGUAGE_SPANISH:
			newlocale = setlocale( LC_TIME, "esn" );
			break;

		default:
			newlocale = setlocale( LC_TIME, "english" );
			break;
		}

		timestring = newlocale;
		Com_Printf( "TIME LOCALE SET TO: %s \n", timestring );
		strftime( buffer, sizeof( buffer ), "%c", localtime( &t ) );
		timestring = buffer;
		setlocale( LC_TIME, oldlocale );
		Com_Printf( "TIME LOCALE RESET TO: %s \n", oldlocale );
		if ( timestring.length() > 1 ) {
			len = timestring.length();
			if ( timestring[len - 1] == '\n' ) {
				timestring[timestring.length() - 1] = 0;
			}

			for ( i = 0; i < timestring.length(); i++ ) {
				if ( timestring[i] == '\t' ) {
					timestring[i] = ' ';
				}
			}

			result = timestring;
		}
#endif
		break;
	}

	return result;
}

void UIFAKKLoadGameClass::CheckErrorState( Event *ev ) {
	UIWidget *sibling;

	if ( savegame_result != SAVE_OK ) {
		if ( savegame_result == SAVE_NOSPACE ) {
			sibling = findSibling( str( "MsgBackground" ) );
			if ( sibling ) {
				sibling->Enable();
			}

			sibling = findSibling( str( "DiskFull" ) );
			if ( sibling ) {
				sibling->Enable();
			}
		}

		savegame_result = SAVE_OK;
	}
}

void UIFAKKLoadGameClass::SelectGame( Event *ev ) {
	str         shotbase( "LoadSaveShot" );
	str         shotname;
	str         buttonbase( "LoadButton" );
	str         buttonname;
	str         datestr;
	str         mapstr;
	int         items;
	int         first;
	int         tab;
	int         index;
	const char *filename;
	const char *mapname;
	UIWidget   *widget;
	UIWidget   *button;

	items = getNumItems();
	if ( m_lastNumItems != items ) {
		SelectLastGame();
		m_lastNumItems = items;
	}

	first = 6 * m_page;
	widget = findSibling( str( "PageNum" ) );
	if ( widget ) {
		widget->setTitle( va( "%i", m_page + 1 ) );
	}

	for ( tab = 1; tab <= 6; tab++ ) {
		index = first + tab;
		shotname = shotbase + tab;
		buttonname = buttonbase + tab;
		if ( getNumItems() <= 0 || index > getNumItems() ) {
			filename = "ui/load/bigDefault.tga";
		} else {
			str name = GetItem( index )->getListItemString( 3 );

			filename = Com_GetArchiveFileName( name.c_str(), SAVEGAME_IMAGE_EXTENSION );
		}

		widget = findSibling( shotname );
		if ( widget ) {
			( (UIFAKKLoadGameClass *)widget )->m_staticShaderName = filename;
		}

		button = findSibling( buttonname );
		if ( tab != m_selectedTab + 1 ) {
			if ( button ) {
				button->m_material = uWinMan.RegisterShader( "ui/load/pushbtn_med" );
			}
		} else {
			if ( button ) {
				button->m_material = uWinMan.RegisterShader( "ui/load/pushbtn_med_lit" );
			}

			widget = findSibling( str( "BigSaveShot" ) );
			if ( widget ) {
				( (UIFAKKLoadGameClass *)widget )->m_staticShaderName = filename;
			}

			if ( getNumItems() <= 0 || index > getNumItems() ) {
				mapstr = Loc_GetString( 44 );
			} else {
				mapstr = GetItem( index )->getListItemString( 0 );
			}

			mapname = uii.GetMapLongName( mapstr.c_str() );
			widget = findSibling( str( "MapName" ) );
			if ( widget ) {
				if ( mapname ) {
					widget->setTitle( mapname );
				} else {
					widget->setTitle( mapstr );
				}
			}

			if ( getNumItems() <= 0 || index > getNumItems() ) {
				datestr = "";
			} else {
				datestr = GetItem( index )->getListItemString( 2 );
			}

			widget = findSibling( str( "DateTime" ) );
			if ( widget ) {
				widget->setTitle( datestr );
			}
		}
	}

	if ( savegame_result == SAVE_OK ) {
		widget = findSibling( str( "MsgBackground" ) );
		if ( widget ) {
			widget->Disable();
		}

		widget = findSibling( str( "DiskFull" ) );
		if ( widget ) {
			widget->Disable();
		}
	}
}

void UIFAKKLoadGameClass::LoadGame( Event *ev ) {
	char command[MAX_OSPATH];
	int  index;

	if ( getNumItems() ) {
		index = m_selectedTab + 6 * m_page + 1;
		if ( ( index > 0 ) && ( index <= getNumItems() ) ) {
			str name = GetItem( index )->getListItemString( 3 );

			Com_sprintf( command, sizeof( command ), "loadgame \"%s\"\n", name.c_str() );
			Cbuf_AddText( command );
			S_StopAllSounds( qfalse );
		}
	}
}

void UIFAKKLoadGameClass::SelectTab( int value ) {
	m_selectedTab = value;
	SelectGame( NULL );
}

void UIFAKKLoadGameClass::NextPage( Event *ev ) {
	int first;

	first = 6 * m_page + 7;
	if ( first <= getNumItems() ) {
		m_page++;
		SelectGame( ev );
	}
}

void UIFAKKLoadGameClass::PrevPage( Event *ev ) {
	if ( m_page > 0 ) {
		m_page--;
		SelectGame( ev );
	}
}

void UIFAKKLoadGameClass::ResetPage( Event *ev ) {
	SelectGame( ev );
}

void UIFAKKLoadGameClass::SetupFiles( void ) {
	char       **files;
	int          numFiles;
	int          i;
	fileHandle_t f;
	const char  *path;

	path = Com_GetArchiveFileName( "*", SAVEGAME_SERVER_EXTENSION );
	DeleteAllItems();
	files = FS_ListFiles( path, "", &numFiles );

	for ( i = 0; i < numFiles; i++ ) {
		str              filename;
		str              date;
		str              number;
		savegamestruct_t save;

		filename = str( SAVEGAME_DIRECTORY ) + str( "/" ) + str( files[i] );
		FS_FOpenFileRead( filename.c_str(), &f, qfalse, qtrue );
		if ( !f ) {
			continue;
		}

		if ( FS_Read( &save, sizeof( save ), f ) != (int)sizeof( save ) ) {
			FS_FCloseFile( f );
			continue;
		}
		FS_FCloseFile( f );

		save.mapName[sizeof( save.mapName ) - 1] = 0;
		save.saveName[sizeof( save.saveName ) - 1] = 0;
		if ( Q_stricmp( Com_GetArchiveFileName( save.saveName, SAVEGAME_SERVER_EXTENSION ), filename.c_str() ) ) {
			continue;
		}

		date = str( save.serverTime / 1000 );
		number = str( save.time );

		if ( Q_stricmp( save.saveName, "quicksave" ) ) {
			AddItem( new FAKKLoadGameItem( str( save.mapName ), date, number, str( save.saveName ) ) );
		}
	}

	FS_FreeFileList( files );
	SortByColumn( 2 );
	SelectGame( NULL );
}

void UIFAKKLoadGameClass::RemoveGame( Event *ev ) {
	int index;

	if ( getNumItems() ) {
		index = m_selectedTab + 6 * m_page + 1;
		if ( ( index > 0 ) && ( index <= getNumItems() ) ) {
			str name = GetItem( index )->getListItemString( 3 );

			Com_WipeSavegame( name.c_str() );
			if ( index < getNumItems() ) {
				m_lastNumItems = getNumItems() - 1;
			}
			SetupFiles();
		}
	}
}

void UIFAKKLoadGameClass::SelectTabEvent( Event *ev ) {
	SelectTab( ev->GetInteger( 1 ) - 1 );
}

int FAKKLoadGameItem::getListItemType( int index ) {
	return 0;
}

void UIFAKKLoadGameClass::RefreshTab( Event *ev ) {
	SelectGame( NULL );
}
