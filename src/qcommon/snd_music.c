#include "snd_local.h"
#include "client.h"
#ifdef ALICE_VITA
#include "../../vita/music/player.h"
#endif

void MUSIC_FreeSongs( void ) {
#ifdef ALICE_VITA
	VitaMusic_FreeSongs();
	memset( music_songs, 0, sizeof( music_songs ) );
#else
	int    i;
	int    handle;
	sfx_t *sfx;

	for ( i = 0; i < music_numsongs; i++ ) {
		handle = S_RegisterSong( music_songs[i].path );
		if ( handle ) {
			sfx = &s_knownSfx[handle];
			if ( sfx ) {
				if ( sfx->data ) {
					Z_Free( sfx->data );
				}
				memset( sfx, 0, sizeof( *sfx ) );
			}
		}
		memset( &music_songs[i], 0, sizeof( music_songs[i] ) );
	}

#endif
	music_numsongs = 0;
}

int MUSIC_Loaded( void ) {
	return music_loaded;
}

void MUSIC_SongEnded( void ) {
	music_nextmood = music_fallback_mood;
}

void MUSIC_UpdateVolume( float volume, float fade_time ) {
	if ( volume != new_music_volume || fade_time != music_volume_fade_time ) {
		old_music_volume = music_volume;
		music_fadestarttime = cls.realtime;
		new_music_volume = volume;
		music_volume_fade_time = fade_time;
		if ( volume > music_volume ) {
			music_fadedirection = 0;
		} else if ( volume < music_volume ) {
			music_fadedirection = 1;
		}
	}
}

void MUSIC_StopAllSongs( void ) {
	int i;

	Com_DPrintf( "MUSIC_StopAllSongs()\n" );
	for ( i = 0; i < 2; i++ ) {
		MUSIC_StopChannel( i );
	}
	music_currentsong = -1;
}

qboolean MUSIC_Playing( void ) {
	return MUSIC_CurrentSongChannel() != -1;
}

int MUSIC_FindSong( const char *name ) {
	int i;

	for ( i = 0; i < music_numsongs; i++ ) {
		if ( !Q_stricmp( music_songs[i].name, name ) ) {
			break;
		}
	}

	if ( i == music_numsongs ) {
		return -1;
	}

	return i;
}

void MUSIC_RegisterSongs( void ) {
	int i;
#ifndef ALICE_VITA
	int sfx;
#endif

	for ( i = 0; i < music_numsongs; i++ ) {
		CL_UpdateLoadingScreen();
#ifdef ALICE_VITA
		VitaMusic_Register( i, music_songs[i].path );
#else
		sfx = S_RegisterSong( music_songs[i].path );
		if ( sfx ) {
			music_songs[i].sfx = &s_knownSfx[sfx];
		} else {
			music_songs[i].sfx = NULL;
		}
#endif
	}

	CL_UpdateLoadingScreen();
	music_loaded = 1;
}

qboolean MUSIC_SongValid( const char *name ) {
	return MUSIC_FindSong( name ) != -1;
}

void MUSIC_UpdateMood( int current, int fallback ) {
	static int last_current_mood = -1;
	static int last_fallback_mood = -1;
	static int current_mood = -1;
	static int fallback_mood = -1;
	qboolean restore;
	int      song;

	if ( ( current != current_mood ) || ( fallback != fallback_mood ) ) {
		restore = qfalse;
		if ( ( current == last_current_mood ) && ( fallback == last_fallback_mood ) && ( current_mood == mood_action ) ) {
			restore = qtrue;
		}

		last_current_mood = current_mood;
		last_fallback_mood = fallback_mood;
		current_mood = current;
		music_nextmood = current;
		fallback_mood = fallback;
		music_fallback_mood = fallback;

		Com_DPrintf( "MUSIC: changing from [ %s | %s ] to [ %s | %s ]\n", MusicMood_NumToName( last_current_mood ),
			MusicMood_NumToName( last_fallback_mood ), MusicMood_NumToName( current_mood ), MusicMood_NumToName( fallback_mood ) );

		if ( restore ) {
			song = MUSIC_FindSong( MusicMood_NumToName( current_mood ) );
			if ( ( song != -1 ) && ( music_songs[song].flags & SONG_INTERRUPT ) ) {
				Com_DPrintf( "MUSIC: restoring music from action state, skipping [ %s ] for [ %s ]\n",
					MusicMood_NumToName( current_mood ), MusicMood_NumToName( fallback_mood ) );
				music_nextmood = music_fallback_mood;
			}
		}
	}
}

