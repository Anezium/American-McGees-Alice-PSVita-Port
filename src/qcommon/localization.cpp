#include "q_shared.h"
#include "qcommon.h"
#ifdef ALICE_VITA
#include "loc.h"
#include "loc_archive.h"
#endif

#define MAX_LOCALIZED_STRINGS	45

typedef struct
{
	const char *text[MAX_LANGUAGES];
} localizedString_t;

const char *languagePaks[] = {
	NULL,
	"loc/base_g.pk3",
	"loc/base_f.pk3",
	"loc/base_s.pk3"
};

const char *languageDirs[] = {
	"loc/INT",
	"loc/DEU",
	"loc/FRA",
	"loc/ESN"
};

const char *languageNames[] = {
	"INT",
	"DEU",
	"FRA",
	"ESN"
};

localizedString_t localizedStrings[MAX_LOCALIZED_STRINGS];

int g_eLanguage;

void Str_Init( void );

#ifdef ALICE_VITA
static VitaLocPack s_vitaPacks[VITA_LOC_MAX_PACKS];
static int         s_vitaPackCount = 0;
static int         s_vitaActivePack = -1;
static char        s_vitaActivePakRel[160];

void Loc_ScanPacks( const char *basepath ) {
	s_vitaPackCount = 0;
	if ( !basepath || !basepath[0] ) {
		return;
	}
	char locDir[MAX_OSPATH];
	Com_sprintf( locDir, sizeof( locDir ), "%s/%s/loc", basepath, BASEGAME );
	int numFiles = 0;
	char **files = Sys_ListFiles( locDir, ".pk3", &numFiles );
	if ( !files ) {
		return;
	}
	for ( int i = 0; i < numFiles && s_vitaPackCount < VITA_LOC_MAX_PACKS; i++ ) {
		VitaLocPack pack;
		if ( !vita_loc_classify( files[i], &pack ) ) {
			continue;
		}
		char fullPath[MAX_OSPATH];
		Com_sprintf( fullPath, sizeof( fullPath ), "%s/%s", locDir, files[i] );
		VitaZipStatus zst = ( pack.sys_lang_mask & VITA_SYS_BIT( VITA_SYS_LANG_ITALIAN ) )
		    ? vita_loc_check_zip_all_entries( fullPath )
		    : vita_loc_check_zip_file( fullPath );
		if ( zst != VITA_ZIP_OK ) {
			Com_Printf( "VITA: skipping %s language pack %s\n",
			            zst == VITA_ZIP_IO_ERROR ? "unreadable" : "invalid", files[i] );
			continue;
		}
		s_vitaPacks[s_vitaPackCount++] = pack;
	}
	Sys_FreeFileList( files );
	vita_loc_sort_packs( s_vitaPacks, s_vitaPackCount );
}

qboolean Loc_InstallBundledPacks( const char *basepath ) {
	if ( !basepath || !basepath[0] ) {
		return qfalse;
	}
	if ( vita_loc_has_sys_lang( s_vitaPacks, s_vitaPackCount, VITA_SYS_LANG_ITALIAN ) ) {
		return qfalse;
	}
	char locDir[MAX_OSPATH];
	int n = snprintf( locDir, sizeof( locDir ), "%s/%s/loc", basepath, BASEGAME );
	if ( n <= 0 || (size_t)n >= sizeof( locDir ) ) {
		return qfalse;
	}
	size_t len = 0;
	unsigned char *buf = vita_loc_read_zip_member(
	    "app0:base/pak9_vita_ui.pk3", "vita_bundled/pak5_italiano.pk3", &len );
	if ( !buf || len < 22 ) {
		free( buf );
		Com_Printf( "VITA: bundled Italian subtitles unavailable or failed CRC check\n" );
		return qfalse;
	}
	Sys_Mkdir( locDir );
	VitaLocInstallOps ops;
	memset( &ops, 0, sizeof( ops ) );
	ops.check_zip = vita_loc_check_zip_all_entries;
	ops.verify_staged = vita_loc_verify_italian_archive;
	int installed = vita_loc_install_pack_bytes_ex(
	    locDir, "pak5_italiano.pk3", buf, len, &ops );
	free( buf );
	if ( installed ) {
		Com_Printf( "VITA: installed bundled Italian subtitles (%u bytes) to %s/pak5_italiano.pk3\n",
		            (unsigned)len, locDir );
		return qtrue;
	}
	Com_Printf( "VITA: skipped or failed installing bundled Italian subtitles to %s/pak5_italiano.pk3\n",
	            locDir );
	return qfalse;
}

