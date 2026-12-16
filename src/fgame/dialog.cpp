#include "dialog.h"
#ifdef ALICE_VITA
#include "loc.h"
#include "jp_dialog_font.h"
#endif
#include "player.h"
#include "actor.h"
#include "weapon.h"
#include "gibs.h"
#include "weaputils.h"
#include "demondice.h"
#include "g_phys.h"
#include "misc.h"
#include "worldspawn.h"
#include "globalcmd.h"

Event EV_DT_Fadetime
	(
	"dt_fadetime",
	EV_DEFAULT,
	"f",
	"time",
	"Time before fading, in seconds. (default 5)"
	);

Event EV_DT_Fadeoutspeed
	(
	"dt_fadeoutspeed",
	EV_DEFAULT,
	"f",
	"time",
	"Time for fadeout, in seconds. (default 1)"
	);

Event EV_DT_Fadeinspeed
	(
	"dt_fadeinspeed",
	EV_DEFAULT,
	"f",
	"time",
	"Time for fadein, in seconds. (default 1)"
	);

Event EV_DT_Position
	(
	"dt_position",
	EV_DEFAULT,
	"i",
	"position_number",
	"Set position the window appears at. Clockwise from topleft, 1-9. center:10"
	);

Event EV_DT_Clear
	(
	"dt_clear",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears the dialog text contents"
	);

Event EV_DT_ResetDialog
	(
	"dt_resetdialog",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears text and removes dialog"
	);

Event EV_DT_Size
	(
	"dt_size",
	EV_DEFAULT,
	"i",
	"size_number",
	"Large: 1, Small: 2"
	);

Event EV_DT_LoadFile
	(
	"dt_loadfile",
	EV_DEFAULT,
	"s",
	"filename",
	"Load a dialog file"
	);

DialogEntry *DialogEntry::GetNext( void ) {
	return next;
}

void DialogEntry::SetNext( DialogEntry *entry ) {
	next = entry;
}

char *DialogEntry::GetName( void ) {
	return name;
}

char *DialogEntry::GetText( void ) {
	return text;
}

DialogText dialogText;

CLASS_DECLARATION( Listener, DialogText, NULL ) {
	{ &EV_DT_Fadetime, &DialogText::FadeTime },
	{ &EV_DT_Fadeoutspeed, &DialogText::FadeOutSpeed },
	{ &EV_DT_Fadeinspeed, &DialogText::FadeInSpeed },
	{ &EV_DT_Position, &DialogText::SetPosition },
	{ &EV_DT_Clear, &DialogText::ClearText },
	{ &EV_DT_ResetDialog, &DialogText::ResetDialog },
	{ &EV_DT_Size, &DialogText::SetSize },
	{ &EV_DT_LoadFile, &DialogText::LoadFile },
	{ NULL, NULL }
};
void DialogText::ClearText( Event *ev ) {
	gi.WidgetPrintf( "aliceDialog", "*cleartext" );
}

void DialogText::ResetDialog( Event *ev ) {
	gi.WidgetPrintf( "aliceDialog", "*resetdialog" );
	gi.WidgetPrintf( "aliceDialog", "*cleartext" );
}

void DialogText::LoadEntries( const char *file ) {
	char  name[MAX_OSPATH];
	char  filename[MAX_OSPATH];
	char *buffer;
	int   i;

	if ( strlen( file ) >= MAX_OSPATH ) {
		warning( "LoadEntries", "dialog text file name too long" );
		return;
	}

	COM_FileName( file, name );
	strcpy( filename, "dialog/" );
	for ( i = 0; i < MAX_OSPATH; i++ ) {
		if ( name[i] == '$' ) {
			name[i] = 0;
			break;
		}
	}
	Q_strcat( filename, sizeof( filename ), name );
	COM_DefaultExtension( filename, sizeof( filename ), ".TLK" );

	if ( gi.FS_ReadFile( filename, (void **)&buffer, qtrue ) != -1 ) {
		ParseEntryFile( filename, buffer );
		gi.FS_FreeFile( buffer );
	} else {
		warning( "LoadEntries", "couldn't load dialog text file %s", filename );
	}
}

void DialogText::ClearEntries( void ) {
	DialogEntry *entry;
	DialogEntry *next;

	for ( entry = entries; entry != NULL; entry = next ) {
		next = entry->next;
		delete entry;
	}

	entries = NULL;
}