void MUSIC_FreeAllSongs( void ) {
	MUSIC_StopAllSongs();
	MUSIC_UpdateMood( mood_none, mood_none );
	music_volume = 1.0f;
	new_music_volume = 1.0f;
	current_soundtrack[0] = 0;
	music_loaded = 0;
}

int MUSIC_LoadSoundtrackFile( const char *name ) {
	char          filename[MAX_QPATH];
	char          dirpath[128];
	char          songname[128];
	char          fullpath[128];
	char          args[16][64];
	char          token[1024];
	const char   *text;
	void         *buffer;
	music_song_t *song;
	int           argc;
	int           i;

	song = NULL;
	if ( !strrchr( name, '.' ) ) {
		Com_sprintf( filename, sizeof( filename ), "%s.mus", name );
	} else {
		Com_sprintf( filename, sizeof( filename ), "%s", name );
	}

	CL_UpdateLoadingScreen();
	FS_ReadFile( filename, &buffer );
	CL_UpdateLoadingScreen();
	if ( !buffer ) {
		Com_DPrintf( "Couldn't load %s\n", filename );
		return 0;
	}

	Com_DPrintf( "SOUNDTRACK: Loading %s\n", filename );
	MUSIC_StopAllSongs();
	MUSIC_FreeSongs();
	CL_UpdateLoadingScreen();
	text = buffer;
	dirpath[0] = 0;
	while ( 1 ) {
		strcpy( token, COM_GetToken( &text, qtrue ) );
		CL_UpdateLoadingScreen();
		if ( !token[0] ) {
			break;
		}

		if ( strlen( token ) >= sizeof( args[0] ) ) {
			Com_Printf( "MUSIC_LoadSoundtrackFile: argument too long, truncating in %s\n", filename );
			token[sizeof( args[0] ) - 1] = 0;
		}

		argc = 1;
		memset( args, 0, sizeof( args ) );
		strcpy( args[0], token );
		while ( 1 ) {
			CL_UpdateLoadingScreen();
			strcpy( token, COM_GetToken( &text, qfalse ) );
			if ( !token[0] ) {
				break;
			}

			if ( strlen( token ) >= sizeof( args[0] ) ) {
				Com_Printf( "MUSIC_LoadSoundtrackFile: argument too long, truncating in %s\n", filename );
				token[sizeof( args[0] ) - 1] = 0;
			}

			if ( argc < 16 ) {
				strcpy( args[argc++], token );
			}
		}

		if ( !Q_stricmp( args[0], "path" ) ) {
			strcpy( dirpath, args[1] );
			if ( dirpath[0] && ( dirpath[strlen( dirpath ) - 1] != '/' || dirpath[strlen( dirpath ) - 1] != '\\' ) ) {
				strcat( dirpath, "/" );
			}
		} else if ( args[0][0] == '!' ) {
			for ( i = 0; i < music_numsongs; i++ ) {
				CL_UpdateLoadingScreen();
				song = &music_songs[i];
				if ( !Q_stricmp( song->name, &args[0][1] ) ) {
					break;
				}
			}

			if ( i == music_numsongs ) {
				Com_Printf( "MUSIC_LoadSoundtrackFile: song %s not found, command skipped in %s.\n", &args[0][1], filename );
			} else if ( !Q_stricmp( args[1], "volume" ) ) {
				song->volume = atof( args[2] );
			} else if ( !Q_stricmp( args[1], "fadetime" ) ) {
				song->fadetime = atof( args[2] );
			} else if ( !Q_stricmp( args[1], "loop" ) ) {
				song->flags |= SONG_LOOP;
			} else if ( !Q_stricmp( args[1], "restart" ) ) {
				song->flags |= SONG_RESTART;
			} else if ( !Q_stricmp( args[1], "interrupt" ) ) {
				song->flags |= SONG_RESTART | SONG_INTERRUPT;
				song->fadetime = 0;
			} else {
				Com_Printf( "MUSIC_LoadSoundtrackFile: unknown command %s for song %s in %s.\n", args[1], &args[0][1], filename );
			}
		} else {
			if ( argc > 1 ) {
				strcpy( songname, args[0] );
				strcpy( fullpath, dirpath );
				strcat( fullpath, args[1] );
			} else {
				strcpy( fullpath, dirpath );
				strcat( fullpath, args[0] );
				COM_StripExtension( args[0], songname );
			}

			if ( music_numsongs < MAX_MUSIC_SONGS ) {
				Q_strncpyz( music_songs[music_numsongs].name, songname, sizeof( music_songs[music_numsongs].name ) );
				Q_strncpyz( music_songs[music_numsongs].path, fullpath, sizeof( music_songs[music_numsongs].path ) );
				music_songs[music_numsongs].flags = 0;
				music_songs[music_numsongs].fadetime = 1.0f;
				music_songs[music_numsongs].volume = 1.0f;
				music_songs[music_numsongs].position = 0;
				music_songs[music_numsongs].mood = MusicMood_NameToNum( songname );
				music_numsongs++;
			} else {
				Com_Printf( "MUSIC_LoadSoundtrackFile: Too many songs in %s, skipping %s.\n", filename, songname );
			}
		}
	}

	CL_UpdateLoadingScreen();
	if ( !music_numsongs ) {
		Com_Printf( "MUSIC_LoadSoundtrackFile: could not load %s, no songs defined.\n", filename );
		FS_FreeFile( buffer );
		return 0;
	}

	CL_UpdateLoadingScreen();
	music_currentsong = -1;
	FS_FreeFile( buffer );
	CL_UpdateLoadingScreen();
	if ( !music_nextmood ) {
		MUSIC_UpdateMood( mood_normal, mood_normal );
	}

	CL_UpdateLoadingScreen();
	return 1;
}