int Loc_GetPackCount( void ) {
	return s_vitaPackCount;
}

const char *Loc_GetPackFilename( int index ) {
	if ( index < 0 || index >= s_vitaPackCount ) {
		return "";
	}
	return s_vitaPacks[index].filename;
}

const char *Loc_GetPackLabel( int index ) {
	if ( index < 0 || index >= s_vitaPackCount ) {
		return "";
	}
	return s_vitaPacks[index].label;
}

qboolean Loc_ApplyVitaLanguage( const char *choice, int sysLang ) {
	int prevLang = g_eLanguage;
	int prevPack = s_vitaActivePack;
	int idx = vita_loc_resolve( choice, sysLang, s_vitaPacks, s_vitaPackCount );
	s_vitaActivePack = idx;
	if ( idx >= 0 ) {
		g_eLanguage = s_vitaPacks[idx].ui_lang;
		Com_sprintf( s_vitaActivePakRel, sizeof( s_vitaActivePakRel ), "loc/%s", s_vitaPacks[idx].filename );
	} else {
		g_eLanguage = LANGUAGE_ENGLISH;
		s_vitaActivePakRel[0] = '\0';
	}
	return ( g_eLanguage != prevLang || s_vitaActivePack != prevPack ) ? qtrue : qfalse;
}

int Loc_GetTextEncoding( void ) {
	if ( s_vitaActivePack >= 0 && s_vitaActivePack < s_vitaPackCount ) {
		return (int)s_vitaPacks[s_vitaActivePack].encoding;
	}
	return (int)VITA_LOC_ENC_WIN1252;
}

const char *Loc_GetActivePackFilename( void ) {
	if ( s_vitaActivePack >= 0 && s_vitaActivePack < s_vitaPackCount ) {
		return s_vitaPacks[s_vitaActivePack].filename;
	}
	return "";
}

const char *Loc_GetAutoLabel( void ) {
	switch ( g_eLanguage ) {
	case LANGUAGE_FRENCH:  return "Auto (Syst\xe8me)";
	case LANGUAGE_GERMAN:  return "Auto (System)";
	case LANGUAGE_SPANISH: return "Auto (Sistema)";
	default:               return "Auto (System)";
	}
}

const char *Loc_GetRestartNotice( void ) {
	switch ( g_eLanguage ) {
	case LANGUAGE_FRENCH:
		return "Langue enregistr\xe9" "e.\nRed\xe9marrez le jeu pour appliquer.";
	case LANGUAGE_GERMAN:
		return "Sprache gespeichert.\nStarte das Spiel neu zum Anwenden.";
	case LANGUAGE_SPANISH:
		return "Idioma guardado.\nReinicia el juego para aplicarlo.";
	default:
		return "Language saved.\nRestart the game to apply.";
	}
}

qboolean Loc_PreviewChoiceChanged( const char *choice, int sysLang ) {
	int idx = vita_loc_resolve( choice, sysLang, s_vitaPacks, s_vitaPackCount );
	return ( idx != s_vitaActivePack ) ? qtrue : qfalse;
}
#endif

const char *Loc_GetLanguagePak( void ) {
#ifdef ALICE_VITA
	if ( s_vitaActivePack >= 0 && s_vitaActivePakRel[0] ) {
		return s_vitaActivePakRel;
	}
	return NULL;
#else
	return languagePaks[g_eLanguage];
#endif
}

const char *Loc_GetLanguageDir( void ) {
	return languageDirs[g_eLanguage];
}

const char *Loc_GetLanguageName( void ) {
	return languageNames[g_eLanguage];
}

qboolean Loc_SetLanguage( const char *name ) {
	int i;

	for ( i = 0; i < MAX_LANGUAGES; i++ ) {
		if ( i != g_eLanguage && !Q_stricmp( name, languageNames[i] ) ) {
			g_eLanguage = i;
			return qtrue;
		}
	}

	return qfalse;
}

const char *Loc_GetString( unsigned int index ) {
	if ( index <= MAX_LOCALIZED_STRINGS - 1 ) {
		return localizedStrings[index].text[g_eLanguage];
	}

	return "INVALID LOCALIZED TEXT";
}

void Loc_SetString( int index, const char *french, const char *german, const char *spanish, const char *english ) {
	localizedStrings[index].text[LANGUAGE_FRENCH] = french;
	localizedStrings[index].text[LANGUAGE_GERMAN] = german;
	localizedStrings[index].text[LANGUAGE_SPANISH] = spanish;
	localizedStrings[index].text[LANGUAGE_ENGLISH] = english;
}