void DialogText::PrintDialogText( const char *text, float time ) {
	DialogEntry *entry;

	for ( entry = entries; entry != NULL; entry = entry->next ) {
		if ( !strcmp( entry->name, text ) ) {
			break;
		}
	}
#ifdef ALICE_VITA
	if ( !entry ) {
		for ( entry = entries; entry != NULL; entry = entry->next ) {
			if ( vita_loc_path_eq_ci( entry->name, text ) ) {
				break;
			}
		}
	}
#endif

	if ( !entry ) {
		warning( "PrintDialogText", "couldn't find dialog text matching %s", text );
		return;
	}

#ifdef ALICE_VITA
	{
		cvar_t *encVar = gi.cvar( "vita_loc_enc", "1252", 0 );
		const char *encStr = ( encVar && encVar->string ) ? encVar->string : "1252";
		if ( !strcmp( encStr, "jp_ritual" ) ) {
			int jidx = vita_jp_dialog_font_index( entry->name );
			if ( jidx < 0 ) {
				jidx = vita_jp_dialog_font_index( text );
			}
			if ( jidx >= 0 ) {
				gi.WidgetPrintf( "aliceDialog", "*font j%02dfont", jidx );
			} else {
				gi.WidgetPrintf( "aliceDialog", "*font asrafel" );
			}
		}
	}
#endif
	gi.WidgetPrintf( "aliceDialog", "*time %f", time );
	gi.WidgetPrintf( "aliceDialog", "%s\n", entry->text );
}


CLASS_DECLARATION( Class, DialogEntry, NULL ) {
	{ NULL, NULL }
};
DialogEntry::DialogEntry() {
	name = NULL;
	text = NULL;
	next = NULL;
}

DialogEntry::~DialogEntry() {
	if ( name ) {
		free( name );
	}
	if ( text ) {
		free( text );
	}
}

DialogText::DialogText() {
	entries = NULL;
	fadetime = 1.0f;
	fadeoutspeed = 5.0f;
	position = 1;
	size = 1;
}

DialogText::~DialogText() {
	if ( entries ) {
		ClearEntries();
	}
}

void DialogText::FadeTime( Event *ev ) {
	if ( ev->NumArgs() >= 1 ) {
		fadetime = ev->GetFloat( 1 );
	} else {
		warning( "FadeTime", "Fadetime needs an argument!" );
	}

	if ( fadetime < 0 ) {
		warning( "FadeTime", "Invalid fadetime passed to DialogText!" );
		fadetime = 5.0f;
	}

	gi.WidgetPrintf( "aliceDialog", "*fadetime %f", fadetime );
}

void DialogText::FadeOutSpeed( Event *ev ) {
	if ( ev->NumArgs() >= 1 ) {
		fadeoutspeed = ev->GetFloat( 1 );
	} else {
		warning( "FadeOutSpeed", "FadeOutSpeed needs an argument!" );
	}

	if ( fadeoutspeed < 0 ) {
		warning( "FadeOutSpeed", "Invalid fadeout speed passed to DialogText!" );
		fadeoutspeed = 1.0f;
	}

	gi.WidgetPrintf( "aliceDialog", "*fadespeed %f", fadeoutspeed );
}

void DialogText::FadeInSpeed( Event *ev ) {
	if ( ev->NumArgs() >= 1 ) {
		fadeinspeed = ev->GetFloat( 1 );
	} else {
		warning( "FadeInSpeed", "FadeInSpeed needs an argument!" );
	}

	if ( fadeinspeed < 0 ) {
		warning( "FadeInSpeed", "Invalid fadeinspeed passed to DialogText!" );
		fadeinspeed = 1.0f;
	}

	gi.WidgetPrintf( "aliceDialog", "*fadeinspeed %f", fadeinspeed );
}

void DialogText::SetPosition( Event *ev ) {
	if ( ev->NumArgs() >= 1 ) {
		position = ev->GetInteger( 1 );
	} else {
		warning( "SetPosition", "SetPosition needs an argument!" );
	}

	if ( ( position < 1 ) || ( position > 10 ) ) {
		warning( "Position", "Invalid position passed to DialogText!" );
		position = 1;
	}

	gi.WidgetPrintf( "aliceDialog", "*position %d", position );
}

void DialogText::SetSize( Event *ev ) {
	if ( ev->NumArgs() >= 1 ) {
		size = ev->GetInteger( 1 );
	} else {
		warning( "SetSize", "SetSize needs an argument!" );
	}

	if ( ( size < 1 ) || ( size > 2 ) ) {
		warning( "SetSize", "Invalid size passed to DialogText!" );
		position = 1;
	}

	gi.WidgetPrintf( "aliceDialog", "*size %d", position );
}