void Music_Update( void ) {
	int         mood;
	const char *name;

	if ( s_soundStarted ) {
		if ( music_active ) {
			MUSIC_CheckForStoppedSongs();
			if ( !MUSIC_Loaded() && music_active && strlen( current_soundtrack ) ) {
				MUSIC_LoadSoundtrackFile( current_soundtrack );
				MUSIC_RegisterSongs();
			}

			if ( music_currentsong >= 0 ) {
				mood = music_songs[music_currentsong].mood;
			} else {
				mood = -1;
			}

			if ( music_nextmood ) {
				if ( music_nextmood != mood ) {
					name = MusicMood_NumToName( music_nextmood );
					if ( MUSIC_SongValid( name ) && MUSIC_Loaded() && strlen( current_soundtrack ) ) {
						Com_DebugPrintf( "Playing %s.\n", name );
						MUSIC_PlaySong( name );
					}
				}
			} else if ( MUSIC_Playing() ) {
				MUSIC_StopAllSongs();
			}

			if ( music_volume != new_music_volume ) {
				if ( music_volume_fade_time > 0 ) {
					if ( music_fadedirection == 0 ) {
						music_volume = ( new_music_volume - old_music_volume ) * ( cls.realtime - music_fadestarttime ) / ( music_volume_fade_time * 1000.0 ) + old_music_volume;
						if ( music_volume > new_music_volume ) {
							music_volume = new_music_volume;
						}
					} else if ( music_fadedirection == 1 ) {
						music_volume = 1.0 - ( old_music_volume - new_music_volume ) * ( cls.realtime - music_fadestarttime ) / ( music_volume_fade_time * 1000.0 );
						if ( music_volume < new_music_volume ) {
							music_volume = new_music_volume;
						}
					}
				} else {
					music_volume = new_music_volume;
				}
				music_volume_changed = 1;
			}
			MUSIC_UpdateMusicVolumes();
		}
	}
}

void MUSIC_NewSoundtrack( const char *name ) {
	if ( s_soundStarted ) {
		if ( Q_stricmp( name, current_soundtrack ) ) {
			Q_strncpyz( current_soundtrack, name, sizeof( current_soundtrack ) );
			if ( Q_stricmp( current_soundtrack, "none" ) && Q_stricmp( current_soundtrack, "" ) ) {
				music_active = 1;
				CL_UpdateLoadingScreen();
				MUSIC_LoadSoundtrackFile( name );
				CL_UpdateLoadingScreen();
				MUSIC_RegisterSongs();
				CL_UpdateLoadingScreen();
			} else {
				music_active = 0;
				CL_UpdateLoadingScreen();
				if ( MUSIC_Playing() ) {
					MUSIC_StopAllSongs();
				}
			}
		}
	}
}

float        old_music_volume = 1.0f;
float        music_volume = 1.0f;
float        new_music_volume = 1.0f;
char         current_soundtrack[128];
int          music_active;
float        music_volume_fade_time;
int          music_volume_changed;
int          music_nextmood;
int          music_fallback_mood;
int          music_numsongs;
int          music_fadestarttime;
music_song_t music_songs[MAX_MUSIC_SONGS];
int          music_loaded;
int          music_fadedirection;
int          music_currentsong;