void Loc_InitStrings( void ) {
	Loc_SetString( 6,
		"Un fichier de sauvegarde (ou plus) est endommagé et ne peut être chargé.",
		"Mindestens ein Spielstand ist beschädigt und kann nicht geladen werden.",
		"Al menos una partida guardada está dañada y no se puede cargar.",
		"One or more save games is corrupt and cannot be loaded." );
	Loc_SetString( 7,
		"Erreur\240: %d\240KB d'espace libre requis. Voulez-vous effacer des données\240?",
		"Fehler. %d KB freier Speicherplatz benötigt. Gespeicherte Daten löschen?",
		"Error. Se necesitan %d KB de espacio libre. ¿Quieres borrar datos guardados?",
		"Error %d KB free space required. Would you like to delete save data?" );
	Loc_SetString( 38,
		"Sauvegarde...",
		"Speichern...",
		"Guardando...",
		"Saving..." );
	Loc_SetString( 39,
		"Chargement.",
		"Lädt",
		"Cargando",
		"Loading" );
	Loc_SetString( 40,
		"Suppression.",
		"Löscht",
		"Borrando",
		"Deleting" );
	Loc_SetString( 23,
		"Une erreur est survenue lors de la suppression.",
		"Fehler beim Löschvorgang",
		"Se ha producido un error al borrar",
		"An error occurred while deleting" );
	Loc_SetString( 8,
		"Attention\240: débuter une nouvelle partie écrasera la sauvegarde automatique existante. Continuer\240?",
		"Achtung: Das Anlegen eines neuen Spiels überschreibt den automatisch gespeicherten Spielstand. Fortfahren?",
		"Atención: Si empiezas una partida nueva, se sobrescribirá el archivo de guardado automático existente. ¿Quieres continuar?",
		"Warning: \nStarting a new game will overwrite the existing autosave. \nProceed?" );
	Loc_SetString( 9,
		"Attention\240: débuter une nouvelle partie écrasera la sauvegarde automatique existante. La progression non sauvegardée sera perdue. Continuer\240?",
		"Achtung: Das Anlegen eines neuen Spiels überschreibt den automatisch gespeicherten Spielstand, und nicht gespeicherte Fortschritte gehen verloren. Fortfahren?",
		"Atención: Si empiezas una partida nueva, se sobrescribirá el archivo de guardado automático existente y se perderán todos los progresos no guardados. ¿Quieres continuar?",
		"Warning: \nStarting a new game will overwrite the existing autosave, and you will lose any unsaved progress. \nProceed?" );
	Loc_SetString( 10,
		"Attention\240: débuter une nouvelle partie entraînera la perte de la progression non sauvegardée. Continuer\240?",
		"Achtung: Durch das Anlegen eines neuen Spiels gehen nicht gespeicherte Fortschritte verloren. Fortfahren?",
		"Atención: Si empiezas una partida nueva, se perderán todos los progresos no guardados. ¿Quieres continuar?",
		"Warning: \nStarting a new game will lose any unsaved progress. \nProceed?" );
	Loc_SetString( 11,
		"Avertissement\240: ce jeu sauvegarde automatiquement à divers endroits. N'éteignez pas le système lorsque cette icône apparaît.",
		"Achtung: Dieses Spiel speichert an verschiedenen Punkten automatisch. System nicht ausschalten, wenn dieses Symbol erscheint.",
		"Atención: Este juego emplea el guardado automático en varios puntos del mismo. No apagues el sistema cuando aparezca este icono.",
		"Warning: \nThis game autosaves at various points. Do not power off the system when this icon appears." );
	Loc_SetString( 12,
		"Le chargement entraînera la perte de la progression non sauvegardée. Continuer\240?",
		"Durch das Laden gehen nicht gespeicherte Fortschritte verloren. Fortfahren?",
		"Al cargar se perderán todos los progresos no guardados. ¿Quieres continuar?",
		"Loading will cause you to lose any unsaved progress. \nProceed?" );
	Loc_SetString( 28,
		"La progression non sauvegardée sera perdue. Continuer\240?",
		"Nicht gespeicherte Fortschritte gehen verloren. Fortfahren?",
		"Se perderán todos los progresos no guardados. ¿Quieres continuar?",
		"Quiting will cause you to lose any unsaved progress. \nProceed?" );
	Loc_SetString( 15,
		"Cela écrasera la sauvegarde existante. Continuer\240?",
		"Damit wird der vorhandene Spielstand überschrieben. Fortfahren?",
		"Se sobrescribirá el archivo guardado existente. ¿Quieres continuar?",
		"This will overwrite the existing save. \nProceed?" );
	Loc_SetString( 24,
		"Le périphérique sélectionné contient des données de sauvegarde. Ces données seront écrasées si ce périphérique est sélectionné. Veux-tu vraiment continuer\240?",
		"Die ausgewählte Speichereinheit enthält gespeicherte Daten. Bei Benutzung werden diese gespeicherten Daten gelöscht. Fortfahren?",
		"El dispositivo seleccionado contiene datos guardados. Si se selecciona, se sobrescribirán los datos guardados. ¿Seguro que quieres continuar?",
		"The selected device has save data on it. Selecting it will cause your saved data to be overwritten. Are you sure you want to continue?" );
	Loc_SetString( 17,
		"Cet emplacement est réservé à la sauvegarde automatique. Veuillez choisir un autre emplacement pour créer une nouvelle sauvegarde.",
		"Dieser Speicherplatz ist nur für automatisch gespeicherte Spielstände. Wähle bitte einen anderen Speicherplatz, um einen neuen Spielstand zu erstellen.",
		"Esta ranura está reservada para el guardado automático. Elige otra ranura para crear un nuevo archivo guardado.",
		"This slot is restricted to the autosave. \nPlease choose a different slot to create a new save." );
	Loc_SetString( 18,
		"Vous ne pouvez sauvegarder qu'en cours de jeu.",
		"Du kannst nur während des Spielens speichern.",
		"Para poder guardar, debes estar jugando una partida.",
		"You must be in a game to save." );
	Loc_SetString( 19,
		"Vous ne pouvez pas sauvegarder en état de mort.",
		"Du kannst nicht speichern, wenn du tot bist.",
		"No puedes guardar si has muerto",
		"You can't save when dead" );
	Loc_SetString( 20,
		"Vous devez vous connecter pour sauvegarder.",
		"Du musst angemeldet sein, um zu speichern.",
		"Para poder guardar, debes haber iniciado sesión.",
		"You must be signed in to save." );
	Loc_SetString( 27,
		"CHOOSE_DEVICE_ERROR_SIGNIN",
		"CHOOSE_DEVICE_ERROR_SIGNIN",
		"CHOOSE_DEVICE_ERROR_SIGNIN",
		"You must be signed in to change the storage device." );
	Loc_SetString( 26,
		"Vous devez vous connecter avec un profil qui ne soit pas invité pour jouer à ce jeu.",
		"Du musst mit einem anderen Spielerprofil (kein Gast) angemeldet sein um dieses Spiel zu spielen.",
		"Debes iniciar sesión con un perfil que no sea de invitado para jugar a este juego.",
		"You must sign-in to a non-guest profile to play this game." );
	Loc_SetString( 29,
		"Vous n'êtes pas connecté(e). Vous ne pourrez pas sauvegarder.",
		"Du bist nicht angemeldet. Solange du nicht angemeldet bist, kannst du das Spiel nicht speichern.",
		"No has iniciado sesión. No podrás guardar el juego hasta que no inicies sesión.",
		"You are not signed in. \nYou will be unable to save the game while signed out." );
	Loc_SetString( 30,
		"Vous n'avez pas sélectionné de périphérique de stockage. Vous devez en sélectionner un pour sauvegarder votre progression. Vous pouvez le faire depuis le menu Gestion partie.",
		"Es wurde keine Speichereinheit ausgewählt. Speichern und Laden ist deaktiviert bis eine gültige Einheit ausgewählt wurde. Du kannst im Laden/Speichern-Menü eine Speichereinheit auswählen.",
		"No se ha seleccionado ningún dispositivo de almacenamiento. No se podrá guardar ni cargar hasta que no se seleccione un dispositivo de almacenamiento válido. Puedes seleccionar uno en el menú Cargar-Guardar.",
		"No Storage Device was chosen. Saving and Loading will not occur until a valid storage device is chosen. You can select a storage device from the Load-Save menu." );
	Loc_SetString( 33,
		"Une erreur est survenue lors de l'énumération des parties sauvegardées. Aucune partie n'a été chargée.",
		"Beim Versuch Spielstände zu lesen, ist ein Fehler aufgetreten. Es wurden keine Spielstände geladen.",
		"Se ha producido un error al intentar enumerar los juegos guardados. No se ha cargado ningún juego guardado.",
		"An error occurred while trying to enumerate save games. No save games have been loaded." );
	Loc_SetString( 34,
		"Une erreur est survenue lors de la recherche des parties sauvegardées. Aucune partie n'a été chargée.",
		"Beim Listen der Spielstände ist ein Fehler aufgetreten. Es wurden keine Spielstände geladen.",
		"Se ha producido un error al intentar enumerar las partidas guardadas. No se ha cargado ninguna partida guardada.",
		"An error occurred while trying to enumerate save games. Configuration and save games have not been loaded." );
	Loc_SetString( 43,
		"Veuillez patienter.",
		"Bitte warten",
		"Por favor, espera",
		"Please Wait" );
	Loc_SetString( 31,
		"Le périphérique de stockage sélectionné n'est plus disponible, veuillez en choisir un autre.",
		"Die zuvor ausgewählte Speichereinheit ist nicht mehr verfügbar. Bitte wähle eine gültige Speichereinheit.",
		"El dispositivo de almacenamiento anteriormente seleccionado ya no está disponible. Selecciona un dispositivo de almacenamiento válido.",
		"The previously selected storage device is no longer accessible, please choose a valid storage device." );
	Loc_SetString( 32,
		"Vous êtes revenu(e) au menu principal en raison d'un changement de connexion.",
		"Du bist zum Titelbildschirm zurückgekehrt, da die Anmeldung geändert wurde.",
		"Has vuelto a la pantalla del título porque se ha producido un cambio en el inicio de sesión.",
		"You have returned to the title screen because a sign-in change occurred." );
	Loc_SetString( 22,
		"Voulez-vous vraiment effacer cette sauvegarde\240?",
		"Diesen Spielstand wirklich löschen?",
		"¿Seguro que quieres borrar este archivo guardado?",
		"Are you sure you want to delete this save?" );
	Loc_SetString( 25,
		"Annuler\240? Tous les changements seront perdus.",
		"Abbrechen? Sämtliche Fortschritte gehen verloren.",
		"¿Cancelar? Se perderán todos los cambios.",
		"Cancel? All changes will be lost." );
	Loc_SetString( 21,
		"Espace insuffisant pour sauvegarder les données sur le périphérique de stockage. Tu dois en choisir un autre pour sauvegarder ta progression. Veux-tu en choisir un maintenant\240?",
		"No hay suficiente espacio en el dispositivo de almacenamiento para guardar los datos del juego.  Deberás seleccionar uno diferente para guardar tus progresos.  ¿Quieres seleccionar uno ahora?",
		"Nicht genügend Platz auf der Speichereinheit, um Spieldaten zu speichern. Eine andere Speichereinheit muss ausgewählt sein, um Spielstände speichern zu können. Jetzt Speichereinheit auswählen?",
		"Not enough space on storage device to save game data.  You will need to select a new storage device in order to save game progress.  Do you want to select one now?" );
	Loc_SetString( 16,
		"Une erreur a empêché la sauvegarde du fichier.",
		"Aufgrund eines Fehlers konnte die Datei nicht gespeichert werden.",
		"Un error ha impedido guardar el archivo.",
		"An error prevented the file from saving." );
	Loc_SetString( 14,
		"Les données sont endommagées et ne peuvent être chargées.",
		"Die Speicherdaten sind beschädigt und können nicht geladen werden.",
		"Los datos guardados están dañados y no se pueden cargar.",
		"The save data is corrupt and unable to be loaded." );
	Loc_SetString( 13,
		"Une erreur a empêché le chargement du fichier.",
		"Aufgrund eines Fehlers konnte die Datei nicht geladen werden.",
		"Un error ha impedido cargar el archivo.",
		"An error prevented the file from loading." );
	Loc_SetString( 35,
		"OK",
		"OK",
		"Aceptar",
		"OK" );
	Loc_SetString( 37,
		"Oui",
		"Ja",
		"Sí",
		"Yes" );
	Loc_SetString( 36,
		"Non",
		"Nein",
		"No",
		"No" );
	Loc_SetString( 44,
		"Sauvegarde vide",
		"Leerer Speicherstand",
		"Partida guardada vacía",
		"Empty Savegame" );
	Loc_SetString( 41,
		"Sauvegarde",
		"Speicherslot",
		"Ranura de guardado",
		"Save Slot" );
}

void Loc_Init( void ) {
	Str_Init();
	Loc_InitStrings();
	g_eLanguage = LANGUAGE_ENGLISH;
#ifdef ALICE_VITA
	s_vitaPackCount = 0;
	s_vitaActivePack = -1;
	s_vitaActivePakRel[0] = '\0';
#endif
}