void DialogText::LoadFile( Event *ev ) {
	if ( ev->NumArgs() >= 1 ) {
		LoadEntries( ev->GetString( 1 ) );
	} else {
		warning( "LoadFile", "Loadfile needs a filename!" );
	}
}

#ifdef ALICE_VITA
static void Vita_AddDialogEntry( const char *wav_path, const char *text, void *user ) {
	DialogEntry **head = (DialogEntry **)user;
	DialogEntry *entry = new DialogEntry;
	entry->SetName( wav_path );
	entry->SetText( text );
	// Both setters use fallible malloc. Never publish a partial entry to
	// PrintDialogText, which compares names and formats text as C strings.
	if ( !entry->name || !entry->text ) {
		delete entry;
		gi.Printf( "VITA: out of memory loading dialog %s\n", wav_path );
		return;
	}
	entry->SetNext( *head );
	*head = entry;
}

void DialogText::ParseEntryFile( const char *filename, char *buffer ) {
	cvar_t *encVar = gi.cvar( "vita_loc_enc", "1252", 0 );
	const char *encStr = ( encVar && encVar->string ) ? encVar->string : "1252";
	if ( !strcmp( encStr, "jp_ritual" ) ) {
		// Japanese EA Square .tlk files are already 8-bit glyph-indexed for
		// j00font..j16font with 0x80 line-break markers; parse raw bytes intact.
		int count = vita_loc_parse_tlk( buffer, Vita_AddDialogEntry, &entries );
		if ( count < 0 ) {
			error( "ParseEntryFile", "File %s is not a TALK file", filename );
		}
		return;
	}
	VitaTextEncoding enc = VITA_LOC_ENC_WIN1252;
	int has_cp1251_font = 0;
	if ( !strcmp( encStr, "1250" ) ) {
		enc = VITA_LOC_ENC_WIN1250;
	} else if ( !strcmp( encStr, "1251" ) ) {
		enc = VITA_LOC_ENC_WIN1251;
		has_cp1251_font = 1;
	} else if ( !strcmp( encStr, "1251_nofont" ) ) {
		enc = VITA_LOC_ENC_WIN1251;
		has_cp1251_font = 0;
	}

	size_t in_len = strlen( buffer );
	size_t out_cap = in_len * 3 + 16;
	char *decoded = (char *)malloc( out_cap );
	if ( !decoded ) {
		error( "ParseEntryFile", "Out of memory decoding %s", filename );
		return;
	}
	vita_loc_decode_text( (const unsigned char *)buffer, in_len, enc, has_cp1251_font, decoded, out_cap );

	int count = vita_loc_parse_tlk( decoded, Vita_AddDialogEntry, &entries );
	free( decoded );
	if ( count < 0 ) {
		error( "ParseEntryFile", "File %s is not a TALK file", filename );
	}
}
#else
void DialogText::ParseEntryFile( const char *filename, char *buffer ) {
	const char  *script;
	const char  *token;
	DialogEntry *entry;
	char         text[4096];
	int          len;

	script = buffer;
	token = COM_GetToken( &script, qtrue );
	if ( strcmp( token, "TALK" ) ) {
		error( "ParseEntryFile", "File %s is not a TALK file", filename );
	}

	while ( 1 ) {
		if ( !*script ) {
			break;
		}

		token = COM_GetToken( &script, qtrue );
		if ( !*token ) {
			break;
		}

		entry = new DialogEntry;
		entry->SetName( token );

		token = COM_GetToken( &script, qtrue );
		if ( !*token ) {
			error( "ParseEntryFile", "text entry named (%s) has no text entry", entry->name );
		}

		strcpy( text, token );
		for ( len = strlen( text ); *script && ( *script != '\n' ); script++ ) {
			if ( len >= (int)sizeof( text ) - 2 ) {
				continue;
			}
			if ( ( *script > ' ' ) || ( *script < 0 ) ) {
				text[len++] = *script;
			} else if ( text[len - 1] != ' ' ) {
				text[len++] = ' ';
			}
		}
		if ( text[len - 1] != ' ' ) {
			text[len++] = ' ';
		}
		text[len] = 0;

		entry->SetText( text );
		entry->next = entries;
		entries = entry;

		if ( !script ) {
			break;
		}
	}
}
#endif


Event EV_SetBreakValue
	(
	"breakvalue",
	EV_DEFAULT,
	"f",
	"speed",
	"Set the breaking value (mass * speed)."
	);

Event EV_SetBreakModel
	(
	"breakmodel",
	EV_DEFAULT,
	"s",
	"filename",
	"Set the tiki model thrown when broken"
	);

Event EV_SetBreakPieces
	(
	"breakpieces",
	EV_DEFAULT,
	"i",
	"count",
	"Set the number of pieces thrown"
	);

Event EV_SmashableWall_Setup
	(
	"setup",
	EV_HIDE,
	NULL,
	NULL,
	"Initializes the exploding wall."
	);

Event EV_SmashableWall_Smash
	(
	"smash",
	EV_DEFAULT,
	"ff",
	"angle speed",
	"smash the wall in a given angle"
	);

Event EV_SmashableWall_SetSound
	(
	"smashsound",
	EV_DEFAULT,
	"s",
	"smashsound",
	"Set the sound to play when smashing."
	);

Event EV_SmashableWall_SetKillThread
	(
	"killthread",
	EV_DEFAULT,
	"s",
	"threadname",
	"Set the thread to call when smashed."
	);

Event EV_Lava_Event
	(
	"lava_event",
	EV_HIDE,
	NULL,
	NULL,
	"Self generated event to cause lava effects"
	);

Event EV_Lava_Random
	(
	"lava_random",
	EV_DEFAULT,
	"ff",
	"mintime maxtime",
	"range for random amount of time between lava events (def 1-4 sec)."
	);

Event EV_ManaRecharge_Rate
	(
	"recharge_rate",
	EV_DEFAULT,
	"i",
	"mana_bonus",
	"value given each time it gets triggered"
	);

Event EV_TriggerAccelerate_SetSpeed
	(
	"speed",
	EV_DEFAULT,
	"f",
	"speed",
	"Set the push speed of the TriggerAccelerate"
	);

Event EV_Trigger_Remove
	(
	"trigger_remove",
	EV_DEFAULT,
	NULL,
	NULL,
	"the event to have trigger_remove remove"
	);

SmashableWall::SmashableWall() {
	max_health = health = 60;
	breakValue = 20000;
	breakPieces = 20;
	breakModel = "";
	smashSound = "";
	killThread = "";
	PostEvent( EV_SmashableWall_Setup, EV_POSTSPAWN );
}

void SmashableWall::SetBreakValue( Event *ev ) {
	if ( ev->NumArgs() > 0 ) {
		breakValue = ev->GetInteger( 1 );
	} else {
		warning( "SmashableWall::SetBreakValue", "no break value specified!" );
	}
}

void SmashableWall::SetBreakModel( Event *ev ) {
	if ( ev->NumArgs() > 0 ) {
		breakModel = ev->GetString( 1 );
		if ( breakModel.length() > 64 ) {
			warning( "SmashableWall::SetBreakModel", "too long model specified! (%s)", breakModel.c_str() );
		}
	} else {
		warning( "SmashableWall::SetBreakModel", "no broken model specified!" );
	}
}

void SmashableWall::SetBreakPieces( Event *ev ) {
	if ( ev->NumArgs() > 0 ) {
		breakPieces = ev->GetInteger( 1 );
	} else {
		warning( "SmashableWall::SetBreakPieces", "no break value specified!" );
	}
}

void SmashableWall::SetSmashSound( Event *ev ) {
	if ( ev->NumArgs() > 0 ) {
		smashSound = ev->GetString( 1 );
		CacheResource( smashSound.c_str(), this );
	} else {
		warning( "SmashableWall::SetSmashSound", "no smashsound specified!" );
	}
}

void SmashableWall::SetKillThread( Event *ev ) {
	if ( ev->NumArgs() > 0 ) {
		killThread = ev->GetString( 1 );
	} else {
		warning( "SmashableWall::SetKillThread", "no killthread specified!" );
	}
}

void SmashableWall::BreakingEffect( vec3_t dir, Entity *other ) {
	Vector      org;
	char        models[3][128];
	int         i;
	int         num;
	TossObject *debris;
	Entity     *ent;
	Event      *event;

	Com_sprintf( models[0], sizeof( models[0] ), "obj_debris_%s1.tik", breakModel.c_str() );
	Com_sprintf( models[1], sizeof( models[1] ), "obj_debris_%s2.tik", breakModel.c_str() );
	Com_sprintf( models[2], sizeof( models[2] ), "obj_debris_%s3.tik", breakModel.c_str() );

	for ( i = 0; i < breakPieces; i++ ) {
		org.x = absmin.x + G_Random( size.x );
		org.y = absmin.y + G_Random( size.y );
		org.z = absmin.z + G_Random( size.z );

		num = (int)G_Random( 3 );
		debris = new TossObject( models[num] );
		debris->setOrigin( org );
		debris->velocity.x = dir[0] + G_Random( 50 );
		debris->velocity.y = dir[1] + G_Random( 50 );
		debris->velocity.z = dir[2] + G_Random( 50 );
		debris->avelocity.setXYZ( G_Random( 100 ), G_Random( 100 ), G_Random( 100 ) );
		debris->PostEvent( EV_FadeOut, 8 );
	}

	if ( fieldEntnum != ENTITYNUM_NONE ) {
		ent = g_entities[fieldEntnum].entity;
		if ( ent ) {
			ent->PostEvent( EV_Remove, 1 );
		}
	}

	if ( target.length() ) {
		for ( ent = G_FindTarget( NULL, target.c_str() ); ent; ent = G_FindTarget( ent, target.c_str() ) ) {
			event = new Event( EV_Activate );
			event->AddEntity( other );
			ent->PostEvent( event, 0 );
		}
	}

	if ( killThread.length() ) {
		if ( !ExecuteThread( killThread.c_str() ) ) {
			warning( "SmashableWall::BreakingEffect", "Could not execute Killthread!" );
		}
	}

	if ( smashSound.length() ) {
		Sound( smashSound.c_str(), CHAN_BODY, DEFAULT_VOL, DEFAULT_MIN_DIST, &origin );
	}

	PostEvent( EV_Remove, FRAMETIME );
}

void SmashableWall::DamageEvent( Event *ev ) {
	int damage;

	if ( !takedamage ) {
		return;
	}

	damage = ev->GetInteger( 1 );

	if ( ( spawnflags & 8 ) && ( ev->NumArgs() >= 9 ) && ( ev->GetInteger( 9 ) != MOD_EYEBEAM ) ) {
		return;
	}

	if ( ( spawnflags & 16 ) && ( ev->NumArgs() >= 9 ) && ( ev->GetInteger( 9 ) == MOD_BLUNDERBUSS ) ) {
		return;
	}

	if ( spawnflags & 1 ) {
		health -= damage;
		if ( health > 0 ) {
			return;
		}
	} else if ( damage < health ) {
		return;
	}

	setSolidType( SOLID_NOT );
	hideModel();
	PostEvent( EV_Remove, FRAMETIME );
	BreakingEffect( Vector( 0, 0, 100 ), world );
}

void LavaEffects::LavaRandom( Event *ev ) {
	float maxtime;

	if ( ev->NumArgs() > 1 ) {
		mintime = ev->GetFloat( 1 );
		maxtime = ev->GetFloat( 2 );
		if ( mintime < 0 ) {
			warning( "LavaEffects::LavaRandom", "mintime must be >= 0" );
		}
		if ( maxtime < 0 ) {
			warning( "LavaEffects::LavaRandom", "maxtime must be >= 0" );
		}
		maxtime -= mintime;
		randomTime = maxtime;
		if ( randomTime <= 0 ) {
			warning( "LavaEffects::LavaRandom", "mintime > maxtime!" );
		}
	} else {
		warning( "LavaEffects::LavaRandom", "specify two values, min and max for lava random" );
	}
}

void ManaRechargeField::RechargeRate( Event *ev ) {
	rechargeRate = ev->GetInteger( 1 );
	if ( ( rechargeRate < 1 ) || ( rechargeRate > 10 ) ) {
		warning( "ManaRechargeField::RechargeRate", "bogus value sent to mana recharge field" );
	}
}

void ManaRechargeField::Recharge( Event *ev ) {
	Entity *other;

	other = ev->GetEntity( 1 );
	if ( ( manaLeft > 0 ) || !skill->integer ) {
		if ( other && other->client && !other->deadflag && !( other->flags & FL_GODMODE ) ) {
			( (Player *)other )->AddMana( rechargeRate );
			if ( skill->integer > 0 ) {
				manaLeft -= rechargeRate;
			}
		}
	}
}

void TriggerAccelerate::SetSpeed( Event *ev ) {
	speed = ev->GetFloat( 1 );
}

void TriggerAccelerate::Push( Event *ev ) {
	Entity *other;
	Event  *event;

	trigger_time = level.time - 0.1;
	other = ev->GetEntity( 1 );
	if ( !other ) {
		return;
	}

	if ( speed == -1 ) {
		if ( other->client ) {
			other->CancelEventsOfType( EV_Player_ClearThermal );
			if ( other->velocity.z > 50 ) {
				other->velocity.z *= 0.9;
			} else if ( other->velocity.z < -50 ) {
				other->velocity.z *= 0.95;
			}
			other->client->ps.pm_flags |= PMF_THERMAL;
			other->motion_flags |= MOTION_THERMAL;
			other->groundentity = NULL;
			other->lastgroundentity = NULL;
			event = new Event( EV_Player_ClearThermal );
			other->PostEvent( event, 0.1f );
		} else {
			other->CancelEventsOfType( EV_Gravity );
			other->gravity = -0.25f;
			other->motion_flags |= MOTION_THERMAL;
			other->groundentity = NULL;
			other->lastgroundentity = NULL;
			event = new Event( EV_Gravity );
			event->AddFloat( 1 );
			other->PostEvent( event, 0.1f );
		}
	} else {
		other->velocity = other->velocity + triggerDir * speed;
	}
}

void TriggerCatMessage::SetSpeech( Event *ev ) {
	Entity *other;
	Event  *event;

	other = ev->GetEntity( 1 );
	if ( other && other->client ) {
		( (Player *)other )->SetCatMessage( target );
		other->CancelEventsOfType( EV_Player_ClearCatMessage );
		event = new Event( EV_Player_ClearCatMessage );
		other->PostEvent( event, 0.25f );
	}
}

void TriggerFall::FallToInfinity( Event *ev ) {
	Entity  *other;
	Event   *event;
	CThread *thread;

	other = ev->GetEntity( 1 );
	if ( other->client ) {
		if ( !other->deadflag ) {
			other->gravity = 0.01f;
			other->velocity[2] *= 0.75;
			other->deadflag = DEAD_DYING;
			gi.SetSaveDisabled( 1 );
			( (Player *)other )->ForceState( "KILLED_FALLING", NULL );
			thread = ExecuteThread( "shrink_alice", qfalse );
			if ( thread ) {
				thread->allow_deadtime = false;
				thread->Start();
			} else {
				warning( "FallToInfinity", "could not start thread shrink_alice" );
			}
		}
	} else if ( !other->deadflag && ( other->movetype != MOVETYPE_FLY ) && !( other->flags & FL_FLY ) ) {
		other->gravity = 0.01f;
		other->velocity[2] *= 0.75;
		other->deadflag = DEAD_DYING;
		if ( other->isSubclassOf( Actor ) ) {
			( (Actor *)other )->KilledEffects( world );
		}
		event = new Event( EV_Resize );
		event->AddFloat( 0 );
		event->AddFloat( 3 );
		event->AddFloat( 1 );
		event->AddFloat( 0 );
		other->ProcessEvent( event );
		other->PostEvent( EV_Remove, 5 );
	}
}

void SmashableWall::Touch( Event *ev ) {
	Entity *other;
	Vector  dir;
	Vector  end;
	trace_t trace;
	float   dot;

	if ( breakModel == "" ) {
		warning( "SmashableWall::Touch", "wall at (%0.0f, %0.0f, %0.0f) has no broken_model!", absmin.x, absmin.y, absmin.z );
		return;
	}

	other = ev->GetEntity( 1 );
	dir = other->velocity;
	dir.normalize();
	end = origin + dir * 64;

	trace = G_Trace( other->origin, other->mins, other->maxs, end, other, MASK_SOLID, qfalse, "SmashableWall::Touch" );
	if ( ( trace.fraction < 1 ) && ( trace.ent == edict ) ) {
		dot = -1 * DotProduct( other->velocity, trace.plane.normal );
		if ( dot * other->mass >= breakValue ) {
			setSolidType( SOLID_NOT );
			hideModel();
			BreakingEffect( other->velocity, other );
		}
	}
}

void SmashableWall::Triggered( Event *ev ) {
	vec3_t dir;

	if ( ev->NumArgs() < 2 ) {
		warning( "triggered", "please specify angle and speed!\n" );
		VectorSet( dir, 0, 0, 0 );
	} else {
		G_GetMovedir( ev->GetFloat( 1 ), dir );
		VectorScale( dir, ev->GetFloat( 2 ), dir );
	}

	BreakingEffect( dir, world );
}

CLASS_DECLARATION( Entity, SmashableWall, "func_smashablewall" ) {
	{ &EV_Damage, &SmashableWall::DamageEvent },
	{ &EV_Touch, &SmashableWall::Touch },
	{ &EV_SmashableWall_Smash, &SmashableWall::Triggered },
	{ &EV_SmashableWall_Setup, &SmashableWall::Setup },
	{ &EV_SetBreakValue, &SmashableWall::SetBreakValue },
	{ &EV_SetBreakModel, &SmashableWall::SetBreakModel },
	{ &EV_SetBreakPieces, &SmashableWall::SetBreakPieces },
	{ &EV_SmashableWall_SetSound, &SmashableWall::SetSmashSound },
	{ &EV_SmashableWall_SetKillThread, &SmashableWall::SetKillThread },
	{ NULL, NULL }
};
void SmashableWall::Setup( Event *ev ) {
	Vector      min;
	Vector      max;
	int         respondto;
	TouchField *field;

	fieldEntnum = ENTITYNUM_NONE;

	respondto = 0;
	if ( !( spawnflags & 2 ) ) {
		respondto |= TRIGGER_PLAYERS;
	}
	if ( !( spawnflags & 2 ) ) {
		respondto |= TRIGGER_MONSTERS;
	}

	if ( respondto ) {
		min = absmin - "4 4 4";
		max = absmax + "4 4 4";

		field = new TouchField;
		field->Setup( this, EV_Touch, min, max, respondto );
		field->bind( this );
		fieldEntnum = field->entnum;
	}

	showModel();
	setSolidType( SOLID_BSP );
	takedamage = DAMAGE_YES;
	setMoveType( MOVETYPE_NONE );
}


CLASS_DECLARATION( Entity, LavaEffects, "func_lavaeffects" ) {
	{ &EV_Lava_Event, &LavaEffects::LavaEvent },
	{ &EV_Lava_Random, &LavaEffects::LavaRandom },
	{ NULL, NULL }
};
LavaEffects::LavaEffects() {
	mintime = 0.5f;
	randomTime = 1.0f;
	PostEvent( EV_Lava_Event, EV_POSTSPAWN );
}

void LavaEffects::Archive( Archiver &arc ) {
	Entity::Archive( arc );
	arc.ArchiveFloat( &mintime );
	arc.ArchiveFloat( &randomTime );
}

void LavaEffects::LavaEvent( Event *ev ) {
	vec3_t   start;
	vec3_t   end;
	trace_t  trace;
	Animate *bubble;

	start[0] = absmin[0] + 16 + G_Random( size[0] - 32 );
	start[1] = absmin[1] + 16 + G_Random( size[1] - 32 );
	start[2] = absmin[2];
	end[0] = start[0];
	end[1] = start[1];
	end[2] = start[2] - 32;
	trace = G_Trace( start, vec3_origin, vec3_origin, end, edict, CONTENTS_LAVA, qfalse, "LavaEvent" );
	if ( trace.fraction < 1 ) {
		bubble = new Animate;
		bubble->setModel( "obj_lavabubble.tik" );
		bubble->setMoveType( MOVETYPE_NONE );
		bubble->setOrigin( trace.endpos );
		bubble->RandomAnimate( "idle" );
		bubble->setScale( G_Random( 1.5 ) + 1 );
		bubble->PostEvent( EV_Remove, 5 );
	}

	PostEvent( EV_Lava_Event, mintime + G_Random( randomTime ) );
}


CLASS_DECLARATION( LavaEffects, SlimeEffects, "func_slimeeffects" ) {
	{ NULL, NULL }
};
void SlimeEffects::LavaEvent( Event *ev ) {
	vec3_t   start;
	vec3_t   end;
	trace_t  trace;
	Animate *bubble;

	start[0] = absmin[0] + 16 + G_Random( size[0] - 32 );
	start[1] = absmin[1] + 16 + G_Random( size[1] - 32 );
	start[2] = absmin[2];
	end[0] = start[0];
	end[1] = start[1];
	end[2] = start[2] - 32;
	trace = G_Trace( start, vec3_origin, vec3_origin, end, edict, CONTENTS_SLIME, qfalse, "LavaEvent" );
	if ( trace.fraction < 1 ) {
		bubble = new Animate;
		bubble->setModel( "obj_slimebubble.tik" );
		bubble->setMoveType( MOVETYPE_NONE );
		bubble->setOrigin( trace.endpos );
		bubble->RandomAnimate( "idle" );
		bubble->setScale( G_Random( 1.5 ) + 1 );
		bubble->PostEvent( EV_Remove, 5 );
	}

	PostEvent( EV_Lava_Event, mintime + G_Random( randomTime ) );
}


CLASS_DECLARATION( Trigger, ManaRechargeField, "trigger_mana_recharge" ) {
	{ &EV_ManaRecharge_Rate, &ManaRechargeField::RechargeRate },
	{ &EV_Trigger_Effect, &ManaRechargeField::Recharge },
	{ NULL, NULL }
};
ManaRechargeField::ManaRechargeField() {
	wait = 0.2f;
	rechargeRate = 5;
	manaLeft = 100;
	if ( skill->integer > 1 ) {
		manaLeft = 50;
	}
}

void ManaRechargeField::Archive( Archiver &arc ) {
	Trigger::Archive( arc );
	arc.ArchiveInteger( &manaLeft );
	arc.ArchiveInteger( &rechargeRate );
}


CLASS_DECLARATION( Trigger, TriggerAccelerate, "trigger_accelerate" ) {
	{ &EV_Trigger_Effect, &TriggerAccelerate::Push },
	{ &EV_TriggerAccelerate_SetSpeed, &TriggerAccelerate::SetSpeed },
	{ NULL, NULL }
};
void TriggerAccelerate::SetTriggerDir( float angle ) {
	triggerDirYaw = angle;
	triggerDir = G_GetMovedir( angle );
	useTriggerDir = qfalse;
}

TriggerAccelerate::TriggerAccelerate() {
	speed = 200.0f;
	respondto = spawnflags ^ ( TRIGGER_PLAYERS | TRIGGER_MONSTERS | TRIGGER_PROJECTILES );
}

void TriggerAccelerate::Archive( Archiver &arc ) {
	Trigger::Archive( arc );
	arc.ArchiveFloat( &speed );
}


CLASS_DECLARATION( Trigger, TriggerCatMessage, "trigger_catmessage" ) {
	{ &EV_Trigger_Effect, &TriggerCatMessage::SetSpeech },
	{ NULL, NULL }
};
TriggerCatMessage::TriggerCatMessage() {
	respondto = TRIGGER_PLAYERS;
}


CLASS_DECLARATION( Trigger, TriggerRemove, "trigger_remove" ) {
	{ &EV_Trigger_Remove, &TriggerRemove::RemoveStuff },
	{ NULL, NULL }
};
TriggerRemove::TriggerRemove() {
	PostEvent( EV_Trigger_Remove, 1.0f );
}

void TriggerRemove::RemoveStuff( Event *ev ) {
	int        touch[MAX_GENTITIES];
	int        num;
	int        i;
	int        j;
	gentity_t *hit;
	Entity    *ent;
	Entity    *dice;
	Event     *event;

	num = gi.AreaEntities( absmin, absmax, touch, MAX_GENTITIES );
	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];
		ent = hit->entity;
		if ( !hit->inuse || !ent || ( ent == this ) ) {
			continue;
		}

		if ( !ent->isSubclassOf( Weapon ) && ( ent->isSubclassOf( Item ) || ent->isSubclassOf( Gib ) ) ) {
			ent->PostEvent( EV_Remove, FRAMETIME );
			continue;
		}

		if ( ent->isSubclassOf( Projectile ) && ent->model.c_str() && ( ent->model == "models/w_throwndice.tik" ) ) {
			for ( j = 0; j < globals.num_entities; j++ ) {
				dice = g_entities[j].entity;
				if ( g_entities[j].inuse && dice && ( dice != ent ) && dice->isSubclassOf( Projectile ) &&
					dice->model.c_str() && ( dice->model == "models/w_throwndice.tik" ) ) {
					dice->ProcessEvent( EV_Remove );
				}
			}

			ent->PostEvent( EV_Remove, FRAMETIME );
		}
	}

	event = new Event( EV_Trigger_Remove );
	PostEvent( event, 0.2f );
}


CLASS_DECLARATION( TriggerRemove, TriggerFall, "trigger_fall" ) {
	{ &EV_Trigger_Effect, &TriggerFall::FallToInfinity },
	{ NULL, NULL }
};
TriggerFall::TriggerFall() {
	allow_deadtime = false;
	count = -1;
	respondto = TRIGGER_PLAYERS | TRIGGER_MONSTERS;
}
