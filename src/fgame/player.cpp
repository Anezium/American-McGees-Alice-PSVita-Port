//-----------------------------------------------------------------------------
//
// Copyright (C) 1997 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Class definition of the player.
//

#include "g_local.h"
#include "misc.h"
#include "weapon.h"
#include "debuglines.h"
#include "ammo.h"
#include "inventoryitem.h"
#include "rope.h"
#include "doors.h"
#include "g_spawn.h"
#include "game.h"
#include "player.h"
#include "g_phys.h"
#include "gravpath.h"
#include "eyestaff.h"
#include "scriptmaster.h"
#include "gibs.h"
#include "actor.h"
#include "worldspawn.h"
#include "demondice.h"
#ifdef ALICE_VITA
#include "../../vita/pad.h"
#endif

#define SLOPE_45_MIN    0.7071f
#define SLOPE_45_MAX    0.831f
#define SLOPE_22_MIN    SLOPE_45_MAX
#define SLOPE_22_MAX    0.95f

#define MIN_Z                 -999999
#define PUSH_OBJECT_DISTANCE  16.0f

#define R_ARM_NAME "Bip01 R UpperArm"
#define L_ARM_NAME "Bip01 L UpperArm"

qboolean TryPush( int entnum, vec3_t move_origin, vec3_t move_end );

const Vector bcolor( 1.0, 0.0, 0.0 );

void Player::AddMana( float mana_increase ) {
	mana += mana_increase;
	if ( mana > max_mana ) {
		mana = max_mana;
	}
}

Vector AddVectors( Vector a, vec3_t b ) {
	return Vector( b[0] + a.x, b[1] + a.y, b[2] + a.z );
}

int Player::GetAllowCatHelp( void ) {
	return allow_cat_help;
}

void Player::SetAllowCatHelp( int value ) {
	allow_cat_help = value;
}

Event EV_Player_NextWeapon
	(
	"nextweapon",
	EV_CONSOLE,
	NULL,
	NULL,
	"Switches to the next weapon."
	);

Event EV_Player_PrevWeapon
	(
	"prevweapon",
	EV_CONSOLE,
	NULL,
	NULL,
	"Switches to the previous weapon."
	);

Event EV_Player_DumpState
	(
	"state",
	EV_CHEAT,
	NULL,
	NULL,
	"Dumps the player's state to the console."
	);

Event EV_Player_ForceTorsoState
	(
	"forcetorsostate",
	EV_DEFAULT,
	"s",
	"torsostate",
	"Force the player's torso to a certain state"
	);

Event EV_Player_GiveAllCheat
	(
	"wuss",
	EV_CHEAT,
	NULL,
	NULL,
	"Gives player all weapons."
	);

Event EV_Player_EndLevel
	(
	"endlevel",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when the player gets to the end of the level."
	);

Event EV_Player_DevGodCheat
	(
	"god",
	EV_CHEAT,
	"I",
	"god_mode",
	"Sets the god mode cheat or toggles it."
	);

Event EV_Player_DevNoTargetCheat
	(
	"notarget",
	EV_CHEAT,
	NULL,
	NULL,
	"Toggles the notarget cheat."
	);

Event EV_Player_DevNoClipCheat
	(
	"noclip",
	EV_CHEAT,
	NULL,
	NULL,
	"Toggles the noclip cheat."
	);

Event EV_Player_PrevItem
	(
	"invprev",
	EV_CONSOLE,
	NULL,
	NULL,
	"Cycle to player's previous item."
	);

Event EV_Player_NextItem
	(
	"invnext",
	EV_CONSOLE,
	NULL,
	NULL,
	"Cycle to player's next item."
	);

Event EV_Player_GiveCheat
	(
	"give",
	EV_CHEAT,
	"sI",
	"name amount",
	"Gives the player the specified thing (weapon, ammo, item, etc.) and optionally the amount."
	);

Event EV_Player_GiveWeaponCheat
	(
	"giveweapon",
	EV_CHEAT,
	"s",
	"weapon_name",
	"Gives the player the specified weapon."
	);

Event EV_Player_UseItem
	(
	"use",
	EV_CONSOLE,
	"sI",
	"name weapon_hand",
	"Use the specified weapon in the hand choosen (optional)."
	);

Event EV_Player_GameVersion
	(
	"gameversion",
	EV_CONSOLE,
	NULL,
	NULL,
	"Prints the game version."
	);

Event EV_Player_Fov
	(
	"fov",
	EV_CONSOLE,
	"F",
	"fov",
	"Sets the fov."
	);

Event EV_Player_Dead
	(
	"dead",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when the player is dead."
	);

Event EV_Player_SpawnEntity
	(
	"spawn",
	EV_CHEAT,
	"sSSSSSSSS",
	"entityname keyname1 value1 keyname2 value2 keyname3 value3 keyname4 value4",
	"Spawns an entity."
	);

Event EV_Player_SpawnActor
	(
	"actor",
	EV_CHEAT,
	"sSSSSSSSS",
	"modelname keyname1 value1 keyname2 value2 keyname3 value3 keyname4 value4",
	"Spawns an actor."
	);

Event EV_Player_Respawn
	(
	"respawn",
	EV_DEFAULT,
	NULL,
	NULL,
	"Respawns the player."
	);

Event EV_Player_TestThread
	(
	"testthread",
	EV_CHEAT,
	"sS",
	"scriptfile label",
	"Starts the named thread at label if provided."
	);

Event EV_Player_PowerupTimer
	(
	"poweruptimer",
	EV_DEFAULT,
	"ii",
	"poweruptimer poweruptype",
	"Sets the powerup timer and powerup type."
	);

Event EV_Player_UpdatePowerupTimer
	(
	"updatepoweruptime",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called once a second to decrement powerup time."
	);

Event EV_Player_ResetState
	(
	"resetstate",
	EV_CHEAT,
	NULL,
	NULL,
	"Reset the player's state table."
	);

Event EV_Player_WhatIs
	(
	"whatis",
	EV_CHEAT,
	"i",
	"entity_number",
	"Prints info on the specified entity."
	);

Event EV_Player_ActorInfo
	(
	"actorinfo",
	EV_CHEAT,
	"i",
	"actor_number",
	"Prints info on the specified actor."
	);

Event EV_Player_KillEnt
	(
	"killent",
	EV_CHEAT,
	"i",
	"entity_number",
	"Kills the specified entity."
	);

Event EV_Player_KillClass
	(
	"killclass",
	EV_CHEAT,
	"sI",
	"classname except_entity_number",
	"Kills all of the entities in the specified class."
	);

Event EV_Player_RemoveEnt
	(
	"removeent",
	EV_CHEAT,
	"i",
	"entity_number",
	"Removes the specified entity."
	);

Event EV_Player_RemoveClass
	(
	"removeclass",
	EV_CHEAT,
	"sI",
	"classname except_entity_number",
	"Removes all of the entities in the specified class."
	);

Event EV_Player_ActivateNewWeapon
	(
	"activatenewweapon",
	EV_DEFAULT,
	NULL,
	NULL,
	"Active the new weapon specified by useWeapon."
	);

Event EV_Player_DeactivateWeapon
	(
	"deactivateweapon",
	EV_DEFAULT,
	"s",
	"side",
	"Deactivate the weapon in the specified hand."
	);

Event EV_Player_AttackEnd
	(
	"attackend",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when player attack is finished."
	);

Event EV_Player_Jump
	(
	"jump",
	EV_DEFAULT,
	"f",
	"height",
	"Makes the player jump."
	);

Event EV_Player_SwipeOn
	(
	"swipeon",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turn on the sword swiping for the weapon in the specified hand"
	);

Event EV_Player_SwipeOff
	(
	"swipeoff",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turn off the sword swiping for the weapon in the specified hand"
	);

Event EV_Player_AnimLoop_Torso
	(
	"animloop_torso",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when the torso animation has finished."
	);

Event EV_Player_AnimLoop_Legs
	(
	"animloop_legs",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when the legs animation has finished."
	);

Event EV_Player_DoUse
	(
	"usestuff",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the player try to use whatever is in front of her."
	);

Event EV_Player_SetHeadTarget
	(
	"headtarget",
	EV_CONSOLE,
	NULL,
	NULL,
	"Sets the Makes the player try to use whatever is in front of her."
	);

Event EV_Player_ListInventory
	(
	"listinventory",
	EV_CONSOLE,
	NULL,
	NULL,
	"List of the player's inventory."
	);

Event EV_Player_ClearTarget
	(
	"cleartarget",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears the target of the player"
	);

Event EV_Player_ActivateShield
	(
	"activateshield",
	EV_DEFAULT,
	NULL,
	NULL,
	"Activates the player's shield"
	);

Event EV_Player_DeactivateShield
	(
	"deactivateshield",
	EV_DEFAULT,
	NULL,
	NULL,
	"Deactivates the player's shield"
	);

Event EV_Player_AdjustTorso
	(
	"adjust_torso",
	EV_DEFAULT,
	"b",
	"boolean",
	"Turn or off the torso adjustment"
	);

Event EV_Player_EvaluateTorsoAnim
	(
	"evaluatetorsoanim",
	EV_CONSOLE,
	NULL,
	NULL,
	"Evaluate the torso anim for possible changes"
	);

Event EV_Player_StepUp
	(
	"stepup",
	EV_DEFAULT,
	NULL,
	NULL,
	"Causes player to step up"
	);

Event EV_Player_Turn
	(
	"turn",
	EV_DEFAULT,
	"f",
	"yawangle",
	"Causes player to turn the specified amount."
	);

Event EV_Player_TurnUpdate
	(
	"turnupdate",
	EV_DEFAULT,
	"ff",
	"yaw timeleft",
	"Causes player to turn the specified amount."
	);

Event EV_Player_TurnLegs
	(
	"turnlegs",
	EV_DEFAULT,
	"f",
	"yawangle",
	"Turns the players legs instantly by the specified amount."
	);

Event EV_Player_NextPainTime
	(
	"nextpaintime",
	EV_DEFAULT,
	"f",
	"seconds",
	"Set the next time the player experiences pain (Current time + seconds specified)."
	);

Event EV_Player_FinishUseAnim
	(
	"finishuseanim",
	EV_DEFAULT,
	NULL,
	NULL,
	"Fires off all targets associated with a particular useanim."
	);

Event EV_Player_Holster
	(
	"holster",
	EV_DEFAULT,
	"b",
	"putaway",
	"Holsters all wielded weapons, or unholsters previously put away weapons"
	);

Event EV_Player_StartUseObject
	(
	"startuseobject",
	EV_DEFAULT,
	NULL,
	NULL,
	"starts up the useobject's animations."
	);

Event EV_Player_FinishUseObject
	(
	"finishuseobject",
	EV_DEFAULT,
	NULL,
	NULL,
	"Fires off all targets associated with a particular useobject."
	);

Event EV_Player_WatchActor
	(
	"watchactor",
	EV_DEFAULT,
	"e",
	"actor_to_watch",
	"Makes the player's camera watch the specified actor."
	);

Event EV_Player_StopWatchingActor
	(
	"stopwatchingactor",
	EV_DEFAULT,
	"e",
	"actor_to_stop_watching",
	"Makes the player's camera stop watching the specified actor."
	);

Event EV_Player_PutawayWeapon
	(
	"putawayweapon",
	EV_DEFAULT,
	"s",
	"whichHand",
	"Put away or deactivate the current weapon, whichHand can be left, right or dual."
	);

Event EV_Player_Weapon
	(
	"weaponcommand",
	EV_DEFAULT,
	"sSSSSSSS",
	"hand arg1 arg2 arg3 arg4 arg5 arg6 arg7",
	"Pass the args to the active weapon in the specified hand"
	);

Event EV_Player_Done
	(
	"playerdone",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears the waitForPlayer script command, allowing threads to run"
	);

Event EV_Player_MalletAttack
	(
	"malletattack",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the player attack with the lectric mallet."
	);

Event EV_Player_KnifeAttack
	(
	"knifeattack",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the player attack with the Knife."
	);

Event EV_Player_ClearThermal
	(
	"clearthermal",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears the PMF_THERMAL flag (not for scripts)."
	);

Event EV_Player_ClearCatMessage
	(
	"clear_catmessage",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears the PMF_THERMAL flag (not for scripts)."
	);

Event EV_Player_ChessPuzzle
	(
	"chesspuzzle",
	EV_DEFAULT,
	"b",
	"on_off",
	"Puts Alice in a state for Chess puzzles."
	);

Event EV_Player_IceWandAttack
	(
	"icewandattack",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the player attack with the IceWand."
	);

Event EV_Player_JacksAttack
	(
	"jacksattack",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the player attack with the Jacks."
	);

Event EV_Player_BossLevel
	(
	"bosslevel",
	EV_DEFAULT,
	"I",
	"boss_flag",
	"turns boss level on/off (for demons etc)"
	);

Event EV_Player_KillAllDemons
	(
	"killdemons",
	EV_DEFAULT,
	NULL,
	NULL,
	"cycles through and removes demons from game"
	);

Event EV_Player_DeadTimeWatch
	(
	"deadtimewatch",
	EV_DEFAULT,
	NULL,
	NULL,
	"starts player deadtime watch"
	);

Event EV_Player_JacksSecondaryAttack
	(
	"jacksattack2",
	EV_DEFAULT,
	NULL,
	NULL,
	"secondary jacks attack"
	);

Event EV_Player_EyestaffSkyAttack
	(
	"eyestaffskyattack",
	EV_DEFAULT,
	NULL,
	NULL,
	"starts eyestaff secondary attack"
	);

Event EV_Player_EyestaffSkyStop
	(
	"eyestaffskystop",
	EV_DEFAULT,
	NULL,
	NULL,
	"stops eyestaff secondary attack"
	);

Event EV_Player_EyestaffBeamStop
	(
	"eyestaffbeamstop",
	EV_DEFAULT,
	NULL,
	NULL,
	"stops eyestaff primary (beam) fire"
	);

Event EV_Player_InQueen2
	(
	"inqueen2",
	EV_DEFAULT,
	"b",
	"queentoggle",
	"toggle turning on queen2 shader in places"
	);

Event EV_Player_StealthToggle
	(
	"stealthtoggle",
	EV_DEFAULT,
	NULL,
	NULL,
	"toggles end flash effect -- not for script use"
	);

Event EV_Player_Stealth
	(
	"stealth",
	EV_DEFAULT,
	"b",
	"invisibleflag",
	"turns player invisibility on/off"
	);

Event EV_Player_SetLastFiredTime
	(
	"setlastfiredtime",
	EV_DEFAULT,
	NULL,
	NULL,
	"sets last fired time (for reticle fade)"
	);

Event EV_Player_DeadTime
	(
	"deadtime",
	EV_DEFAULT,
	"f",
	"timestop",
	"sets deadtime"
	);

Event EV_Player_SwimsInWater
	(
	"swimsinwater",
	EV_DEFAULT,
	"b",
	"swimstoggle",
	"toggles whether player swims (or runs) in water"
	);

Event EV_Player_HasMockTurtleShell
	(
	"hasmockturtleshell",
	EV_DEFAULT,
	"b",
	"shelltoggle",
	"toggles whether player has turtle shell (doesn't turn on animation)"
	);

Event EV_Player_RestoreWeapon
	(
	"restoreweapon",
	EV_DEFAULT,
	NULL,
	NULL,
	"restores weapon saved when player submerged"
	);

Event EV_Player_StartCoolItem
	(
	"startcoolitem",
	EV_DEFAULT,
	NULL,
	NULL,
	"Player is starting to show off the cool item"
	);

Event EV_Player_StopCoolItem
	(
	"stopcoolitem",
	EV_DEFAULT,
	NULL,
	NULL,
	"Player is starting to show off the cool item"
	);

Event EV_Player_ShowCoolItem
	(
	"showcoolitem",
	EV_DEFAULT,
	NULL,
	NULL,
	"Player is showing the cool item, actually display it"
	);

Event EV_Player_HideCoolItem
	(
	"hidecoolitem",
	EV_DEFAULT,
	NULL,
	NULL,
	"Player is finished showing the cool item, now hide it"
	);

Event EV_Player_SetDamageMultiplier
	(
	"damage_multiplier",
	EV_DEFAULT,
	"f",
	"damage_multiplier",
	"Sets the current damage multiplier"
	);

Event EV_Player_WaitForState
	(
	"waitForState",
	EV_DEFAULT,
	"s",
	"stateToWaitFor",
	"When set, the player will clear waitforplayer when this state is hit\nin the legs or torso."
	);

Event EV_Player_LogStats
	(
	"logstats",
	EV_CHEAT,
	"b",
	"state",
	"Turn on/off the debugging playlog"
	);

Event EV_Player_TakePain
	(
	"takepain",
	EV_DEFAULT,
	"b",
	"bool",
	"Set whether or not to take pain"
	);

Event EV_Player_SkipCinematic
	(
	"skipcinematic",
	EV_CONSOLE,
	NULL,
	NULL,
	"Skip the current cinematic"
	);

Event EV_Player_ResetHaveItem
	(
	"resethaveitem",
	EV_CONSOLE,
	"s",
	"weapon_name",
	"Resets the game var that keeps track that we have gotten this weapon"
	);

Event EV_Player_CheshireCatHelp
	(
	"cheshire",
	EV_CONSOLE,
	"s",
	"soundfile",
	"summon the cheshire cat"
	);

Event EV_Player_AllowCheshire
	(
	"allow_cheshire",
	EV_DEFAULT,
	"@fb",
	"time on_off",
	"allow summoning of the cheshire cat"
	);

Event EV_Player_FullStats
	(
	"full_stats",
	EV_DEFAULT,
	NULL,
	NULL,
	"gives the player full health & mana"
	);

static Vector min_box_8x8( -4, -4, -4 );
static Vector max_box_8x8( 4, 4, 4 );
static Vector min4x4( -4, -4, 0 );
static Vector max4x4x0( 4, 4, 0 );
static Vector max4x4x8( 4, 4, 8 );

inline ActiveWeapon::ActiveWeapon() {
	weapon = NULL;
	hand = WEAPON_ERROR;
}

movecontrolfunc_t Player::MoveStartFuncs[] = {
	NULL,                       // MOVECONTROL_USER,       // Quake style
	NULL,                       // MOVECONTROL_LEGS,       // Quake style, legs state system active
	NULL,                       // MOVECONTROL_ANIM,       // move based on animation, with full collision testing
	NULL,                       // MOVECONTROL_ABSOLUTE,   // move based on animation, with full collision testing but no turning
	&Player::StartHang,         // MOVECONTROL_HANGING,    // move based on animation, with full collision testing, hanging
	NULL,                       // MOVECONTROL_WALLHUG,    // move based on animation, with full collision testing, hanging
	&Player::StartMonkeyBars,   // MOVECONTROL_MONKEYBARS, // move based on animation, with full collision testing, monkey bars
	&Player::StartPipeCrawl,    // MOVECONTROL_PIPECRAWL,  // move based on animation, with full collision testing, crawling on pipe
	&Player::StartPipeCrawl,    // MOVECONTROL_PIPEHANG,   // move based on animation, with full collision testing, hanging from pipe
	&Player::StartStepUp,       // MOVECONTROL_STEPUP,
	&Player::RopeGrab,          // MOVECONTROL_ROPE_GRAB
	&Player::RopeRelease,       // MOVECONTROL_ROPE_RELEASE
	NULL,                       // MOVECONTROL_ROPE_MOVE
	&Player::StartPickup,       // MOVECONTROL_PICKUPENEMY
	&Player::StartPush,         // MOVECONTROL_PUSH
	&Player::StartClimbWall,    // MOVECONTROL_CLIMBWALL
	&Player::StartUseAnim,      // MOVECONTROL_USEANIM
	NULL,                       // MOVECONTROL_CROUCH
	&Player::StartLoopUseAnim,  // MOVECONTROL_LOOPUSEANIM
	&Player::SetupUseObject,    // MOVECONTROL_USEOBJECT
	&Player::StartCoolItemAnim, // MOVECONTROL_COOLOBJECT
	&Player::StartFakePlayer,   // MOVECONTROL_FAKEPLAYER
};

Player *g_player;

void Player::ResetDrownTime( void ) {
	Event *event;
	float  time;

	air_finished = level.time + 5.0 + mock_turtle_shell * 15.0;

	if ( waterlevel ) {
		if ( !breath_effect ) {
			breath_effect = new Animate;
			breath_effect->setModel( "fx_alicebreath.tik" );
			breath_effect->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" ), qtrue, vec_zero );
		} else {
			breath_effect->CancelEventsOfType( EV_Anim );
			breath_effect->CancelEventsOfType( EV_SetAlpha );
		}

		event = new Event( EV_Anim );
		event->AddString( "bubble_off" );
		breath_effect->ProcessEvent( event );

		time = mock_turtle_shell * 11.25 + 3.75;

		event = new Event( EV_Anim );
		event->AddString( "bubble_off" );
		breath_effect->PostEvent( event, time );

		event = new Event( EV_Anim );
		event->AddString( "bubble_on" );
		breath_effect->PostEvent( event, time );

		event = new Event( EV_SetAlpha );
		event->AddFloat( 1.0f );
		breath_effect->PostEvent( event, time );
	}
}

void Player::RestoreWeapon( Event *ev ) {
	Weapon *weapon;
	Event  *event;
	int     same;

	if ( waterlevel || !weapon_to_restore || !mock_turtle_shell ) {
		CancelEventsOfType( EV_Player_RestoreWeapon );
		return;
	}

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( weapon ) {
		same = Q_stricmp( weapon_to_restore->getName().c_str(), weapon->getName().c_str() );
		if ( !same ) {
			weapon_to_restore = NULL;
			return;
		}

		if ( groundentity ) {
			event = new Event( EV_Player_UseItem );
			event->AddString( weapon_to_restore->getName().c_str() );
			ProcessEvent( event );
			weapon_to_restore = NULL;
			return;
		}
	} else if ( groundentity ) {
		event = new Event( EV_Player_UseItem );
		event->AddString( weapon_to_restore->getName().c_str() );
		ProcessEvent( event );
		weapon_to_restore = NULL;
		return;
	}

	PostEvent( EV_Player_RestoreWeapon, 0.2f );
}

Condition<Player> Player::Conditions[] = {
	{ "default", &Player::returntrue },
	{ "SNEAK", &Player::checksneak },
	{ "RUN", &Player::checkrun },
	{ "WAS_RUNNING", &Player::checkwasrunning },
	{ "HOLSTERWEAPON", &Player::checkholsterweapon },
	{ "USE", &Player::checkuse },
	{ "LEFT", &Player::checkturnleft },
	{ "RIGHT", &Player::checkturnright },
	{ "FORWARD", &Player::checkforward },
	{ "BACKWARD", &Player::checkbackward },
	{ "STRAFE_LEFT", &Player::checkstrafeleft },
	{ "STRAFE_RIGHT", &Player::checkstraferight },
	{ "JUMP", &Player::checkjump },
	{ "RISE", &Player::checkrise },
	{ "CROUCH", &Player::checkcrouch },
	{ "DO_JUMP_FLIP", &Player::checkjumpflip },
	{ "ANIMDONE_LEGS", &Player::checkanimdone_legs },
	{ "ANIMDONE_TORSO", &Player::checkanimdone_torso },
	{ "CAN_TURN", &Player::checkcanturn },
	{ "CAN_MOVE_LEFT", &Player::checkcanmoveleft },
	{ "CAN_MOVE_RIGHT", &Player::checkcanmoveright },
	{ "CAN_MOVE_BACKWARD", &Player::checkcanmovebackward },
	{ "CAN_MOVE_FORWARD", &Player::checkcanmoveforward },
	{ "CAN_WALL_HUG", &Player::checkcanwallhug },
	{ "BLOCKED", &Player::checkblocked },
	{ "HANG_ATWALL", &Player::checkhangatwall },
	{ "TOUCHED_ROPE", &Player::checktouchrope },
	{ "ONROPE", &Player::checkonrope },
	{ "CAN_CLIMB_ROPE", &Player::checkcanclimbrope },
	{ "ONGROUND", &Player::checkonground },
	{ "SLOPE_22", &Player::check22degreeslope },
	{ "SLOPE_45", &Player::check45degreeslope },
	{ "RIGHT_LEG_HIGH", &Player::checkrightleghigh },
	{ "LEFT_LEG_HIGH", &Player::checkleftleghigh },
	{ "CAN_HANG_LEFT", &Player::checkcanhangleft },
	{ "CAN_HANG_RIGHT", &Player::checkcanhangright },
	{ "CAN_HANG", &Player::checkcanhang },
	{ "CAN_FALL", &Player::checkcanfall },
	{ "AT_DOOR", &Player::checkatdoor },
	{ "FALLING", &Player::checkfalling },
	{ "HARD_IMPACT", &Player::checkhardimpact },
	{ "CAN_GRAB_LEDGE", &Player::checkcangrabledge },
	{ "LEDGE_HEIGHT", &Player::checkledgeheight },
	{ "CAN_GRAB_PIPE", &Player::checkcangrabpipe },
	{ "CAN_GRAB_MONKEYBARS", &Player::checkcangrabmonkeybar },
	{ "CAN_PULLUP", &Player::checkcanpullup },
	{ "KILLED", &Player::checkdead },
	{ "HEALTH", &Player::checkhealth },
	{ "PAIN", &Player::checkpain },
	{ "PAIN_TYPE", &Player::checkpaintype },
	{ "PAIN_DIRECTION", &Player::checkpaindirection },
	{ "PAIN_THRESHOLD", &Player::checkpainthreshold },
	{ "PAIN_ACCUMULATED", &Player::checkaccumulatedpain },
	{ "KNOCKDOWN", &Player::checkknockdown },
	{ "LEGS", &Player::checklegsstate },
	{ "TORSO", &Player::checktorsostate },
	{ "AT_USEANIM", &Player::checkatuseanim },
	{ "TOUCHEDUSEANIM", &Player::checktouchuseanim },
	{ "FINISHEDUSEANIM", &Player::checkuseanimfinished },
	{ "AT_USEOBJECT", &Player::checkatuseobject },
	{ "LOOP_USEOBJECT", &Player::checkloopuseobject },
	{ "CAN_PUSH", &Player::checkpush },
	{ "CAN_PULL", &Player::checkpull },
	{ "AT_LADDER", &Player::checkladder },
	{ "FEET_AT_LADDER", &Player::checkfeetatladder },
	{ "CAN_CLIMB_LADDER", &Player::checkcanclimbladder },
	{ "CAN_STAND", &Player::checkcanstand },
	{ "CHANCE", &Player::checkchance },
	{ "FACING_UP_SLOPE", &Player::checkfacingupslope },
	{ "FACING_DOWN_SLOPE", &Player::checkfacingdownslope },
	{ "TURNED_LEFT", &Player::checkturnedleft },
	{ "TURNED_RIGHT", &Player::checkturnedright },
	{ "PICKUP_ENEMY", &Player::checkpickupenemy },
	{ "SOLID_FORWARD", &Player::checksolidforward },
	{ "GOT_COOL_ITEM", &Player::checkcoolitem },
	{ "GROUNDENTITY", &Player::checkgroundentity },
	{ "ALTITUDE", &Player::checkaltitude },
	{ "ON_FIRE", &Player::checkonfire },
	{ "CHESSPUZZLE", &Player::checkchesspuzzle },
	{ "FAKEPLAYERACTIVE", &Player::checkfakeplayeractive },
	{ "STATETIME_LEGS", &Player::checkstatetimelegs },
	{ "RAGE", &Player::checkgotragebox },
	{ "IS_GRABBED", &Player::checkisgrabbed },
	{ "LOOKINGGLASS", &Player::checkgotlookingglass },
	{ "VANGLECHANGE", &Player::checkVangleChange },
	{ "TEA", &Player::checkgotgrasshoppertea },
	{ "FROZEN", &Player::checkfrozen },
	{ "IN_WATER", &Player::checkinwater },
	{ "SWIMS_IN_WATER", &Player::checkswimsinwater },
	{ "ATTACKRIGHT", &Player::checkattack },
	{ "ATTACKRIGHTBUTTON", &Player::checkattackbutton },
	{ "ATTACK_ALTERNATE", &Player::checkattackalternate },
	{ "ATTACK_ALTERNATEBUTTON", &Player::checkattackalternatebutton },
	{ "HAS_WEAPON", &Player::checkhasweapon },
	{ "NEW_WEAPON", &Player::checknewweapon },
	{ "IS_NEW_WEAPON", &Player::checkuseweapon },
	{ "IS_WEAPON_ACTIVE", &Player::checkweaponactive },
	{ "IS_WEAPON_READY_TO_FIRE", &Player::checkweaponreadytofire },
	{ "IS_CURRENT_WEAPON_MANA_OK", &Player::checkcurrentweaponmana },
	{ "IS_CURRENT_WEAPON_READY_TO_FIRE", &Player::checkcurrentweaponreadytofire },
	{ "IS_WEAPON_READY_TO_FIRE_NOSOUND", &Player::checkweaponreadytofire_nosound },
	{ "PUTAWAYRIGHT", &Player::checkputaway },
	{ "TARGET_ACQUIRED", &Player::checktargetacquired },
	{ "ANY_WEAPON_ACTIVE", &Player::checkanyweaponactive },
	{ "ATTACK_BLOCKED", &Player::checkattackblocked },
	{ "STATE_ACTIVE", &Player::checkstatename },
	{ "BLOCK_DELAY", &Player::checkblockdelay },
	{ "CHECKHOLSTERDONE", &Player::checkholstercomplete },
	{ "MUZZLE_CLEAR", &Player::checkmuzzleclear },
	{ "HAS_AMMO", &Player::checkweaponhasammo },
	{ "SPECIALMOVE", &Player::checkspecialmove },
	{ "WEAPONS_HOLSTERED", &Player::checkweaponsholstered },
	{ "ENV_THERMAL", &Player::checkInThermal },
	{ "ENV_SLIDING", &Player::checkSliding },
	{ "ENV_SLICK", &Player::checkSlick },
	{ NULL, NULL }
};

CLASS_DECLARATION( Sentient, Player, "player" ) {
	{ &EV_ClientMove, &Player::ClientThink },
	{ &EV_ClientEndFrame, &Player::EndFrame },
	{ &EV_Player_EndLevel, &Player::EndLevel },
	{ &EV_Player_UseItem, &Player::EventUseItem },
	{ &EV_Player_GiveCheat, &Player::GiveCheat },
	{ &EV_Player_GiveWeaponCheat, &Player::GiveWeaponCheat },
	{ &EV_Player_GiveAllCheat, &Player::GiveAllCheat },
	{ &EV_Player_DevGodCheat, &Player::GodCheat },
	{ &EV_Player_DevNoTargetCheat, &Player::NoTargetCheat },
	{ &EV_Player_DevNoClipCheat, &Player::NoclipCheat },
	{ &EV_Player_GameVersion, &Player::GameVersion },
	{ &EV_Player_NextWeapon, &Player::GetNextWeapon },
	{ &EV_Player_PrevWeapon, &Player::GetPrevWeapon },
	{ &EV_Player_DumpState, &Player::DumpState },
	{ &EV_Player_ForceTorsoState, &Player::ForceTorsoState },
	{ &EV_Player_Fov, &Player::Fov },
	{ &EV_Kill, &Player::Kill },
	{ &EV_Player_Dead, &Player::Dead },
	{ &EV_Player_SpawnEntity, &Player::SpawnEntity },
	{ &EV_Player_SpawnActor, &Player::SpawnActor },
	{ &EV_Player_Respawn, &Player::Respawn },
	{ &EV_Player_DoUse, &Player::DoUse },
	{ &EV_Pain, &Player::Pain },
	{ &EV_Killed, &Player::Killed },
	{ &EV_Gib, &Player::GibEvent },
	{ &EV_GotKill, &Player::GotKill },
	{ &EV_Player_TestThread, &Player::TestThread },
	{ &EV_Player_PowerupTimer, &Player::SetPowerupTimer },
	{ &EV_Player_UpdatePowerupTimer, &Player::UpdatePowerupTimer },
	{ &EV_Player_ResetState, &Player::ResetState },
	{ &EV_Player_WhatIs, &Player::WhatIs },
	{ &EV_Player_ActorInfo, &Player::ActorInfo },
	{ &EV_Player_KillEnt, &Player::KillEnt },
	{ &EV_Player_RemoveEnt, &Player::RemoveEnt },
	{ &EV_Player_KillClass, &Player::KillClass },
	{ &EV_Player_RemoveClass, &Player::RemoveClass },
	{ &EV_Player_AttackEnd, &Player::AttackEndEvent },
	{ &EV_Player_AnimLoop_Legs, &Player::EndAnim_Legs },
	{ &EV_Player_AnimLoop_Torso, &Player::EndAnim_Torso },
	{ &EV_Player_Jump, &Player::Jump },
	{ &EV_Sentient_JumpXY, &Player::JumpXY },
	{ &EV_Player_ActivateNewWeapon, &Player::ActivateNewWeapon },
	{ &EV_Player_DeactivateWeapon, &Player::DeactivateWeapon },
	{ &EV_Player_SwipeOn, &Player::SwipeOn },
	{ &EV_Player_SwipeOff, &Player::SwipeOff },
	{ &EV_Player_SetHeadTarget, &Player::SetHeadTarget },
	{ &EV_Player_ListInventory, &Player::ListInventoryEvent },
	{ &EV_Player_ClearTarget, &Player::ClearTarget },
	{ &EV_Player_ActivateShield, &Player::ActivateShield },
	{ &EV_Player_DeactivateShield, &Player::DeactivateShield },
	{ &EV_Player_AdjustTorso, &Player::AdjustTorso },
	{ &EV_Player_EvaluateTorsoAnim, &Player::EvaluateTorsoAnim },
	{ &EV_Player_NextPainTime, &Player::NextPainTime },
	{ &EV_Player_StepUp, &Player::StepUp },
	{ &EV_Player_Turn, &Player::Turn },
	{ &EV_Player_TurnUpdate, &Player::TurnUpdate },
	{ &EV_Player_TurnLegs, &Player::TurnLegs },
	{ &EV_Player_FinishUseAnim, &Player::FinishUseAnim },
	{ &EV_Sentient_SetMouthAngle, &Player::SetMouthAngle },
	{ &EV_Player_Holster, &Player::Holster },
	{ &EV_Player_StartUseObject, &Player::StartUseObject },
	{ &EV_Player_FinishUseObject, &Player::FinishUseObject },
	{ &EV_Player_WatchActor, &Player::WatchActor },
	{ &EV_Player_StopWatchingActor, &Player::StopWatchingActor },
	{ &EV_Player_PutawayWeapon, &Player::PutawayWeapon },
	{ &EV_Player_Weapon, &Player::WeaponCommand },
	{ &EV_Player_Done, &Player::PlayerDone },
	{ &EV_Player_StartCoolItem, &Player::StartCoolItem },
	{ &EV_Player_StopCoolItem, &Player::StopCoolItem },
	{ &EV_Player_ShowCoolItem, &Player::ShowCoolItem },
	{ &EV_Player_HideCoolItem, &Player::HideCoolItem },
	{ &EV_Player_SetDamageMultiplier, &Player::SetDamageMultiplier },
	{ &EV_Player_WaitForState, &Player::WaitForState },
	{ &EV_Player_LogStats, &Player::LogStats },
	{ &EV_Player_TakePain, &Player::SetTakePain },
	{ &EV_Player_SkipCinematic, &Player::SkipCinematic },
	{ &EV_Player_ResetHaveItem, &Player::ResetHaveItem },
	{ &EV_Show, &Player::PlayerShowModel },
	{ &EV_Player_KnifeAttack, &Player::KnifeAttackEvent },
	{ &EV_Player_ClearThermal, &Player::ClearThermalEvent },
	{ &EV_Player_ClearCatMessage, &Player::ClearCatMessage },
	{ &EV_Player_ChessPuzzle, &Player::SetChessPuzzle },
	{ &EV_Player_DeadTime, &Player::DeadTime },
	{ &EV_Player_SetLastFiredTime, &Player::SetLastFiredTime },
	{ &EV_Player_BossLevel, &Player::BossLevel },
	{ &EV_Player_IceWandAttack, &Player::IceWandAttackEvent },
	{ &EV_Player_JacksAttack, &Player::JacksAttackEvent },
	{ &EV_Player_KillAllDemons, &Player::KillAllDemons },
	{ &EV_Player_DeadTimeWatch, &Player::DeadTimeWatch },
	{ &EV_Player_JacksSecondaryAttack, &Player::JacksSecondaryAttackEvent },
	{ &EV_Player_EyestaffBeamStop, &Player::EyestaffAttackStop },
	{ &EV_Player_EyestaffSkyAttack, &Player::EyestaffSkyAttack },
	{ &EV_Player_EyestaffSkyStop, &Player::EyestaffSkyStop },
	{ &EV_Player_InQueen2, &Player::InQueen2 },
	{ &EV_Player_Stealth, &Player::Stealth },
	{ &EV_Player_StealthToggle, &Player::StealthToggle },
	{ &EV_Player_MalletAttack, &Player::MalletAttackEvent },
	{ &EV_Player_SwimsInWater, &Player::SwimsInWater },
	{ &EV_Player_HasMockTurtleShell, &Player::HasMockTurtleShell },
	{ &EV_Player_RestoreWeapon, &Player::RestoreWeapon },
	{ &EV_Player_CheshireCatHelp, &Player::CheshireCatHelp },
	{ &EV_Player_AllowCheshire, &Player::AllowCatHelp },
	{ &EV_Player_FullStats, &Player::FullStats },
	{ NULL, NULL }
};
qboolean Player::checkturnleft( Conditional &condition ) {
	float yaw;

	yaw = SHORT2ANGLE( last_ucmd.angles[YAW] + client->ps.delta_angles[YAW] );

	return (qboolean)( angledist( old_v_angle[YAW] - yaw ) < -8.0f );
}

qboolean Player::checkturnright( Conditional &condition ) {
	float yaw;

	yaw = SHORT2ANGLE( last_ucmd.angles[YAW] + client->ps.delta_angles[YAW] );

	return (qboolean)( angledist( old_v_angle[YAW] - yaw ) > 8.0f );
}

qboolean Player::checkforward( Conditional &condition ) {
#ifdef ALICE_VITA
	if ( movecontrol == MOVECONTROL_HANGING ) {
		if ( vita_hang( last_ucmd.forwardmove, last_ucmd.rightmove, last_ucmd.upmove ) != VITA_PULL )
			return qfalse;
		// HANG_IDLE tests +FORWARD even when forward was held before grabbing.
		condition.clearPrevious();
		return qtrue;
	}
#endif
	return (qboolean)( last_ucmd.forwardmove > 0 );
}

qboolean Player::checkbackward( Conditional &condition ) {
#ifdef ALICE_VITA
	if ( movecontrol == MOVECONTROL_HANGING )
		return (qboolean)( vita_hang( last_ucmd.forwardmove, last_ucmd.rightmove, last_ucmd.upmove ) == VITA_DROP );
#endif
	return (qboolean)( last_ucmd.forwardmove < 0 );
}

qboolean Player::checkstrafeleft( Conditional &condition ) {
#ifdef ALICE_VITA
	if ( movecontrol == MOVECONTROL_HANGING )
		return (qboolean)( vita_hang( last_ucmd.forwardmove, last_ucmd.rightmove, last_ucmd.upmove ) == VITA_SHIMMY_LEFT );
#endif
	return (qboolean)( last_ucmd.rightmove < 0 );
}

qboolean Player::checkstraferight( Conditional &condition ) {
#ifdef ALICE_VITA
	if ( movecontrol == MOVECONTROL_HANGING )
		return (qboolean)( vita_hang( last_ucmd.forwardmove, last_ucmd.rightmove, last_ucmd.upmove ) == VITA_SHIMMY_RIGHT );
#endif
	return (qboolean)( last_ucmd.rightmove > 0 );
}

qboolean Player::checkrise( Conditional &condition ) {
	if ( ( do_rise ) && ( velocity.z > 32 ) ) {
		return qtrue;
	}

	do_rise = qfalse;
	return qfalse;
}

qboolean Player::checkjump( Conditional &condition ) {
	if ( level.playerfrozen || level.cinematic || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	return (qboolean)( last_ucmd.upmove > 0 );
}


qboolean Player::checkjumpflip( Conditional &condition ) {
	return (qboolean)( velocity.z < ( sv_gravity->value * 0.5 ) );
}

qboolean Player::checkanimdone_legs( Conditional &condition ) {
	return (qboolean)animdone_Legs;
}

qboolean Player::checkanimdone_torso( Conditional &condition ) {
	return (qboolean)animdone_Torso;
}

qboolean Player::checkattack( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	if ( last_ucmd.buttons & BUTTON_ATTACKRIGHT ) {
		last_attack_button = BUTTON_ATTACKRIGHT;
		return (qboolean)( GetActiveWeapon( WEAPON_RIGHT ) != NULL );
	}

	return qfalse;
}

qboolean Player::checkattackbutton( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	return (qboolean)( last_ucmd.buttons & BUTTON_ATTACKRIGHT );
}

qboolean Player::checkattackalternate( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	if ( last_ucmd.buttons & BUTTON_ATTACKLEFT ) {
		last_attack_button = BUTTON_ATTACKLEFT;
		return (qboolean)( GetActiveWeapon( WEAPON_RIGHT ) != NULL );
	}

	return qfalse;
}

qboolean Player::checkattackalternatebutton( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	return (qboolean)( last_ucmd.buttons & BUTTON_ATTACKLEFT );
}

void Player::ClearThermalEvent( Event *ev ) {
	if ( client ) {
		client->ps.pm_flags &= ~PMF_THERMAL;
	}
}

void Player::ClearCatMessage( Event *ev ) {
	cat_message = "";
}

void Player::SetLastFiredTime( Event *ev ) {
	last_fired_time = level.time;
}

void Player::StealthToggle( Event *ev ) {
	Animate *effect;
	Event   *event;

	if ( stealth_toggle_time > 0 ) {
		if ( edict->s.renderfx2 & RF2_STEALTH ) {
			edict->s.renderfx2 &= ~RF2_STEALTH;
			stealth_toggle_time -= 0.05;
			PostEvent( EV_Player_StealthToggle, 0.5 - stealth_toggle_time );
		} else {
			edict->s.renderfx2 |= RF2_STEALTH;
			PostEvent( EV_Player_StealthToggle, stealth_toggle_time );
		}
	} else {
		stealth_toggle_time = 0;
		edict->s.renderfx2 &= ~RF2_STEALTH;
		if ( !level.cinematic && !level.died_already && !level.intermissiontime ) {
			level.m_fade_time_start = 0.5f;
			level.m_fade_time = 0.5f;
			level.m_fade_color[0] = 1;
			level.m_fade_color[1] = 1;
			level.m_fade_color[2] = 1;
			level.m_fade_alpha = 1;
			level.m_fade_type = fadein;
			level.m_fade_style = alphablend;
		}

		effect = new Animate;
		effect->setModel( "fx_lookingglass.tik" );
		effect->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "origin" ), qtrue, vec_zero );
		effect->allow_deadtime = false;

		event = new Event( EV_Anim );
		event->AddString( "endsplash" );
		effect->PostEvent( event, FRAMETIME );
		effect->PostEvent( EV_Remove, FRAMETIME * 9 );
	}
}

void Player::KillAllDemons( Event *ev ) {
	gentity_t *ed;

	for ( ed = edict->next; ed && ( ed != edict ); ed = ed->next ) {
		if ( ed->entity &&
			( !Q_stricmp( ed->entity->model.c_str(), "models/c_demon_king.tik" ) ||
				!Q_stricmp( ed->entity->model.c_str(), "models/c_demon_lesser.tik" ) ||
				!Q_stricmp( ed->entity->model.c_str(), "models/c_demon_normal.tik" ) ) ) {
			( (Actor *)ed->entity )->ready_to_die = qtrue;
		}
	}
}

void Player::EyestaffAttackStop( Event *ev ) {
	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon ) {
		weapon->ProcessEvent( EV_EyebeamStop );
	}
}

void Player::EyestaffSkyStop( Event *ev ) {
	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon ) {
		weapon->ProcessEvent( EV_EyebeamSkyStop );
	}
}

void Player::EyestaffSkyAttack( Event *ev ) {
	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon ) {
		weapon->ProcessEvent( EV_EyebeamSkyAttack );
	}
}

bool Player::HasAutoTarget( void ) {
	return auto_target;
}

qboolean Player::checksneak( Conditional &condition ) {
	return (qboolean)( ( last_ucmd.buttons & BUTTON_SNEAK ) != 0 );
}

qboolean Player::checkrun( Conditional &condition ) {
	return (qboolean)( ( last_ucmd.buttons & BUTTON_RUN ) != 0 );
}

qboolean Player::checkwasrunning( Conditional &condition ) {
	return (qboolean)( pm_lastruntime > MINIMUM_RUNNING_TIME );
}

qboolean Player::checkholsterweapon( Conditional &condition ) {
	return (qboolean)( ( last_ucmd.buttons & BUTTON_HOLSTERWEAPON ) != 0 );
}

qboolean Player::checkuse( Conditional &condition ) {
	if ( rope_grabbed ) {
		return (qboolean)( ( last_ucmd.buttons & BUTTON_ATTACKLEFT ) != 0 );
	}

	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	return (qboolean)( ( last_ucmd.buttons & BUTTON_USE ) != 0 );
}

void Player::SetChessPuzzle( Event *ev ) {
	if ( ev->GetInteger( 1 ) ) {
		poweruptype |= POWERUP_CHESSPUZZLE;
	} else {
		poweruptype &= ~POWERUP_CHESSPUZZLE;
	}
}

void Player::BossLevel( Event *ev ) {
	if ( ev->NumArgs() > 0 ) {
		level.boss_level = (qboolean)ev->GetInteger( 1 );
	} else {
		level.boss_level = qtrue;
	}
}

void Player::DeadTime( Event *ev ) {
	level.DeadTime( ev->GetFloat( 1 ) );

	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( weapon ) {
		dead_time = weapon->cycle_time[FIRE_PRIMARY] + level.time;
	} else {
		dead_time = level.time;
	}
}

void Player::SwimsInWater( Event *ev ) {
	swims_in_water = ( ev->GetInteger( 1 ) != 0 );
}

void Player::HasMockTurtleShell( Event *ev ) {
	mock_turtle_shell = ( ev->GetInteger( 1 ) != 0 );
}

void Player::Stealth( Event *ev ) {
	if ( ev->GetInteger( 1 ) ) {
		edict->s.renderfx2 |= RF2_STEALTH;
		stealthy = true;
		stealth_toggle_time = 0;
	} else {
		stealthy = false;
		stealth_toggle_time = 0.5f;
		ProcessEvent( EV_Player_StealthToggle );
	}
}

void Player::InQueen2( Event *ev ) {
	in_queen2 = ( ev->GetInteger( 1 ) != 0 );
	if ( in_queen2 ) {
		edict->s.renderfx2 |= RF2_QUEEN2;
	}
}

qboolean Player::checkcanmoveleft( Conditional &condition ) {
	if ( condition.numParms() ) {
		return (qboolean)( move_left_dist >= atof( condition.getParm( 1 ) ) );
	}

	return (qboolean)( move_left_dist > 1.0f );
}

qboolean Player::checkcanmoveright( Conditional &condition ) {
	if ( condition.numParms() ) {
		return (qboolean)( move_right_dist >= atof( condition.getParm( 1 ) ) );
	}

	return (qboolean)( move_right_dist > 1.0f );
}

qboolean Player::checkcanmovebackward( Conditional &condition ) {
	if ( condition.numParms() ) {
		return (qboolean)( move_backward_dist >= atof( condition.getParm( 1 ) ) );
	}

	return (qboolean)( move_backward_dist > 1.0f );
}

qboolean Player::checkcanmoveforward( Conditional &condition ) {
	if ( condition.numParms() ) {
		return (qboolean)( move_forward_dist >= atof( condition.getParm( 1 ) ) );
	}

	return (qboolean)( move_forward_dist > 1.0f );
}

qboolean Player::checkcanwallhug( Conditional &condition ) {
	trace_t trace;
	Vector  start( origin.x, origin.y, origin.z + 4 );
	Vector  end( start - yaw_forward * 15.0f );

	while ( end.z < absmax.z - 4.0f ) {
		trace = G_Trace( start, min_box_8x8, max_box_8x8, end, this, MASK_DEADSOLID, qtrue, "checkcanwallhug" );
		if ( ( trace.fraction == 1.0f ) || ( trace.ent->entity->getSolidType() != SOLID_BSP ) ) {
			return qfalse;
		}

		start.z += 16.0f;
		end.z += 16.0f;
	}

	return qtrue;
}

qboolean Player::checkblocked( Conditional &condition ) {
	int test_moveresult;

	test_moveresult = moveresult;

	if ( flags & FL_IMMOBILE )
		test_moveresult = MOVERESULT_BLOCKED;

	if ( condition.numParms() ) {
		return (qboolean)( test_moveresult >= atoi( condition.getParm( 1 ) ) );
	}

	return (qboolean)( test_moveresult >= MOVERESULT_BLOCKED );
}

qboolean Player::checkhangatwall( Conditional &condition ) {
	trace_t trace;

	Vector end( centroid + yaw_forward * 16.0f );

	trace = G_Trace( centroid, Vector( mins.x, mins.y, -8 ), Vector( maxs.x, maxs.y, 8 ),
		end, this, MASK_DEADSOLID, qtrue, "Player::checkhangatwall" );
	return (qboolean)( trace.fraction < 0.7f );
}

qboolean Player::checkcanhang( Conditional &condition ) {
	trace_t trace;
	Entity *ent;

	Vector end( origin + yaw_forward * 16.0f );

	trace = G_Trace( origin, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "Player::checkcanhang" );
	if ( trace.ent && trace.ent->entity ) {
		for ( ent = trace.ent->entity; ent; ent = ent->bindmaster ) {
			if (
				( ent->velocity.length() ) ||
				( ent->avelocity.length() ) ||
				( ent->getMoveType() == MOVETYPE_PENDULUM ) ) {
				return qfalse;
			}
		}
	}

	if ( ledgeheight_right == MIN_Z )
		return qfalse;

	if ( ledgeheight_left == MIN_Z )
		return qfalse;

	if ( !trace.ent )
		return qfalse;

	return qtrue;
}


qboolean Player::checkcanhangleft( Conditional &condition ) {
	trace_t trace;

	Vector move( origin.x + 13 * yaw_left.x, origin.y + 13 * yaw_left.y, origin.z );

	trace = G_Trace( origin, mins, maxs, move, this, MASK_DEADSOLID, qtrue, "Player::checkcanhangleft" );
	if ( trace.fraction < 1.0f ) {
		return qfalse;
	}

	Vector lefthand( lefthand_pos + move - origin );
	Vector end( lefthand + yaw_forward * 8.0f );

	lefthand.z -= 4;
	end.z -= 4;

	trace = G_Trace( lefthand, vec_zero, vec_zero, end, this, MASK_DEADSOLID, qtrue, "Player::checkcanhangleft" );
	if ( !( ( trace.startsolid ) || ( trace.fraction < 1.0f ) ) ) {
		return qfalse;
	}

	lefthand.z += 8;
	end.z += 8;

	trace = G_Trace( lefthand, vec_zero, vec_zero, end, this, MASK_DEADSOLID, qtrue, "Player::checkcanhangleft" );
	return (qboolean)!( ( trace.startsolid ) || ( trace.fraction < 1.0f ) );
}

qboolean Player::checkcanhangright( Conditional &condition ) {
	trace_t trace;

	Vector move( origin.x - 13 * yaw_left.x, origin.y - 13 * yaw_left.y, origin.z );

	trace = G_Trace( origin, mins, maxs, move, this, MASK_DEADSOLID, qtrue, "Player::checkcanhangright" );
	if ( trace.fraction < 1.0f ) {
		return qfalse;
	}

	Vector righthand( righthand_pos + move - origin );
	Vector end( righthand + yaw_forward * 8.0f );

	righthand.z -= 4;
	end.z -= 4;

	trace = G_Trace( righthand, vec_zero, vec_zero, end, this, MASK_DEADSOLID, qtrue, "Player::checkcanhangright" );
	if ( !( ( trace.startsolid ) || ( trace.fraction < 1.0f ) ) ) {
		return qfalse;
	}

	righthand.z += 8;
	end.z += 8;

	trace = G_Trace( righthand, vec_zero, vec_zero, end, this, MASK_DEADSOLID, qtrue, "Player::checkcanhangright" );
	return (qboolean)!( ( trace.startsolid ) || ( trace.fraction < 1.0f ) );
}

qboolean Player::checktouchrope( Conditional &condition ) {
	return (qboolean)( rope_touch != NULL );
}

qboolean Player::checkonrope( Conditional &condition ) {
	return (qboolean)( rope_grabbed != NULL );
}

qboolean Player::checkcanclimbrope( Conditional &condition ) {
	if ( rope_grabbed ) {
		return (qboolean)( rope_grabbed->CanClimb( atof( condition.getParm( 1 ) ) ) );
	}
	return qfalse;
}

qboolean Player::checkonground( Conditional &condition ) {
	return client->ps.walking;
}

qboolean Player::check22degreeslope( Conditional &condition ) {
	if ( client->ps.walking && client->ps.groundPlane && ( client->ps.groundTrace.plane.normal[2] < SLOPE_22_MAX ) &&
		( client->ps.groundTrace.plane.normal[2] >= SLOPE_22_MIN ) ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Player::check45degreeslope( Conditional &condition ) {
	if ( client->ps.walking && client->ps.groundPlane && ( client->ps.groundTrace.plane.normal[2] < SLOPE_45_MAX ) &&
		( client->ps.groundTrace.plane.normal[2] >= SLOPE_45_MIN ) ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkrightleghigh( Conditional &condition ) {
	float groundyaw;
	float yawdelta;
	int   which;

	groundyaw = (int)vectoyaw( client->ps.groundTrace.plane.normal );
	yawdelta = anglemod( v_angle.y - groundyaw );
	which = ( (int)yawdelta + 45 ) / 90;

	return (qboolean)( which == 3 );
}

qboolean Player::checkleftleghigh( Conditional &condition ) {
	float groundyaw;
	float yawdelta;
	int   which;

	groundyaw = (int)vectoyaw( client->ps.groundTrace.plane.normal );
	yawdelta = anglemod( v_angle.y - groundyaw );
	which = ( (int)yawdelta + 45 ) / 90;

	return (qboolean)( which == 1 );
}

qboolean Player::checkfacingupslope( Conditional &condition ) {
	float groundyaw;
	float yawdelta;
	int   which;

	groundyaw = (int)vectoyaw( client->ps.groundTrace.plane.normal );
	yawdelta = anglemod( v_angle.y - groundyaw );
	which = ( (int)yawdelta + 45 ) / 90;

	return (qboolean)( which == 2 );
}

qboolean Player::checkfacingdownslope( Conditional &condition ) {
	float groundyaw;
	float yawdelta;
	int   which;

	groundyaw = (int)vectoyaw( client->ps.groundTrace.plane.normal );
	yawdelta = anglemod( v_angle.y - groundyaw );
	which = ( (int)yawdelta + 45 ) / 90;

	return (qboolean)( ( which == 0 ) || ( which == 4 ) );
}

qboolean Player::checkfalling( Conditional &condition ) {
	return (qboolean)falling;
}

qboolean Player::checkgroundentity( Conditional &condition ) {
	return (qboolean)( groundentity != NULL );
}

qboolean Player::checkhardimpact( Conditional &condition ) {
	return (qboolean)hardimpact;
}

qboolean Player::checkcanfall( Conditional &condition ) {
	return (qboolean)canfall;
}

qboolean Player::checkatdoor( Conditional &condition ) {
	// Check if the player is at a door
	Entity *ent;

	ent = atobject;

	if ( ent && checkInheritance( &Door::ClassInfo, ent->classinfo() ) ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkatuseanim( Conditional &condition ) {
	// Check if the player is at a useanim
	if ( atobject && checkInheritance( &UseAnim::ClassInfo, atobject->classinfo() ) ) {
		return (qboolean)( (UseAnim *)(Entity *)atobject )->canBeUsed( this );
	}

	return qfalse;
}

qboolean Player::checktouchuseanim( Conditional &condition ) {
	if ( toucheduseanim ) {
		return (qboolean)( (UseAnim *)(Entity *)toucheduseanim )->canBeUsed( this );
	}

	return qfalse;
}

qboolean Player::checkuseanimfinished( Conditional &condition ) {
	return (qboolean)( useanim_numloops <= 0 );
}

qboolean Player::checkatuseobject( Conditional &condition ) {
	// Check if the player is at a useanim
	if ( atobject && checkInheritance( &UseObject::ClassInfo, atobject->classinfo() ) ) {
		return (qboolean)( (UseObject *)(Entity *)atobject )->canBeUsed( origin, yaw_forward );
	}

	return qfalse;
}

qboolean Player::checkloopuseobject( Conditional &condition ) {
	// Check if the player is at a useanim
	if ( useitem_in_use && checkInheritance( &UseObject::ClassInfo, useitem_in_use->classinfo() ) ) {
		return (qboolean)( (UseObject *)(Entity *)useitem_in_use )->Loop();
	}

	return qfalse;
}

qboolean Player::checkcangrabledge( Conditional &condition ) {
	float old_hang_pullup_distance;
	float hang_pullup_distance;
	float deltaleft;
	float deltaright;
	bool  hangleft;
	bool  hangright;

	if ( velocity.z < -500 ) {
		return qfalse;
	}

	if ( ( ledgeheight_left <= MIN_Z ) || ( ledgeheight_right <= MIN_Z ) ) {
		return qfalse;
	}

	if ( groundentity ) {
		deltaleft = ledgeheight_left - origin.z - 128.0f;
		deltaright = ledgeheight_right - origin.z - 128.0f;

		return (qboolean)( ( Q_fabs( deltaleft ) < 1.1f ) && ( Q_fabs( deltaright ) < 1.1f ) );
	}

#define WALL_FUDGE_FACTOR 5
	hang_pullup_distance = lefthand_pos.z;
	old_hang_pullup_distance = hang_pullup_distance - origin.z + oldorigin.z;
	if ( hang_pullup_distance > old_hang_pullup_distance ) {
		hangleft = ( hang_pullup_distance >= ledgeheight_left ) && ( ledgeheight_left + WALL_FUDGE_FACTOR >= old_hang_pullup_distance );
	} else {
		hangleft = ( old_hang_pullup_distance >= ledgeheight_left ) && ( ledgeheight_left + WALL_FUDGE_FACTOR >= hang_pullup_distance );
	}

	hang_pullup_distance = righthand_pos.z;
	old_hang_pullup_distance = hang_pullup_distance - origin.z + oldorigin.z;
	if ( hang_pullup_distance > old_hang_pullup_distance ) {
		hangright = ( hang_pullup_distance >= ledgeheight_right ) && ( ledgeheight_right + WALL_FUDGE_FACTOR >= old_hang_pullup_distance );
	} else {
		hangright = ( old_hang_pullup_distance >= ledgeheight_right ) && ( ledgeheight_right + WALL_FUDGE_FACTOR >= hang_pullup_distance );
	}

	if ( hangleft && hangright ) {
		Vector  start;
		Vector  end;
		trace_t trace;

		start = origin;
		end = origin;
		start.z = ledgeheight_left - size.z;
		end.z = ledgeheight_right - size.z;

		trace = G_Trace( start, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "Player::checkcangrabledge" );
		if ( ( trace.fraction < 1.0f ) || trace.allsolid || trace.startsolid ) {
			gi.DPrintf( "failed due to checkcangrabledge trace\n" );
			return qfalse;
		}

		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkledgeheight( Conditional &condition ) {
	float deltaleft;
	float deltaright;
	float minclimbheight;
	float maxclimbheight;

	if ( ( ledgeheight_left <= MIN_Z ) || ( ledgeheight_right <= MIN_Z ) ) {
		return qfalse;
	}

	if ( condition.numParms() != 2 ) {
		error( "checkledgeheight", "CAN_CLIMB requires 2 parameters.\n" );
	}

	minclimbheight = atof( condition.getParm( 1 ) );
	maxclimbheight = atof( condition.getParm( 2 ) );

	deltaleft = Q_fabs( ledgeheight_left - origin.z );
	deltaright = Q_fabs( ledgeheight_right - origin.z );

	if ( Q_fabs( deltaright - deltaleft ) < 1.1f ) {
		deltaright = max( deltaleft, deltaright );
		deltaleft = deltaright;
	}

	if ( ( deltaleft > minclimbheight ) && ( deltaleft <= maxclimbheight ) &&
		( deltaright > minclimbheight ) && ( deltaright <= maxclimbheight ) ) {
		trace_t trace;
		Vector  end( origin + yaw_forward * 24.0f );

		trace = G_Trace( origin, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "Player::checkledgeheight" );

		Vector start( trace.endpos );
		end = start;
		end.z = min( ledgeheight_left, ledgeheight_right );

		trace = G_Trace( start, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "Player::checkledgeheight" );
		return (qboolean)( trace.fraction == 1.0f );
	}

	return qfalse;
}

qboolean Player::checkcangrabpipe( Conditional &condition ) {
	return (qboolean)( horizontalpipe != NULL );
}

qboolean Player::checkcangrabmonkeybar( Conditional &condition ) {
	float old_hang_pullup_distance;
	float hang_pullup_distance;
	float deltaleft;
	float deltaright;
	bool  hangleft;
	bool  hangright;

	if ( ( monkeybar_left <= MIN_Z ) || ( monkeybar_right <= MIN_Z ) ) {
		return qfalse;
	}

	if ( groundentity ) {
		deltaleft = monkeybar_left - origin.z - 128.0f;
		deltaright = monkeybar_right - origin.z - 128.0f;

		return (qboolean)( ( Q_fabs( deltaleft ) < 1.0f ) && ( Q_fabs( deltaright ) < 1.0f ) );
	}

	hang_pullup_distance = lefthand_pos.z;
	old_hang_pullup_distance = hang_pullup_distance - origin.z + oldorigin.z;
	if ( hang_pullup_distance > old_hang_pullup_distance ) {
		hangleft = ( hang_pullup_distance >= monkeybar_left ) && ( monkeybar_left >= old_hang_pullup_distance );
	} else {
		hangleft = ( old_hang_pullup_distance >= monkeybar_left ) && ( monkeybar_left >= hang_pullup_distance );
	}

	hang_pullup_distance = righthand_pos.z;
	old_hang_pullup_distance = hang_pullup_distance - origin.z + oldorigin.z;
	if ( hang_pullup_distance > old_hang_pullup_distance ) {
		hangright = ( hang_pullup_distance >= monkeybar_right ) && ( monkeybar_right >= old_hang_pullup_distance );
	} else {
		hangright = ( old_hang_pullup_distance >= monkeybar_right ) && ( monkeybar_right >= hang_pullup_distance );
	}

	return (qboolean)( hangleft && hangright );
}

qboolean Player::checkcanpullup( Conditional &condition ) {
	trace_t trace;

	Vector start( origin.x, origin.y, max( ledgeheight_left, ledgeheight_right ) );
	Vector end( start + yaw_forward * 16.0f );

	trace = G_Trace( origin, mins, maxs, start, this, MASK_DEADSOLID, qtrue, "Player::checkcanpullup" );
	if ( trace.fraction < 1.0f ) {
		return qfalse;
	}

	trace = G_Trace( start, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "Player::checkcanpullup" );
	return (qboolean)( trace.fraction == 1.0f );
}

qboolean Player::checkdead( Conditional &condition ) {
	return (qboolean)deadflag;
}

qboolean Player::checkhealth( Conditional &condition ) {
	return (qboolean)( health < atoi( condition.getParm( 1 ) ) );
}

qboolean Player::checkpain( Conditional &condition ) {
	return (qboolean)( pain != 0 || knockdown != 0 );
}

qboolean Player::checkknockdown( Conditional &condition ) {
	if ( knockdown ) {
		knockdown = false;
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkpaintype( Conditional &condition ) {
	if ( pain_type == MOD_string_to_int( condition.getParm( 1 ) ) ) {
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkpaindirection( Conditional &condition ) {
	if ( pain_dir == Pain_string_to_int( condition.getParm( 1 ) ) ) {
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkaccumulatedpain( Conditional &condition ) {
	float threshold = atof( condition.getParm( 1 ) );

	if ( accumulated_pain >= threshold ) {
		accumulated_pain = 0; // zero out accumulation
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkpainthreshold( Conditional &condition ) {
	float threshold = atof( condition.getParm( 1 ) );

	if ( ( pain >= threshold ) && ( level.time > nextpaintime ) ) {
		accumulated_pain = 0; // zero out accumulation since we are going into a pain anim right now
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checklegsstate( Conditional &condition ) {
	if ( currentState_Legs ) {
		str current = currentState_Legs->getName();
		str compare = condition.getParm( 1 );

		if ( current == compare ) {
			return qtrue;
		}
	}

	return qfalse;
}

qboolean Player::checktorsostate( Conditional &condition ) {
	if ( currentState_Torso ) {
		str current = currentState_Torso->getName();
		str compare = condition.getParm( 1 );

		if ( current == compare ) {
			return qtrue;
		}
	}

	return qfalse;
}

qboolean Player::checkhasweapon( Conditional &condition ) {
	return WeaponsOut();
}

qboolean Player::checknewweapon( Conditional &condition ) {
	Weapon *weapon;

	weapon = GetNewActiveWeapon();

	if ( weapon )
		return qtrue;
	else
		return qfalse;
}

// Check to see if a weapon has been raised
qboolean Player::checkuseweapon( Conditional &condition ) {
	const char *weaponName;
	const char *parm;

	Weapon *weap;

	weap = GetNewActiveWeapon();
	parm = condition.getParm( 1 );

	if ( !str::icmp( parm, "ERROR" ) ) {
		if ( weap )
			warning( "Player::checkuseweapon", "%s does not have a valid RAISE_WEAPON state\n", GetNewActiveWeapon()->edict->entname );
		else
			warning( "Player::checkuseweapon", "New Active weapon does not exist\n" );

		ClearNewActiveWeapon();
		return qtrue;
	}

	weaponName = condition.getParm( 2 );

	if (
		( weap != NULL ) &&
		( !Q_stricmp( GetNewActiveWeapon()->edict->entname, weaponName ) ) ) {
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkanyweaponactive( Conditional &condition ) {
	return (qboolean)( GetActiveWeapon( WEAPON_RIGHT ) != NULL );
}

qboolean Player::checkputaway( Conditional &condition ) {
	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );
	return (qboolean)( weapon && weapon->GetPutaway() );
}

qboolean Player::checkweaponhasammo( Conditional &condition ) {
	weaponhand_t hand;
	Weapon      *weap;
	firemode_t   mode = FIRE_PRIMARY;

	hand = WeaponHandNameToNum( condition.getParm( 1 ) );

	if ( condition.numParms() > 1 )
		mode = WeaponModeNameToNum( condition.getParm( 2 ) );

	if ( hand == WEAPON_ERROR )
		return qfalse;

	weap = GetActiveWeapon( hand );

	if ( !weap )
		return qfalse;
	else
		return ( weap->HasAmmo( mode ) );
}

qboolean Player::checkmuzzleclear( Conditional &condition ) {
	weaponhand_t hand;

	hand = WeaponHandNameToNum( condition.getParm( 1 ) );

	if ( hand == WEAPON_ERROR )
		return qfalse;

	Weapon *weapon = GetActiveWeapon( hand );
	return (qboolean)( weapon && weapon->MuzzleClear() );
}

// Checks to see if weapon is active
qboolean Player::checkweaponactive( Conditional &condition ) {
	const char *weaponName;

	weaponName = condition.getParm( 2 );

	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	return (qboolean)( weapon && !strcmp( weaponName, weapon->edict->entname ) );
}

qboolean Player::checkcurrentweaponmana( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( !weapon ) {
		return qfalse;
	}

	if ( !Q_stricmp( condition.getParm( 1 ), "alternate" ) ) {
		return weapon->HasAmmo( FIRE_ALTERNATE );
	}

	return weapon->HasAmmo( FIRE_PRIMARY );
}

qboolean Player::checkcurrentweaponreadytofire( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon ) {
		if ( !Q_stricmp( condition.getParm( 1 ), "alternate" ) ) {
			if ( weapon->ReadyToFire( FIRE_ALTERNATE ) && weapon->cycle ) {
				return qtrue;
			}
		} else {
			if ( weapon->ReadyToFire( FIRE_PRIMARY ) && weapon->cycle ) {
				return qtrue;
			}
		}
	}

	return qfalse;
}

// Checks to see if weapon is active and ready to fire
qboolean Player::checkweaponreadytofire( Conditional &condition ) {
	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	const char *weaponName = condition.getParm( 1 );
	Weapon     *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon && !strcmp( weaponName, weapon->edict->entname ) && weapon->ReadyToFire( FIRE_PRIMARY ) && weapon->cycle ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkweaponreadytofire_nosound( Conditional &condition ) {
	firemode_t mode = FIRE_PRIMARY;
	str        weaponName = "None";
	qboolean   ready;

	if ( level.playerfrozen || ( flags & FL_IMMOBILE ) ) {
		return qfalse;
	}

	if ( condition.numParms() > 0 )
		weaponName = condition.getParm( 1 );

	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	// Weapon there check
	if ( !weapon )
		return qfalse;

	// Name check
	if ( condition.numParms() > 1 ) {
		if ( strcmp( weaponName, weapon->item_name ) ) {
			return qfalse;
		}
	}

	// Ammo check
	ready = weapon->ReadyToFire( mode, qfalse );
	return ( ready );
}

qboolean Player::checktargetacquired( Conditional &condition ) {
	return (qboolean)( right_arm_target != NULL );
}

qboolean Player::returntrue( Conditional &condition ) {
	return qtrue;
}

qboolean Player::checkstatename( Conditional &condition ) {
	str part = condition.getParm( 1 );
	str statename = condition.getParm( 2 );

	if ( currentState_Legs && !part.icmp( "legs" ) ) {
		return (qboolean)( !statename.icmpn( currentState_Legs->getName(), statename.length() ) );
	} else if ( !part.icmp( "torso" ) ) {
		return (qboolean)( !statename.icmpn( currentState_Torso->getName(), statename.length() ) );
	}

	return qfalse;
}

qboolean Player::checkattackblocked( Conditional &condition ) {
	if ( attack_blocked ) {
		attack_blocked = qfalse;
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkblockdelay( Conditional &condition ) {
	float t = atof( condition.getParm( 1 ) );
	return (qboolean)( level.time > ( attack_blocked_time + t ) );
}

qboolean Player::checkpush( Conditional &condition ) {
	// Check if the player is at a pushobject
	if ( atobject && checkInheritance( &PushObject::ClassInfo, atobject->classinfo() ) && ( atobject_dist < ( PUSH_OBJECT_DISTANCE + 15.0f ) ) ) {
		Vector dir;

		dir = atobject_dir * 8.0f;
		return ( (PushObject *)(Entity *)atobject )->canPush( dir );
	}

	return qfalse;
}

qboolean Player::checkpull( Conditional &condition ) {
	// Check if the player is at a pushobject
	if ( atobject && checkInheritance( &PushObject::ClassInfo, atobject->classinfo() ) && ( atobject_dist < ( PUSH_OBJECT_DISTANCE + 15.0f ) ) ) {
		Vector dir;

		dir = atobject_dir * -8.0f;
		return ( (PushObject *)(Entity *)atobject )->canPush( dir );
	}

	return qfalse;
}

#define LADDER_HAND_HEIGHT ( MAXS_X - MINS_X )

qboolean Player::checkladder( Conditional &condition ) {
	trace_t trace;
	float   hands_fraction;
	Vector  newmins;
	Vector  end( origin + yaw_forward * 20.0f );

	// the bounding box is made skinnier to account for the hands
	newmins = mins;
	newmins.z = MAXS_Z - LADDER_HAND_HEIGHT;

	trace = G_Trace( origin, newmins, maxs, end, this, MASK_SOLID, qtrue, "checkladder" );
	if ( ( trace.fraction == 1.0f ) || !( trace.surfaceFlags & SURF_LADDER ) ) {
		return qfalse;
	}
	hands_fraction = trace.fraction;

	// check for the body
	trace = G_Trace( origin, mins, maxs, end, this, MASK_SOLID, qtrue, "checkladder" );

	// if our body does not go as far as our hands, we aren't at a ladder
	if ( trace.fraction < hands_fraction ) {
		return qfalse;
	}

	return qtrue;
}

qboolean Player::checkcanclimbladder( Conditional &condition ) {
	trace_t trace;
	Vector  newmins;
	Vector  vec;
	Vector  start( origin );
	int     i;

	for ( i = 0; i < 3; i++ ) {
		vec[i] = atof( condition.getParm( i + 1 ) );
	}
	start += vec[0] * yaw_forward;
	start += vec[1] * yaw_left;
	start.z += vec[2];

	Vector end( start + yaw_forward * 20.0f );

	// check the normal bounding box first and trace to that position
	trace = G_Trace( origin, mins, maxs, start, this, MASK_SOLID, qtrue, "checkcanclimbladder" );
	if ( ( trace.fraction != 1.0f ) || ( trace.startsolid ) || ( trace.allsolid ) ) {
		return qfalse;
	}

	// the bounding box is made skinnier to account for the hands
	newmins = mins;
	newmins.z = MAXS_Z - LADDER_HAND_HEIGHT;

	trace = G_Trace( start, newmins, maxs, end, this, MASK_SOLID, qtrue, "checkcanclimbladder" );
	if ( ( trace.fraction == 1.0f ) || !( trace.surfaceFlags & SURF_LADDER ) ) {
		return qfalse;
	}

	return qtrue;
}


qboolean Player::checkfeetatladder( Conditional &condition ) {
	trace_t trace;
	Vector  newmins, newmaxs;
	Vector  end( origin + yaw_forward * 20.0f );

	// the bounding box is made skinnier to account for the feet
	newmaxs.x = MAXS_X / 2;
	newmaxs.y = MAXS_Y / 2;
	// just underneath the feet
	newmaxs.z = 28;
	newmins.x = MINS_X / 2;
	newmins.y = MINS_Y / 2;
	newmins.z = 0;
	trace = G_Trace( origin, newmins, newmaxs, end, this, MASK_SOLID, qtrue, "checkfeetatladder" );
	if ( ( trace.fraction == 1.0f ) || !( trace.surfaceFlags & SURF_LADDER ) ) {
		return qfalse;
	}

	return qtrue;
}

qboolean Player::checkcanstand( Conditional &condition ) {
	Vector  newmins( mins );
	Vector  newmaxs( maxs );
	trace_t trace;

	newmins[2] = MINS_Z;
	newmaxs[2] = MAXS_Z;

	trace = G_Trace( origin, newmins, newmaxs, origin, this, MASK_PLAYERSOLID, qtrue, "checkcanstand" );
	if ( trace.startsolid ) {
		return qfalse;
	}

	return qtrue;
}

qboolean Player::checkspecialmove( Conditional &condition ) {
	weaponhand_t hand;

	hand = WeaponHandNameToNum( condition.getParm( 1 ) );

	if ( hand == WEAPON_ERROR )
		return qfalse;

	Weapon *weapon = GetActiveWeapon( hand );

	if ( !weapon )
		return qtrue;
	else
		return weapon->GetSpecialMove();
}

qboolean Player::checkchance( Conditional &condition ) {
	float percent_chance;

	percent_chance = atof( condition.getParm( 1 ) );

	return (qboolean)( G_Random() < percent_chance );
}

qboolean Player::checkturnedleft( Conditional &condition ) {
	return yawing_left;
}

qboolean Player::checkturnedright( Conditional &condition ) {
	return yawing_right;
}

qboolean Player::checkpickupenemy( Conditional &condition ) {
	return (qboolean)pickup_enemy;
}

qboolean Player::checkholstercomplete( Conditional &condition ) {
	if ( holster_complete ) {
		holster_complete = qfalse;
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkgotragebox( Conditional &condition ) {
	if ( ( poweruptype & POWERUP_RAGEBOX ) && new_powerup ) {
		new_powerup = qfalse;
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkisgrabbed( Conditional &condition ) {
	return (qboolean)( grabbed != 0 );
}

qboolean Player::checkonfire( Conditional &condition ) {
	return on_fire;
}

qboolean Player::checkchesspuzzle( Conditional &condition ) {
	return (qboolean)( poweruptype & POWERUP_CHESSPUZZLE );
}

qboolean Player::checkVangleChange( Conditional &condition ) {
	return vangle_changed;
}

qboolean Player::checkgotgrasshoppertea( Conditional &condition ) {
	if ( ( poweruptype & POWERUP_GRASSHOPPERTEA ) && new_powerup ) {
		new_powerup = qfalse;
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkgotlookingglass( Conditional &condition ) {
	if ( ( poweruptype & POWERUP_LOOKINGGLASS ) && new_powerup ) {
		new_powerup = qfalse;
		return qtrue;
	}

	return qfalse;
}

qboolean Player::checkfrozen( Conditional &condition ) {
	return (qboolean)( ( (char)poweruptype & POWERUP_FROZEN ) != 0 );
}

qboolean Player::checkswimsinwater( Conditional &condition ) {
	return (qboolean)( mock_turtle_shell != 0 );
}

qboolean Player::checkInThermal( Conditional &condition ) {
	return (qboolean)( ( client->ps.pm_flags & PMF_THERMAL ) && !client->ps.walking );
}

qboolean Player::checkSliding( Conditional &condition ) {
	return (qboolean)( ( motion_flags & MOTION_SLIDING ) != 0 );
}

qboolean Player::checkSlick( Conditional &condition ) {
	return (qboolean)( ( motion_flags & MOTION_SLICK ) != 0 );
}

qboolean Player::checksolidforward( Conditional &condition ) {
	// Trace out forward to see if there is a solid ahead
	float  dist = atof( condition.getParm( 1 ) );
	Vector end( centroid + yaw_forward * dist );

	trace_t trace = G_Trace( centroid, Vector( mins.x, mins.y, -8 ), Vector( maxs.x, maxs.y, 8 ),
		end, this, MASK_SOLID, qtrue, "Player::checksolidforward" );

	return (qboolean)( trace.fraction < 0.7f );
}

qboolean Player::checkcoolitem( Conditional &condition ) {
	return (qboolean)( cool_item != NULL );
}

qboolean Player::checkstatetimelegs( Conditional &condition ) {
	float t = atof( condition.getParm( 1 ) );
	return (qboolean)( ( legs_state_time + t ) < level.time );
}

qboolean Player::checkaltitude( Conditional &condition ) {
	Vector  end;
	float   altitude;
	trace_t trace;

	altitude = atof( condition.getParm( 1 ) );

	end = origin;
	end.z -= 8092;

	trace = G_Trace( origin, vec_zero, vec_zero, end, this, edict->clipmask, qfalse, "Actor::checkaltitude" );

	return (qboolean)( !trace.startsolid && !trace.allsolid && ( altitude > ( origin.z - trace.endpos[2] ) ) );
}

qboolean Player::checkinwater( Conditional &condition ) {
	int depth = 0;

	if ( condition.numParms() > 0 ) {
		depth = (int)atof( condition.getParm( 1 ) );
	}

	return (qboolean)( waterlevel > depth );
}

qboolean Player::checkweaponsholstered( Conditional &condition ) {
	if ( holsteredWeapons[WEAPON_RIGHT] ) {
		return qtrue;
	} else {
		return qfalse;
	}
}

qboolean Player::checkfakeplayeractive( Conditional &condition ) {
	return fakePlayer_active;
}

Player::~Player() {
	int          i, num;
	Conditional *cond;

	edict->s.modelindex = 0;

	num = legs_conditionals.NumObjects();
	for ( i = num; i > 0; i-- ) {
		cond = legs_conditionals.ObjectAt( i );
		delete cond;
	}

	num = torso_conditionals.NumObjects();
	for ( i = num; i > 0; i-- ) {
		cond = torso_conditionals.ObjectAt( i );
		delete cond;
	}

	legs_conditionals.FreeObjectList();
	torso_conditionals.FreeObjectList();

	RopeRelease();

	delete jump_reticule;

	g_player = NULL;
}

void Player::Archive( Archiver &arc ) {
	str tempStr;
	int i;

	Sentient::Archive( arc );

	// make sure we have the state machine loaded up
	if ( arc.Loading() ) {
		LoadStateTable();
	}

	if ( arc.Saving() ) {
		if ( currentState_Legs ) {
			tempStr = currentState_Legs->getName();
		} else {
			tempStr = "NULL";
		}
		arc.ArchiveString( &tempStr );

		if ( currentState_Torso ) {
			tempStr = currentState_Torso->getName();
		} else {
			tempStr = "NULL";
		}
		arc.ArchiveString( &tempStr );
	} else {
		arc.ArchiveString( &tempStr );
		if ( tempStr != "NULL" ) {
			currentState_Legs = statemap_Legs->FindState( tempStr );
		} else {
			currentState_Legs = NULL;
		}
		arc.ArchiveString( &tempStr );
		if ( tempStr != "NULL" ) {
			currentState_Torso = statemap_Torso->FindState( tempStr );
		} else {
			currentState_Torso = NULL;
		}
	}
	arc.ArchiveString( &last_torso_anim_name );
	arc.ArchiveString( &last_leg_anim_name );

	ArchiveEnum( movecontrol, movecontrol_t );

	arc.ArchiveInteger( &last_camera_type );
	if ( arc.Loading() ) {
		// make sure the camera gets reset
		last_camera_type = -1;
	}

	arc.ArchiveSafePointer( &crosshair );

	arc.ArchiveObjectPointer( (Class **)&reticle1 );
	arc.ArchiveObjectPointer( (Class **)&reticle2 );

	newActiveWeapon.Archive( arc );

	arc.ArchiveSafePointer( &head_target );
	arc.ArchiveFloat( &look_at_time );

	arc.ArchiveSafePointer( &right_arm_target );
	arc.ArchiveBoolean( &shield_active );
	arc.ArchiveBoolean( &crouch_flag );

	arc.ArchiveBoolean( &holster_complete );

	arc.ArchiveObjectPointer( (Class **)&weapon_to_restore );
	arc.ArchiveBool( &in_queen2 );
	arc.ArchiveBool( &swims_in_water );
	arc.ArchiveFloat( &stealth_toggle_time );
	arc.ArchiveFloat( &stealth_fade_time );
	arc.ArchiveFloat( &cat_help_time );
	arc.ArchiveString( &cat_message );
	arc.ArchiveInteger( &allow_cat_help );

	for ( i = 0; i < MAX_ACTIVE_WEAPONS; i++ ) {
		arc.ArchiveSafePointer( &holsteredWeapons[i] );
	}
	arc.ArchiveString( &partAnim[0] );
	arc.ArchiveString( &partAnim[1] );
	arc.ArchiveString( &partAnim[2] );

	arc.ArchiveBool( &animdone_Legs );
	arc.ArchiveBool( &animdone_Torso );

	arc.ArchiveVector( &oldvelocity );
	arc.ArchiveVector( &old_v_angle );
	arc.ArchiveVector( &oldorigin );
	arc.ArchiveFloat( &animspeed );
	arc.ArchiveFloat( &airspeed );

	arc.ArchiveRaw( blend, sizeof( blend ) );
	arc.ArchiveFloat( &fov );

	arc.ArchiveVector( &v_angle );

	arc.ArchiveInteger( &buttons );
	arc.ArchiveObjectPointer( (Class **)&jump_reticule );
	arc.ArchiveBoolean( &jumped );
	arc.ArchiveFloat( &jump_reticule_fade_time );
	arc.ArchiveInteger( &new_buttons );
	arc.ArchiveFloat( &respawn_time );

	arc.ArchiveFloat( &legs_state_time );
	arc.ArchiveFloat( &mana );
	arc.ArchiveFloat( &max_mana );

	arc.ArchiveInteger( &last_attack_button );

	arc.ArchiveObjectPointer( (Class **)&rope_grabbed );
	arc.ArchiveObjectPointer( (Class **)&rope_touch );

	arc.ArchiveFloat( &damage_blood );
	arc.ArchiveFloat( &damage_alpha );
	arc.ArchiveVector( &damage_blend );
	arc.ArchiveVector( &damage_from );
	arc.ArchiveVector( &damage_angles );
	arc.ArchiveFloat( &damage_count );

	arc.ArchiveFloat( &bonus_alpha );

	arc.ArchiveFloat( &next_drown_time );
	arc.ArchiveFloat( &next_painsound_time );
	arc.ArchiveFloat( &air_finished );

	arc.ArchiveInteger( &old_waterlevel );
	arc.ArchiveInteger( &drown_damage );

	arc.ArchiveString( &waitForState );

	arc.ArchiveSafePointer( &camera );
	arc.ArchiveSafePointer( &actor_camera );
	arc.ArchiveSafePointer( &cool_camera );
	arc.ArchiveSafePointer( &actor_to_watch );
	arc.ArchiveBoolean( &actor_camera_right );
	arc.ArchiveBoolean( &starting_actor_camera_right );

	arc.ArchiveFloat( &action_level );
	arc.ArchiveInteger( &music_current_mood );
	arc.ArchiveInteger( &music_fallback_mood );
	if ( arc.Loading() ) {
		ChangeMusic( MusicMood_NumToName( music_current_mood ), MusicMood_NumToName( music_fallback_mood ), qtrue );
	}

	arc.ArchiveFloat( &music_current_volume );
	arc.ArchiveFloat( &music_saved_volume );
	arc.ArchiveFloat( &music_volume_fade_time );

	arc.ArchiveInteger( &reverb_type );
	arc.ArchiveFloat( &reverb_level );

	arc.ArchiveBoolean( &gibbed );
	arc.ArchiveFloat( &pain );

	ArchiveEnum( pain_dir, painDirection_t );
	ArchiveEnum( pain_type, meansOfDeath_t );
	arc.ArchiveBool( &take_pain );

	arc.ArchiveFloat( &accumulated_pain );
	arc.ArchiveInteger( &nextpaintime );

	arc.ArchiveBool( &knockdown );
	arc.ArchiveBool( &canfall );
	arc.ArchiveBool( &falling );
	arc.ArchiveInteger( &feetfalling );
	arc.ArchiveVector( &falldir );

	arc.ArchiveBool( &hardimpact );

	arc.ArchiveBoolean( &music_forced );

	arc.ArchiveRaw( &last_ucmd, sizeof( last_ucmd ) );

	arc.ArchiveVector( &base_righthand_pos );
	arc.ArchiveVector( &base_lefthand_pos );
	arc.ArchiveVector( &righthand_pos );
	arc.ArchiveVector( &lefthand_pos );

	arc.ArchiveVector( &base_rightfoot_pos );
	arc.ArchiveVector( &base_leftfoot_pos );
	arc.ArchiveVector( &rightfoot_pos );
	arc.ArchiveVector( &leftfoot_pos );

	arc.ArchiveInteger( &pm_lastruntime );
	arc.ArchiveFloat( &animheight );

	arc.ArchiveVector( &yaw_forward );
	arc.ArchiveVector( &yaw_left );

	arc.ArchiveSafePointer( &atobject );
	arc.ArchiveFloat( &atobject_dist );
	arc.ArchiveVector( &atobject_dir );

	arc.ArchiveBool( &pickup_enemy );

	arc.ArchiveSafePointer( &toucheduseanim );
	arc.ArchiveInteger( &useanim_numloops );
	arc.ArchiveSafePointer( &useitem_in_use );
	arc.ArchiveSafePointer( &cool_item );
	arc.ArchiveString( &cool_dialog );
	arc.ArchiveString( &cool_anim );

	arc.ArchiveBoolean( &new_powerup );
	arc.ArchiveBoolean( &grabbed );

	arc.ArchiveFloat( &ledgeheight_left );
	arc.ArchiveFloat( &ledgeheight_right );
	arc.ArchiveFloat( &monkeybar_left );
	arc.ArchiveFloat( &monkeybar_right );
	arc.ArchiveFloat( &monkeybar_dir );

	arc.ArchiveSafePointer( &horizontalpipe );
	arc.ArchiveFloat( &move_left_dist );
	arc.ArchiveFloat( &move_right_dist );
	arc.ArchiveFloat( &move_backward_dist );
	arc.ArchiveFloat( &move_forward_dist );
	arc.ArchiveInteger( &moveresult );

	arc.ArchiveBoolean( &do_rise );
	arc.ArchiveBoolean( &weapons_holstered_by_code );
	arc.ArchiveBoolean( &yawing );
	arc.ArchiveBoolean( &yawing_left );
	arc.ArchiveBoolean( &yawing_right );
	arc.ArchiveBoolean( &adjust_torso );

	arc.ArchiveVector( &torsoAngles );
	arc.ArchiveVector( &headAngles );
	arc.ArchiveVector( &headAimAngles );
	arc.ArchiveVector( &torsoAimAngles );
	arc.ArchiveVector( &rightArmAimAngles );

	for ( i = 0; i < MAX_STATS; i++ ) {
		arc.ArchiveInteger( &oldstats[i] );
	}

	arc.ArchiveFloat( &damage_multiplier );

	arc.ArchiveBoolean( &fakePlayer_active );

	arc.ArchiveSafePointer( &fakePlayer );
}

void Player::InitEdict( void ) {
	// entity state stuff
	setSolidType( SOLID_BBOX );
	setMoveType( MOVETYPE_WALK );
	setSize( Vector( -16, -16, 0 ), Vector( 16, 16, STAND_HEIGHT ) );
	edict->clipmask = MASK_PLAYERSOLID;
	edict->svflags &= ~SVF_DEADMONSTER;
	edict->svflags &= ~SVF_HIDEOWNER;
	edict->ownerNum = ENTITYNUM_NONE;

	// clear entity state values
	edict->s.eFlags = 0;
	edict->s.frame = 0;

	// players have precise shadows
	edict->s.renderfx |= RF_SHADOW_PRECISE;
}

void Player::InitSound( void ) {
	//
	// reset the music
	//
	client->ps.current_music_mood = mood_normal;
	client->ps.fallback_music_mood = mood_normal;
	ChangeMusic( "normal", "normal", qfalse );

	client->ps.music_volume = 1.0;
	client->ps.music_volume_fade_time = 0.0;
	ChangeMusicVolume( 1.0, 0.0 );

	music_forced = qfalse;

	// Reset the reverb stuff

	client->ps.reverb_type = eax_generic;
	client->ps.reverb_level = 0;
	SetReverb( client->ps.reverb_type, client->ps.reverb_level );
}

void Player::InitClient( void ) {
	client_persistant_t saved;

	// deathmatch wipes most client data every spawn
	if ( deathmatch->integer ) {
		char userinfo[MAX_INFO_STRING];

		memcpy( userinfo, client->pers.userinfo, sizeof( userinfo ) );
		G_InitClientPersistant( client );
		G_ClientUserinfoChanged( edict, userinfo );
	}

	// clear everything but the persistant data and fov
	saved = client->pers;
	memset( client, 0, sizeof( *client ) );
	client->pers = saved;

	client->ps.clientNum = client - game.clients;
}

void Player::InitState( void ) {
	gibbed = qfalse;
	pain = 0;
	accumulated_pain = 0;
	nextpaintime = 0;
	knockdown = false;
	pain_dir = PAIN_NONE;
	pain_type = MOD_NONE;
	crouch_flag = qfalse;
	takedamage = DAMAGE_AIM;
	deadflag = DEAD_NO;
	flags &= ~FL_NO_KNOCKBACK;
	flags |= ( FL_BLOOD | FL_DIE_GIBS );

	if ( !com_blood->integer ) {
		flags &= ~FL_BLOOD;
		flags &= ~FL_DIE_GIBS;
	}
}

void Player::InitHealth( void ) {
	// Don't do anything if we're loading a server game.
	// This is either a loadgame or a restart
	if ( LoadingSavegame ) {
		return;
	}

	// reset the health values
	health = 100;
	max_health = 100;
}

void Player::InitMana( void ) {
	mana = 100;
	max_mana = 100;
}

void Player::InitModel( void ) {
	orientation_t orient;
	int           anim;
	int           tagnum;

	setModel( ( str( g_playermodel->string ) + ".tik" ).c_str() );

	SetControllerTag( HEAD_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Head" ) );
	SetControllerTag( TORSO_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Spine1" ) );
	SetControllerTag( R_ARM_TAG, gi.Tag_NumForName( edict->s.modelindex, R_ARM_NAME ) );
	SetControllerTag( L_ARM_TAG, gi.Tag_NumForName( edict->s.modelindex, L_ARM_NAME ) );
	SetControllerTag( MOUTH_TAG, gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" ) );

	anim = gi.Anim_NumForName( edict->s.modelindex, "hang_idle" );

	tagnum = gi.Tag_NumForName( edict->s.modelindex, "tag_weapon" ) & TAG_MASK;
	orient = gi.Tag_Orientation( edict->s.modelindex, anim, 0, tagnum, 1.0f, NULL );
	base_righthand_pos = orient.origin;

	tagnum = gi.Tag_NumForName( edict->s.modelindex, "tag_ball_linked" ) & TAG_MASK;
	orient = gi.Tag_Orientation( edict->s.modelindex, anim, 0, tagnum, 1.0f, NULL );
	base_lefthand_pos = orient.origin;

	anim = gi.Anim_NumForName( edict->s.modelindex, "ready" );

	tagnum = gi.Tag_NumForName( edict->s.modelindex, "Bip01 R Foot" ) & TAG_MASK;
	orient = gi.Tag_Orientation( edict->s.modelindex, anim, 0, tagnum, 1.0f, NULL );
	base_rightfoot_pos = orient.origin;
	base_rightfoot_pos.z = 0;

	tagnum = gi.Tag_NumForName( edict->s.modelindex, "Bip01 L Foot" ) & TAG_MASK;
	orient = gi.Tag_Orientation( edict->s.modelindex, anim, 0, tagnum, 1.0f, NULL );
	base_leftfoot_pos = orient.origin;
	base_leftfoot_pos.z = 0;

	showModel();

	yawing_left = qfalse;
	yawing_right = qfalse;
}

void Player::InitPhysics( void ) {
	// Physics stuff
	oldvelocity = vec_zero;
	velocity = vec_zero;
	old_v_angle = v_angle;
	gravity = 1.0;
	falling = false;
	jumped = qfalse;
	hardimpact = false;
	mass = 200;
	rope_touch = NULL;
	rope_grabbed = NULL;
	memset( &last_ucmd, 0, sizeof( last_ucmd ) );

	jump_reticule = new Entity;
	jump_reticule->setModel( "jumpreticule.tik" );
	jump_reticule->edict->s.eType = ET_MODELANIM;
	jump_reticule->edict->s.alpha = 0;
	jump_reticule->hideModel();
	jump_reticule->Ghost( NULL );
	jump_reticule->setScale( 5.0f );
	jump_reticule_fade_time = level.time + 1.0;
}

void Player::InitPowerups( void ) {
	// powerups
	poweruptimer = 0;
	poweruptype = 0;
	new_powerup = qtrue;
}

void Player::InitWorldEffects( void ) {
	// world effects
	next_drown_time = 0;
	next_painsound_time = 0;
	ResetDrownTime();
	old_waterlevel = 0;
	drown_damage = 0;
}

void Player::InitWeapons( void ) {
	// Don't do anything if we're loading a server game.
	// This is either a loadgame or a restart
	if ( LoadingSavegame ) {
		return;
	}
}

void Player::InitInventory( void ) {
}

void Player::InitView( void ) {
	// view stuff
	camera = NULL;
	v_angle = vec_zero;
	SetViewAngles( v_angle );
	viewheight = STAND_EYE_HEIGHT;

	head_target = NULL;
	right_arm_target = NULL;

	// blend stuff
	damage_blend = vec_zero;
}

void Player::ChooseSpawnPoint( void ) {
	str thread;

	// set up the player's spawn location
	SelectSpawnPoint( origin, angles, thread );
	setOrigin( origin + "0 0 1" );
	origin.copyTo( edict->s.origin2 );
	edict->s.renderfx |= RF_FRAMELERP;

	KillBox( this );

	setAngles( angles );
	SetViewAngles( angles );

	if ( thread.length() ) {
		ExecuteThread( thread );
	}
}

void Player::EndLevel( Event *ev ) {
	InitPowerups();
	if ( health > max_health ) {
		health = max_health;
	}

	if ( health < 1 ) {
		health = 1;
	}
}

void Player::SetDeltaAngles( void ) {
	int i;

	// Use v_angle since we may be in a camera
	for ( i = 0; i < 3; i++ ) {
		client->ps.delta_angles[i] = ANGLE2SHORT( v_angle[i] );
	}
}

void Player::Obituary( Entity *attacker, Entity *inflictor, int meansofdeath ) {
	if ( !deathmatch->integer ) {
		return;
	}
}

void Player::Dead( Event *ev ) {
	deadflag = DEAD_DEAD;

	// stop animating
	StopAnimatingAtEnd( legs );
}

void Player::Killed( Event *ev ) {
	Entity *attacker;
	Entity *inflictor;
	int     meansofdeath;

	attacker = ev->GetEntity( 1 );
	inflictor = ev->GetEntity( 3 );
	meansofdeath = ev->GetInteger( 4 );

	pain_type = (meansOfDeath_t)meansofdeath;

	if ( rope_grabbed ) {
		RopeRelease();
	}

	deadflag = DEAD_DYING;

	respawn_time = level.time + 1.0;

	edict->clipmask = MASK_DEADSOLID;
	edict->svflags |= SVF_DEADMONSTER;

	setContents( CONTENTS_CORPSE );

	angles.x = 0;
	angles.z = 0;
	setAngles( angles );

	//
	// change music
	//
	ChangeMusic( "failure", "normal", qtrue );

	health = 0;

	// Stop targeting monsters

	if ( right_arm_target ) {
		right_arm_target->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN );
		right_arm_target = NULL;
	}

	if ( jump_reticule ) {
		jump_reticule->hideModel();
		jump_reticule->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_PENTAGRAM );
	}

	if ( reticle1 ) {
		reticle1->hideModel();
		reticle1->ProcessEvent( EV_Remove );
		reticle1 = NULL;
	}

	if ( reticle2 ) {
		reticle2->hideModel();
		reticle2->ProcessEvent( EV_Remove );
		reticle2 = NULL;
	}

	CancelEventsOfType( EV_Sentient_DoBlink );

	if ( !poweruptype && ( G_Random() > 0.666 ) ) {
		SurfaceCommand( blink_surface.c_str(), "+skin1" );
	}

	// Post a dead event just in case
	PostEvent( EV_Player_Dead, 6 );
}

void Player::Pain( Event *ev ) {
	float  damage, yawdiff;
	int    meansofdeath;
	Vector dir, pos, attack_angle;

	damage = ev->GetFloat( 1 );
	meansofdeath = ev->GetInteger( 3 );
	pos = ev->GetVector( 4 );
	dir = ev->GetVector( 5 );

	if ( !damage && !knockdown )
		return;

	client->ps.stats[STAT_LAST_PAIN] = damage;

	// Determine direction
	attack_angle = dir.toAngles();
	yawdiff = torsoAngles[YAW] - attack_angle[YAW] + 180;
	yawdiff = AngleNormalize180( yawdiff );

	if ( yawdiff > -45 && yawdiff < 45 )
		pain_dir = PAIN_FRONT;
	else if ( yawdiff < -45 && yawdiff > -135 )
		pain_dir = PAIN_LEFT;
	else if ( yawdiff > 45 && yawdiff < 135 )
		pain_dir = PAIN_RIGHT;
	else
		pain_dir = PAIN_REAR;

	// accumulate pain for animation purposes
	if ( take_pain ) {
		accumulated_pain += damage;
	}

	// Spawn off any damage effect if we get hit with a certain type of damage
	SpawnDamageEffect( (meansOfDeath_t)meansofdeath );

	pain_type = (meansOfDeath_t)meansofdeath;

	// Only set the regular pain level if enough time since last pain has passed
	if ( ( level.time > nextpaintime ) && take_pain ) {
		pain = damage;
	}

	if ( meansofdeath > MOD_LAST_SELF_INFLICTED ) {
		// increase action level of game as we're getting hurt
		IncreaseActionLevel( damage );
	}

	// add to the damage inflicted on a player this frame
	// the total will be turned into screen blends and view angle kicks
	// at the end of the frame
	damage_blood += damage;
	damage_from += ev->GetVector( 5 ) * damage;
}

void Player::DoUse( Event *ev ) {
	int        i;
	int        num;
	int        touch[MAX_GENTITIES];
	gentity_t *hit;
	Event     *event;
	Vector     min;
	Vector     max;
	Vector     offset;
	trace_t    trace;
	Vector     start;
	Vector     end;
	float      t;

	start = origin;
	start.z += viewheight;
	end = start + yaw_forward * 64.0f;

	trace = G_Trace( start, vec_zero, vec_zero, end, this, MASK_USABLE, qtrue, "Player::DoUse" );

	t = 64 * trace.fraction - maxs[0];
	if ( t < 0 ) {
		t = 0;
	}

	offset = yaw_forward * t;

	min = start + offset + "-16 -16 -16";
	max = start + offset + "16 16 16";

	num = gi.AreaEntities( min, max, touch, MAX_GENTITIES );

	// be careful, it is possible to have an entity in this
	// list removed before we get to it (killtriggered)
	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];
		if ( !hit->inuse ) {
			continue;
		}

		assert( hit->entity );

		event = new Event( EV_Use );
		event->AddEntity( this );
		hit->entity->ProcessEvent( event );
	}
}

void Player::TouchStuff( pmove_t *pm ) {
	gentity_t *other;
	Event     *event;
	int        i;
	int        j;

	//
	// clear out any conditionals that are controlled by touching
	//
	toucheduseanim = NULL;

	if ( getMoveType() != MOVETYPE_NOCLIP ) {
		G_TouchTriggers( this );
	}

	// touch other objects
	for ( i = 0; i < pm->numtouch; i++ ) {
		other = &g_entities[pm->touchents[i]];

		for ( j = 0; j < i; j++ ) {
			gentity_t *ge = &g_entities[j];

			if ( ge == other )
				break;
		}

		if ( j != i ) {
			// duplicated
			continue;
		}

		// Don't bother touching the world
		if ( ( !other->entity ) || ( other->entity == world ) ) {
			continue;
		}

		event = new Event( EV_Touch );
		event->AddEntity( this );
		other->entity->ProcessEvent( event );

		event = new Event( EV_Touch );
		event->AddEntity( other->entity );
		ProcessEvent( event );
	}
}

void Player::GetMoveInfo( pmove_t *pm ) {
	moveresult = pm->moveresult;

	if ( !deadflag ) {
		v_angle[0] = pm->ps->viewangles[0];
		v_angle[1] = pm->ps->viewangles[1];
		v_angle[2] = pm->ps->viewangles[2];

		if ( moveresult == MOVERESULT_TURNED ) {
			angles.y = v_angle[1];
			setAngles( angles );
			SetViewAngles( angles );
		}
	}

	setOrigin( Vector( pm->ps->origin[0], pm->ps->origin[1], pm->ps->origin[2] ) );
	velocity = Vector( pm->ps->velocity[0], pm->ps->velocity[1], pm->ps->velocity[2] );

	if ( client->ps.pm_flags & PMF_FROZEN || client->ps.pm_flags & PMF_NO_MOVE ) {
		velocity = vec_zero;
	} else {
		setSize( pm->mins, pm->maxs );

		viewheight = pm->ps->viewheight;
	}

	// water type and level is set in the predicted code
	waterlevel = pm->waterlevel;
	watertype = pm->watertype;

	// Set the ground entity
	groundentity = NULL;
	lastgroundentity = NULL;
	if ( pm->ps->groundEntityNum != ENTITYNUM_NONE ) {
		if ( waterlevel < 2 ) {
			groundentity = &g_entities[pm->ps->groundEntityNum];
			airspeed = 200;
		}
		lastgroundentity = &g_entities[pm->ps->groundEntityNum];
	}

	if ( client->ps.walking ) {
		jumped = qfalse;
	}
}

pmtype_t Player::GetMovePlayerMoveType( void ) {
	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		return PM_NOCLIP;
	} else if ( deadflag ) {
		return PM_DEAD;
	} else {
		return PM_NORMAL;
	}
}

qboolean Player::MonkeyBarMove( Vector &move, Vector *endpos ) {
	Vector  up;
	Vector  down;
	trace_t trace;

	Vector start( origin );
	Vector end( origin + move );

	trace = G_Trace( start, mins, maxs, end, this, MASK_PLAYERSOLID, qtrue, "MonkeyBarMove" );
	if ( trace.startsolid ) {
		if ( endpos ) {
			*endpos = origin;
		}
		return qfalse;
	}

	Vector pos( trace.endpos );

	//
	// check if the right hand will still be on the monkey bars
	//
	end = righthand_pos + yaw_left * 4.0f - origin + pos;
	start.x = end.x;
	start.y = end.y;
	start.z = absmax.z;

	trace = G_Trace( start, Vector( -4, -4, 0 ), Vector( 4, 4, 2 ), end, this, MASK_PLAYERSOLID, qfalse, "MonkeyBarMove" );
	if ( trace.startsolid || ( trace.fraction >= 1.0f ) || !trace.ent || !trace.ent->entity->isSubclassOf( MonkeyBars ) ) {
		if ( endpos ) {
			*endpos = origin;
		}
		return qfalse;
	}

	//
	// check if the left hand will still be on the monkey bars
	//
	end = lefthand_pos - yaw_left * 4.0f - origin + pos;
	start.x = end.x;
	start.y = end.y;
	start.z = absmax.z;

	trace = G_Trace( start, Vector( -4, -4, 0 ), Vector( 4, 4, 2 ), end, this, MASK_PLAYERSOLID, qfalse, "MonkeyBarMove" );
	if ( trace.startsolid || ( trace.fraction >= 1.0f ) || !trace.ent || !trace.ent->entity->isSubclassOf( MonkeyBars ) ) {
		if ( endpos ) {
			*endpos = origin;
		}
		return qfalse;
	}

	if ( endpos ) {
		*endpos = pos;
	}

	return qtrue;
}

qboolean Player::PipeMove( Vector &move, Vector *endpos ) {
	Vector  up;
	Vector  down;
	trace_t trace;

	Vector start( origin );
	Vector end( origin + move );

	trace = G_Trace( start, mins, maxs, end, this, MASK_PLAYERSOLID, qtrue, "PipeMove" );
	if ( trace.startsolid ) {
		if ( endpos ) {
			*endpos = origin;
		}
		return qfalse;
	}

	Vector pos( trace.endpos );

	end.x = pos.x;
	end.y = pos.y;

	end.z = righthand_pos.z + 1 - maxs.z;

	trace = G_Trace( pos, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "PipeMove" );
	if ( ( trace.fraction < 1.0f ) && trace.ent && trace.ent->entity->isSubclassOf( HorizontalPipe ) ) {
		if ( endpos ) {
			*endpos = pos;
		}

		return qtrue;
	}

	if ( endpos ) {
		*endpos = origin;
	}

	return qfalse;
}

qboolean Player::AnimMove( Vector &move, Vector *endpos ) {
	Vector  up;
	Vector  down;
	trace_t trace;
	int     mask;
	Vector  start( origin );
	Vector  end( origin + move );

	mask = MASK_PLAYERSOLID;

	// test the player position if they were a stepheight higher
	trace = G_Trace( start, mins, maxs, end, this, mask, qtrue, "AnimMove" );
	if ( trace.fraction < 1 ) {
		if ( ( movecontrol == MOVECONTROL_HANGING ) || ( movecontrol == MOVECONTROL_CLIMBWALL ) ) {
			up = origin;
			up.z += move.z;
			trace = G_Trace( origin, mins, maxs, up, this, mask, qtrue, "AnimMove" );
			if ( trace.fraction < 1 ) {
				if ( endpos ) {
					*endpos = origin;
				}
				return qfalse;
			}

			origin = trace.endpos;
			end = origin;
			end.x += move.x;
			end.y += move.y;

			trace = G_Trace( origin, mins, maxs, end, this, mask, qtrue, "AnimMove" );
			if ( endpos ) {
				*endpos = trace.endpos;
			}

			return (qboolean)( trace.fraction > 0 );
		} else {
			return TestMove( move, endpos );
		}
	} else {
		if ( endpos ) {
			*endpos = trace.endpos;
		}

		return qtrue;
	}
}

qboolean Player::TestMove( Vector &move, Vector *endpos ) {
	trace_t trace;
	Vector  pos( origin + move );

	trace = G_Trace( origin, mins, maxs, pos, this, MASK_PLAYERSOLID, qtrue, "TestMove" );
	if ( trace.allsolid ) {
		// player is completely trapped in another solid
		if ( endpos ) {
			*endpos = origin;
		}
		return qfalse;
	}

	if ( trace.fraction < 1.0f ) {
		Vector up( origin );
		up.z += STEPSIZE;

		trace = G_Trace( origin, mins, maxs, up, this, MASK_PLAYERSOLID, qtrue, "TestMove" );
		if ( trace.fraction == 0.0f ) {
			if ( endpos ) {
				*endpos = origin;
			}
			return qfalse;
		}

		Vector temp( trace.endpos );
		Vector end( temp + move );

		trace = G_Trace( temp, mins, maxs, end, this, MASK_PLAYERSOLID, qtrue, "TestMove" );
		if ( trace.fraction == 0.0f ) {
			if ( endpos ) {
				*endpos = origin;
			}
			return qfalse;
		}

		temp = trace.endpos;

		Vector down( trace.endpos );
		down.z = origin.z;

		trace = G_Trace( temp, mins, maxs, down, this, MASK_PLAYERSOLID, qtrue, "TestMove" );
	}

	if ( endpos ) {
		*endpos = trace.endpos;
	}

	return qtrue;
}

qboolean Player::RopeMove( Vector &move, Vector *endpos ) {
	if ( rope_grabbed ) {
		if ( rope_grabbed->CanClimb( move.z ) ) {
			rope_grabbed->Climb( move.z );
			*endpos = origin;
			return qtrue;
		}
	}
	return qfalse;
}

float Player::TestMoveDist( Vector &move ) {
	Vector endpos;

	TestMove( move, &endpos );
	endpos -= origin;

	return endpos.length();
}

void Player::UpdateJumpingReticle( void ) {
	Vector  forward;
	Weapon *weapon;
	trace_t trace;
	float   maxdist;
	float   dist;

	if ( jumped ) {
		jump_reticule->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_PENTAGRAM );
		jump_reticule_fade_time = level.time + 1.0;
		return;
	}

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( edict->s.renderfx & RF_DONTDRAW ) {
		jump_reticule->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_PENTAGRAM );
		return;
	}

	if ( ( !( velocity.length() < 1 ) || ( ( movecontrol != MOVECONTROL_USER ) && ( movecontrol != MOVECONTROL_LEGS ) && ( movecontrol != MOVECONTROL_ANIM ) && ( movecontrol != MOVECONTROL_ABSOLUTE ) ) ) &&
		( !weapon || ( weapon->classinfo() != &DemonDice::ClassInfo ) ) ) {
		jump_reticule->edict->s.renderfx2 &= ~RF2_TARGETED;
		jump_reticule->edict->s.renderfx2 &= ~RF2_PENTAGRAM;
		jump_reticule_fade_time = level.time + 1.0;
		return;
	}

	v_angle.AngleVectors( &forward, NULL, NULL );
	jump_reticule->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_PENTAGRAM );

	Vector start = EyePosition();
	Vector end = start + forward * 640;

	trace = G_Trace( start, vec_zero, vec_zero, end, this, MASK_PLAYERSOLID, qfalse, "UpdateJumpingReticle" );
	if ( ( trace.fraction == 1.0f ) || ( trace.plane.normal[2] < 0.4f ) ) {
		return;
	}

	jump_reticule->setOrigin( trace.endpos );
	if ( poweruptype & POWERUP_GRASSHOPPERTEA ) {
		maxdist = 400;
	} else {
		maxdist = 200;
	}

	dist = DistanceTo( jump_reticule );
	if ( weapon && ( weapon->classinfo() == &DemonDice::ClassInfo ) ) {
		if ( ( dist < 300 ) && ( trace.plane.normal[2] > 0.7f ) ) {
			if ( maxdist > dist ) {
				jump_reticule->edict->s.renderfx2 |= ( RF2_TARGETED | RF2_PENTAGRAM | RF2_HIDDEN );
			} else {
				jump_reticule->edict->s.renderfx2 |= ( RF2_PENTAGRAM | RF2_HIDDEN );
			}
		}
	} else if ( g_jumpreticle->integer && ( DistanceTo( jump_reticule ) < maxdist ) && ( trace.plane.normal[2] > 0.7f ) ) {
		jump_reticule->edict->s.alpha = 1.0 - ( jump_reticule_fade_time - level.time );
		if ( jump_reticule->edict->s.alpha > 1 ) {
			jump_reticule->edict->s.alpha = 1;
		}
		jump_reticule->edict->s.renderfx2 |= ( RF2_TARGETED | RF2_HIDDEN );
	}
}

void Player::CheckMoveFlags( void ) {
	trace_t trace;
	Vector  start;
	Vector  end;
	float   startz;
	float   oldsp;
	Vector  olddir( oldvelocity.x, oldvelocity.y, 0 );

	MatrixTransformVector( base_righthand_pos, orientation, righthand_pos );
	MatrixTransformVector( base_lefthand_pos, orientation, lefthand_pos );
	righthand_pos += origin;
	lefthand_pos += origin;

	// trace up to see if the player's hands are not in a solid
	end.x = origin.x;
	end.y = origin.y;
	end.z = origin.z + 208;
	trace = G_Trace( origin, min4x4, max4x4x8, end, this, MASK_DEADSOLID, qfalse, "CheckMoveFlags" );
	startz = trace.endpos[2];

	//
	// get the right hand ledge height for grabbing ledges
	//
	end = righthand_pos;
	end.z = origin.z;
	start.x = end.x;
	start.y = end.y;
	start.z = startz;

	trace = G_Trace( start, min4x4, max4x4x8, end, this, MASK_DEADSOLID, qfalse, "CheckMoveFlags" );
	ledgeheight_right = end.z + ( start.z - end.z ) * ( 1.0f - trace.fraction );

	if ( ( trace.fraction == 1 ) || ( trace.plane.normal[2] < 0.9 ) )
		ledgeheight_right = MIN_Z;

	if ( trace.startsolid ) {
		start.z = ledgeheight_right;
		trace = G_Trace( start, min4x4, max4x4x8, start, this, MASK_DEADSOLID, qfalse, "CheckMoveFlags" );
		if ( trace.startsolid ) {
			ledgeheight_right = MIN_Z;
		}
	}

	if (
		( ledgeheight_right != MIN_Z ) &&
		trace.ent &&
		( trace.ent->entity->isSubclassOf( HorizontalPipe ) || ( trace.ent->entity->velocity.length() > 0 ) || ( trace.ent->entity->avelocity.length() > 0 ) ) ) {
		ledgeheight_right = MIN_Z;
	}

	//
	// get the left hand ledge height for grabbing ledges
	//
	if ( ledgeheight_right != MIN_Z ) {
		end = lefthand_pos;
		end.z = origin.z;
		start.x = end.x;
		start.y = end.y;
		start.z = startz;

		trace = G_Trace( start, min4x4, max4x4x8, end, this, MASK_DEADSOLID, qfalse, "CheckMoveFlags" );
		ledgeheight_left = end.z + ( start.z - end.z ) * ( 1.0f - trace.fraction );

		if ( ( trace.fraction == 1 ) || ( trace.plane.normal[2] < 0.9 ) ) {
			ledgeheight_left = MIN_Z;
			ledgeheight_right = MIN_Z;
		}

		if ( trace.startsolid ) {
			start.z = ledgeheight_left;
			trace = G_Trace( start, min4x4, max4x4x8, start, this, MASK_DEADSOLID, qfalse, "CheckMoveFlags" );
			if ( trace.startsolid ) {
				ledgeheight_left = MIN_Z;
			}
		}

		if (
			( ledgeheight_left != MIN_Z ) &&
			trace.ent &&
			( trace.ent->entity->isSubclassOf( HorizontalPipe ) || ( trace.ent->entity->velocity.length() > 0 ) ) ) {
			ledgeheight_left = MIN_Z;
		}
	} else {
		ledgeheight_left = MIN_Z;
	}

	//
	// Check if moving forward will cause the player to fall
	//
	start = origin + yaw_forward * 30.0f;
	end = start;
	end.z -= STEPSIZE * 2;
	start.z += 30;

	trace = G_Trace( start, mins, maxs, end, this, MASK_PLAYERSOLID, qtrue, "CheckMoveFlags" );
	canfall = !( trace.fraction < 1.0f );

	if ( !groundentity && ( velocity.z < 0 ) ) {
		falling = true;
		hardimpact = false;
	} else {
		hardimpact = ( oldvelocity.z < -400.0f );
		falling = false;
	}

	// check for running into walls
	oldsp = VectorNormalize( olddir );
	if ( ( oldsp > 250.0f ) && ( velocity * olddir < 5.0f ) ) {
		moveresult = MOVERESULT_HITWALL;
	}

	//
	// Check if the player is at a door, pushobject, or useanim
	//
	start = origin;
	end = start + yaw_forward * 64.0f;
	trace = G_Trace( start, mins, maxs, end, this, MASK_USABLE, qtrue, "CheckMoveFlags" );

	if ( trace.ent && trace.ent->entity && ( trace.ent->entity != world ) ) {
		atobject = trace.ent->entity;
		atobject_dist = trace.fraction * 64.0f;
		atobject_dir.setXYZ( -trace.plane.normal[0], -trace.plane.normal[1], -trace.plane.normal[2] );
	} else {
		atobject = NULL;
	}
}

qboolean Player::CheckMove( Vector &move, Vector *endpos ) {
	switch ( movecontrol ) {
	case MOVECONTROL_MONKEYBARS:
		return MonkeyBarMove( move, endpos );
		break;

	case MOVECONTROL_PIPECRAWL:
	case MOVECONTROL_PIPEHANG:
		return PipeMove( move, endpos );
		break;

	case MOVECONTROL_ROPE_MOVE:
		return RopeMove( move, endpos );
		break;

	default:
		return AnimMove( move, endpos );
		break;
	}
}

float Player::CheckMoveDist( Vector &move ) {
	Vector endpos;

	CheckMove( move, &endpos );
	endpos -= origin;

	return endpos.length();
}

void Player::LoadStateTable( void ) {
	statemap_Legs = NULL;
	statemap_Torso = NULL;

	legs_conditionals.FreeObjectList();
	torso_conditionals.FreeObjectList();

	statemap_Legs = GetStatemap( str( g_statefile->string ) + "_Legs.st", (Condition<Class> *)Conditions, &legs_conditionals, qtrue );
	statemap_Torso = GetStatemap( str( g_statefile->string ) + "_Torso.st", (Condition<Class> *)Conditions, &torso_conditionals, qtrue );

	animdone_Legs = false;
	animdone_Torso = false;

	movecontrol = MOVECONTROL_USER;

	currentState_Legs = statemap_Legs->FindState( "STAND" );
	currentState_Torso = statemap_Torso->FindState( "STAND" );

	str legsAnim( currentState_Legs->getLegAnim( *this, &legs_conditionals ) );
	if ( legsAnim == "" ) {
		partAnim[legs] = "";
		ClearLegsAnim();
	} else if ( legsAnim != "none" ) {
		SetAnim( legsAnim, legs );
	}

	str torsoAnim( currentState_Torso->getTorsoAnim( *this, &torso_conditionals ) );
	if ( torsoAnim == "" ) {
		partAnim[torso] = "";
		ClearTorsoAnim();
	} else if ( torsoAnim != "none" ) {
		SetAnim( torsoAnim.c_str(), torso );
	}

	movecontrol = currentState_Legs->getMoveType();
	if ( ( movecontrol < ( sizeof( MoveStartFuncs ) / sizeof( MoveStartFuncs[0] ) ) ) && ( MoveStartFuncs[movecontrol] ) ) {
		( this->*MoveStartFuncs[movecontrol] )();
	}

	SetViewAngles( v_angle );
}

void Player::ResetState( Event *ev ) {
	if ( rope_grabbed ) {
		rope_grabbed->Release( this );
	}

	movecontrol = MOVECONTROL_USER;
	LoadStateTable();
}

void Player::StartHang( void ) {
	Vector  hand;
	trace_t trace;
	float   ang;
	float   ledgeheight;

	if ( ( ledgeheight_right <= MIN_Z ) || ( ledgeheight_left <= MIN_Z ) ) {
		return;
	}

	ledgeheight = max( ledgeheight_left, ledgeheight_right );

	hand = righthand_pos - origin;
	if ( ledgeheight > origin.z ) {
		origin.z = ledgeheight - hand.z - 1.0f;
	}

	Vector start( origin.x, origin.y, hand.z - 2.0f + origin.z );
	Vector end( start + yaw_forward * 24.0f );

	start -= yaw_forward * 8.0f;

	trace = G_Trace( start, min_box_8x8, max_box_8x8, end, this, MASK_DEADSOLID, qtrue, "StartHang" );
	if ( trace.fraction == 1.0f ) {
		return;
	}

	ang = vectoyaw( trace.plane.normal ) - 180;

	end = origin + yaw_forward * 8.0f;
	start = origin - yaw_forward * 1.0f;
	trace = G_Trace( start, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "StartHang" );
	if ( trace.fraction == 1.0f ) {
		return;
	}

	v_angle.y = ang;
	SetViewAngles( v_angle );
	angles.y = ang;
	setAngles( angles );
	setOrigin( trace.endpos - yaw_forward * 0.4f );
}

void Player::StartPickup( void ) {
	Vector  start;
	Vector  end;
	trace_t trace;

	if ( WeaponsOut() ) {
		if ( !pickup_enemy ) {
			// put away our weapons
			Holster( qfalse );
			pickup_enemy = true;
		}
		return;
	}

	pickup_enemy = false;

	start = origin + Vector( 0, 0, 32 );
	end = start + yaw_forward * 64.0f;
	trace = G_Trace( start, vec_zero, vec_zero, end, this, MASK_PLAYERSOLID, qtrue, "StartPickup" );

	if ( trace.ent && trace.ent->entity && ( trace.ent->entity != world ) && trace.ent->entity->isSubclassOf( Actor ) ) {
	}
}

void Player::StartPush( void ) {
	trace_t trace;
	Vector  end( origin + yaw_forward * 64.0f );

	trace = G_Trace( origin, mins, maxs, end, this, MASK_SOLID, qtrue, "StartPush" );
	if ( trace.fraction == 1.0f ) {
		return;
	}
	v_angle.y = vectoyaw( trace.plane.normal ) - 180;
	SetViewAngles( v_angle );

	setOrigin( trace.endpos - yaw_forward * 0.4f );
}

void Player::StartClimbWall( void ) {
	trace_t trace;
	Vector  end( origin + yaw_forward * 20.0f );

	trace = G_Trace( origin, mins, maxs, end, this, MASK_SOLID, qtrue, "StartClimbWall" );
	if ( ( trace.fraction == 1.0f ) || !( trace.surfaceFlags & SURF_LADDER ) ) {
		return;
	}

	v_angle.y = vectoyaw( trace.plane.normal ) - 180;
	SetViewAngles( v_angle );

	setOrigin( trace.endpos - yaw_forward * 0.4f );
}

void Player::StartUseAnim( void ) {
	UseAnim *ua;
	Vector   neworg;
	Vector   newangles;
	str      newanim;
	str      state;
	str      camera;
	trace_t  trace;

	if ( toucheduseanim ) {
		ua = (UseAnim *)(Entity *)toucheduseanim;
	} else if ( atobject ) {
		ua = (UseAnim *)(Entity *)atobject;
	} else {
		return;
	}

	useitem_in_use = ua;
	toucheduseanim = NULL;
	atobject = NULL;

	if ( ua->GetInformation( this, &neworg, &newangles, &newanim, &useanim_numloops, &state, &camera ) ) {
		trace = G_Trace( origin, mins, maxs, neworg, this, MASK_PLAYERSOLID, qtrue, "StartUseAnim" );
		if ( trace.startsolid || ( trace.fraction < 1.0f ) ) {
			gi.DPrintf( "Move to UseAnim was blocked.\n" );
		}

		if ( !trace.startsolid ) {
			setOrigin( trace.endpos );
		}

		setAngles( newangles );
		v_angle.y = newangles.y;
		SetViewAngles( v_angle );

		movecontrol = MOVECONTROL_ABSOLUTE;

		if ( state.length() ) {
			State *newState;

			newState = statemap_Torso->FindState( state );
			if ( newState ) {
				EvaluateState( newState );
			} else {
				gi.DPrintf( "Could not find state %s on UseAnim\n", state.c_str() );
			}
		} else {
			if ( currentState_Torso ) {
				if ( camera.length() ) {
					currentState_Torso->setCameraType( camera );
				} else {
					currentState_Torso->setCameraType( "behind" );
				}
			}
			SetAnim( newanim, legs );
		}
	}
}

void Player::StartLoopUseAnim( void ) {
	useanim_numloops--;
}

void Player::FinishUseAnim( Event *ev ) {
	UseAnim *ua;

	if ( !useitem_in_use )
		return;

	ua = (UseAnim *)(Entity *)useitem_in_use;
	ua->TriggerTargets( this );
	useitem_in_use = NULL;
}

void Player::SetupUseObject( void ) {
	UseObject *uo;
	Vector     neworg;
	Vector     newangles;
	str        state;
	trace_t    trace;

	if ( atobject ) {
		uo = (UseObject *)(Entity *)atobject;
	} else {
		return;
	}

	useitem_in_use = uo;

	uo->Setup( this, &neworg, &newangles, &state );
	{
		trace = G_Trace( neworg, mins, maxs, neworg, this, MASK_PLAYERSOLID, qtrue, "SetupUseObject - 1" );
		if ( trace.startsolid || trace.allsolid ) {
			trace = G_Trace( origin, mins, maxs, neworg, this, MASK_PLAYERSOLID, qtrue, "SetupUseObject - 2" );
			if ( trace.startsolid || ( trace.fraction < 1.0f ) ) {
				gi.DPrintf( "Move to UseObject was blocked.\n" );
			}
		}

		if ( !trace.startsolid ) {
			setOrigin( trace.endpos );
		}

		setAngles( newangles );
		v_angle.y = newangles.y;
		SetViewAngles( v_angle );

		movecontrol = MOVECONTROL_ABSOLUTE;

		if ( state.length() ) {
			State *newState;

			newState = statemap_Torso->FindState( state );
			if ( newState ) {
				EvaluateState( newState );
			} else {
				gi.DPrintf( "Could not find state %s on UseObject\n", state.c_str() );
			}
		}
	}
}

void Player::StartUseObject( Event *ev ) {
	UseObject *uo;

	if ( !useitem_in_use )
		return;

	uo = (UseObject *)(Entity *)useitem_in_use;
	uo->Start();
}

void Player::FinishUseObject( Event *ev ) {
	UseObject *uo;

	if ( !useitem_in_use )
		return;

	uo = (UseObject *)(Entity *)useitem_in_use;
	uo->Stop( this );
	useitem_in_use = NULL;
}

void Player::StartPipeCrawl( void ) {
	trace_t trace;
	float   ang;
	float   dist;
	Vector  pos;
	float   horizang;

	if ( !horizontalpipe ) {
		return;
	}

	//
	// make sure the correct pm_flags get set for the CheckGround call
	//
	if ( movecontrol == MOVECONTROL_PIPECRAWL ) {
		client->ps.pm_flags |= PMF_NO_PREDICTION | PMF_LEGS_LIFTED;
	}

	//
	// this ensures that our boudning boxes are correct
	//
	CheckGround();

	Vector end( origin.x, origin.y, righthand_pos.z + 1 - maxs.z );

	trace = G_Trace( origin, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "StartPipeCrawl" );
	setOrigin( trace.endpos );

	horizang = ( (HorizontalPipe *)(Entity *)horizontalpipe )->dir;
	ang = AngleSubtract( v_angle.y, horizang );
	if ( Q_fabs( ang ) > 90.0f ) {
		v_angle.y = horizang + 180.0f;
	} else {
		v_angle.y = horizang;
	}

	SetViewAngles( v_angle );

	pos = origin - horizontalpipe->centroid;
	dist = pos * yaw_left;

	setOrigin( origin - yaw_left * dist );
}

void Player::StartMonkeyBars( void ) {
	trace_t trace;
	Vector  oldang( v_angle );

	if ( monkeybar_right <= MIN_Z ) {
		return;
	}

	Vector end( origin.x, origin.y, monkeybar_right - ( righthand_pos.z - origin.z ) );

	trace = G_Trace( origin, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "StartMonkeyBars" );
	setOrigin( trace.endpos );

	//v_angle[ YAW ] = monkeybar_dir;
	v_angle[YAW] = (int)( anglemod( v_angle[YAW] + 45.0f ) / 90.0f ) * 90.0f;
	SetViewAngles( v_angle );

	if ( !CheckMove( vec_zero ) ) {
		SetViewAngles( oldang );
	}
}

void Player::StartStepUp( void ) {
	Vector  delta;
	Vector  end( origin + yaw_forward * 24.0f );
	trace_t trace;

	gi.Anim_Delta( edict->s.modelindex, edict->s.anim & ANIM_MASK, delta );
	animheight = delta.z + origin.z;

	trace = G_Trace( origin, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "StartStepUp" );

	v_angle.y = vectoyaw( trace.plane.normal ) - 180;
	SetViewAngles( v_angle );
	setOrigin( trace.endpos );
}

void Player::StepUp( Event *ev ) {
	float   ledgeheight;
	trace_t trace;

	ledgeheight = max( ledgeheight_left, ledgeheight_right );
	if ( ledgeheight > animheight ) {
		Vector end( origin );

		end.z += ledgeheight - animheight;
		trace = G_Trace( origin, mins, maxs, end, this, MASK_DEADSOLID, qtrue, "StartStepUp" );
		setOrigin( trace.endpos );
	}
}

void Player::Turn( Event *ev ) {
	float  yaw;
	Vector oldang( v_angle );

	yaw = ev->GetFloat( 1 );

	v_angle[YAW] = (int)( anglemod( v_angle[YAW] ) / 22.5f ) * 22.5f;
	SetViewAngles( v_angle );

	if ( !CheckMove( vec_zero ) ) {
		SetViewAngles( oldang );
		return;
	}

	CancelEventsOfType( EV_Player_TurnUpdate );

	ev = new Event( EV_Player_TurnUpdate );
	ev->AddFloat( yaw / 5.0f );
	ev->AddFloat( 0.5f );
	ProcessEvent( ev );
}

void Player::TurnUpdate( Event *ev ) {
	float  yaw;
	float  timeleft;
	Vector oldang( v_angle );

	yaw = ev->GetFloat( 1 );
	timeleft = ev->GetFloat( 2 );
	timeleft -= 0.1f;

	if ( timeleft > 0 ) {
		ev = new Event( EV_Player_TurnUpdate );
		ev->AddFloat( yaw );
		ev->AddFloat( timeleft );
		PostEvent( ev, 0.1f );

		v_angle[YAW] += yaw;
		SetViewAngles( v_angle );
	} else {
		v_angle[YAW] = (int)( anglemod( v_angle[YAW] ) / 22.5f ) * 22.5f;
		SetViewAngles( v_angle );
	}

	if ( !CheckMove( vec_zero ) ) {
		SetViewAngles( oldang );
	}
}

void Player::TurnLegs( Event *ev ) {
	float yaw;

	yaw = ev->GetFloat( 1 );

	angles[YAW] += yaw;
	setAngles( angles );
}

void Player::RopeRelease( void ) {
	if ( rope_grabbed ) {
		rope_grabbed->Release( this );
	}

	movecontrol = MOVECONTROL_USER;
}

void Player::RopeGrab( void ) {
	if ( rope_touch && !rope_grabbed ) {
		// pass in origin offset
		rope_touch->Grab( this, maxs.z - mins.z );
	}

	rope_touch = NULL;
	movecontrol = MOVECONTROL_USER;
}

void Player::EvaluateState( State *forceTorso, State *forceLegs ) {
	int           count;
	State        *laststate_Legs;
	State        *laststate_Torso;
	State        *startstate_Legs;
	State        *startstate_Torso;
	movecontrol_t move;

	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		return;
	}

	// Evaluate the current state.
	// When the state changes, we reevaluate the state so that if the
	// conditions aren't met in the new state, we don't play one frame of
	// the animation for that state before going to the next state.
	startstate_Torso = laststate_Torso = currentState_Torso;
	count = 0;
	do {
		// since we could get into an infinite loop here, do a check
		// to make sure we don't.
		count++;
		if ( count > 10 ) {
			gi.DPrintf( "Possible infinite loop in state '%s'\n", currentState_Torso->getName() );
			assert( 0 );
			if ( count > 20 ) {
				gi.Error( ERR_DROP, "Stopping due to possible infinite state loop\n" );
				break;
			}
		}

		laststate_Torso = currentState_Torso;

		if ( forceTorso )
			currentState_Torso = forceTorso;
		else
			currentState_Torso = currentState_Torso->Evaluate( *this, &torso_conditionals );

		animdone_Torso = false;
		if ( movecontrol != MOVECONTROL_LEGS ) {
			animdone_Legs = false;
		}
		if ( laststate_Torso != currentState_Torso ) {
			// Process exit commands of the last state
			laststate_Torso->ProcessExitCommands( this );

			// Process entry commands of the new state
			currentState_Torso->ProcessEntryCommands( this );

			if ( waitForState.length() && ( !waitForState.icmpn( currentState_Torso->getName(), waitForState.length() ) ) ) {
				waitForState = "";
				PlayerDone( NULL );
			}

			move = currentState_Torso->getMoveType();

			str legsAnim( currentState_Torso->getLegAnim( *this, &torso_conditionals ) );
			str torsoAnim( currentState_Torso->getTorsoAnim( *this, &torso_conditionals ) );

			if ( legsAnim != "" ) {
				animdone_Legs = false;
				SetAnim( legsAnim, legs );
			} else if ( move == MOVECONTROL_LEGS ) {
				if ( !currentState_Legs ) {
					animdone_Legs = false;
					currentState_Legs = statemap_Legs->FindState( "STAND" );

					legsAnim = currentState_Legs->getLegAnim( *this, &legs_conditionals );
					if ( legsAnim == "" ) {
						partAnim[legs] = "";
						ClearLegsAnim();
					} else if ( legsAnim != "none" ) {
						SetAnim( legsAnim, legs );
					}
				} else {
					str lastLegsAnim( laststate_Torso->getLegAnim( *this, &torso_conditionals ) );

					if ( ( lastLegsAnim != "" ) && ( lastLegsAnim != "none" ) ) {
						lastLegsAnim = currentState_Legs->getLegAnim( *this, &legs_conditionals );
						if ( lastLegsAnim == "" ) {
							partAnim[legs] = "";
							ClearLegsAnim();
						} else if ( lastLegsAnim != "none" ) {
							SetAnim( lastLegsAnim.c_str(), legs );
						}
					}
				}
			} else {
				partAnim[legs] = "";
				ClearLegsAnim();
			}

			if ( torsoAnim == "" ) {
				partAnim[torso] = "";
				ClearTorsoAnim();
			} else if ( torsoAnim != "none" ) {
				SetAnim( torsoAnim.c_str(), torso );
			}

			if ( movecontrol != move ) {
				movecontrol = move;
				if ( ( move < ( sizeof( MoveStartFuncs ) / sizeof( MoveStartFuncs[0] ) ) ) && ( MoveStartFuncs[move] ) ) {
					( this->*MoveStartFuncs[move] )();
				}
			}

			SetViewAngles( v_angle );
		}
	} while ( laststate_Torso != currentState_Torso );

	// Evaluate the current state.
	// When the state changes, we reevaluate the state so that if the
	// conditions aren't met in the new state, we don't play one frame of
	// the animation for that state before going to the next state.
	startstate_Legs = laststate_Legs = currentState_Legs;
	if ( movecontrol == MOVECONTROL_LEGS ) {
		count = 0;
		do {
			// since we could get into an infinite loop here, do a check
			// to make sure we don't.
			count++;
			if ( count > 10 ) {
				gi.DPrintf( "Possible infinite loop in state '%s'\n", currentState_Legs->getName() );
				assert( 0 );
				if ( count > 20 ) {
					gi.Error( ERR_DROP, "Stopping due to possible infinite state loop\n" );
					break;
				}
			}

			if ( !currentState_Legs ) {
				currentState_Legs = statemap_Legs->FindState( "STAND" );
			}

			laststate_Legs = currentState_Legs;

			if ( forceLegs )
				currentState_Legs = forceLegs;
			else
				currentState_Legs = currentState_Legs->Evaluate( *this, &legs_conditionals );

			animdone_Legs = false;
			if ( laststate_Legs != currentState_Legs ) {
				// Process exit commands of the last state
				laststate_Legs->ProcessExitCommands( this );

				// Process entry commands of the new state
				currentState_Legs->ProcessEntryCommands( this );

				legs_state_time = level.time;

				if ( waitForState.length() && ( !waitForState.icmpn( currentState_Legs->getName(), waitForState.length() ) ) ) {
					waitForState = "";
					PlayerDone( NULL );
				}

				str legsAnim( currentState_Legs->getLegAnim( *this, &legs_conditionals ) );
				if ( legsAnim == "" ) {
					partAnim[legs] = "";
					ClearLegsAnim();
				} else if ( legsAnim != "none" ) {
					SetAnim( legsAnim, legs );
				}
			}
		} while ( laststate_Legs != currentState_Legs );
	} else {
		if ( currentState_Legs ) {
			currentState_Legs->ProcessExitCommands( this );
		}
		currentState_Legs = NULL;
	}

	if ( g_showplayeranim->integer ) {
		if ( last_leg_anim_name != AnimName( legs ) ) {
			gi.DPrintf( "Legs change from %s to %s\n", last_leg_anim_name.c_str(), AnimName( legs ) );
			last_leg_anim_name = AnimName( legs );
		}

		if ( last_torso_anim_name != AnimName( torso ) ) {
			gi.DPrintf( "Torso change from %s to %s\n", last_torso_anim_name.c_str(), AnimName( torso ) );
			last_torso_anim_name = AnimName( torso );
		}
	}

	if ( g_showplayerstate->integer ) {
		if ( startstate_Legs != currentState_Legs ) {
			gi.DPrintf( "Legs change from %s to %s\n",
				startstate_Legs ? startstate_Legs->getName() : "NULL",
				currentState_Legs ? currentState_Legs->getName() : "NULL" );
		}

		if ( startstate_Torso != currentState_Torso ) {
			gi.DPrintf( "Torso change from %s to %s\n",
				startstate_Torso ? startstate_Torso->getName() : "NULL",
				currentState_Torso ? currentState_Torso->getName() : "NULL" );
		}
	}

	// This is so we don't remember pain when we change to a state that has a PAIN condition
	pain = 0;
	// Every second drop accumulated pain by 1
	if ( (float)(int)( level.time ) == level.time ) {
		accumulated_pain -= 1;
		if ( accumulated_pain < 0 )
			accumulated_pain = 0;
	}
}

void Player::EventUseItem( Event *ev ) {
	const char  *name;
	weaponhand_t hand = WEAPON_RIGHT;

	if ( deadflag ) {
		return;
	}

	name = ev->GetString( 1 );

	Item *item = (Item *)FindItem( name );

	if ( item && item->isSubclassOf( InventoryItem ) ) {
		InventoryItem *ii = (InventoryItem *)item;
		Event         *ev1;

		ev1 = new Event( EV_InventoryItem_Use );
		ev1->AddEntity( this );
		ii->ProcessEvent( ev1 );
	} else {
		useWeapon( name, hand );
	}
}

void Player::GiveWeaponCheat( Event *ev ) {
	giveItem( ev->GetString( 1 ) );
}

void Player::GiveAllCheat( Event *ev ) {
	char *buffer;
	char *buf;
	char  com_token[MAX_STRING_CHARS];

	if ( deadflag ) {
		return;
	}

	if ( gi.FS_ReadFile( "global/giveall.scr", (void **)&buf, qtrue ) != -1 ) {
		buffer = buf;
		while ( 1 ) {
			strcpy( com_token, COM_ParseExt( &buffer, qtrue ) );

			if ( !com_token[0] )
				break;

			// Create the event
			ev = new Event( com_token );

			// get the rest of the line
			while ( 1 ) {
				strcpy( com_token, COM_ParseExt( &buffer, qfalse ) );
				if ( !com_token[0] )
					break;

				ev->AddToken( com_token );
			}

			this->ProcessEvent( ev );
		}
		gi.FS_FreeFile( buf );
	}
}

void Player::GodCheat( Event *ev ) {
	const char *msg;

	if ( ev->NumArgs() > 0 ) {
		if ( ev->GetInteger( 1 ) ) {
			flags |= FL_GODMODE;
		} else {
			flags &= ~FL_GODMODE;
		}
	} else {
		flags ^= FL_GODMODE;
	}

	if ( ev->GetSource() == EV_FROM_CONSOLE ) {
		if ( !( flags & FL_GODMODE ) ) {
			msg = "godmode OFF\n";
		} else {
			msg = "godmode ON\n";
		}

		gi.SendServerCommand( edict - g_entities, "print \"%s\"", msg );
	}
}

void Player::Kill( Event *ev ) {
	if ( ( level.time - respawn_time ) < 5 ) {
		return;
	}

	flags &= ~FL_GODMODE;
	health = 1;
	Damage( this, this, 10, origin, vec_zero, vec_zero, 0, DAMAGE_NO_PROTECTION, MOD_SUICIDE );
}

void Player::NoTargetCheat( Event *ev ) {
	const char *msg;

	flags ^= FL_NOTARGET;
	if ( !( flags & FL_NOTARGET ) ) {
		msg = "notarget OFF\n";
	} else {
		msg = "notarget ON\n";
	}

	gi.SendServerCommand( edict - g_entities, "print \"%s\"", msg );
}

void Player::NoclipCheat( Event *ev ) {
	const char *msg;

	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		setMoveType( MOVETYPE_WALK );
		msg = "noclip OFF\n";

		// reset the state machine so that her animations are correct
		ResetState( NULL );
		ClearTorsoAnim();
	} else {
		if ( rope_grabbed ) {
			rope_grabbed->Release( this );
		}

		client->ps.feetfalling = false;
		movecontrol = MOVECONTROL_USER;

		setMoveType( MOVETYPE_NOCLIP );
		msg = "noclip ON\n";
	}

	gi.SendServerCommand( edict - g_entities, "print \"%s\"", msg );
}

void Player::GameVersion( Event *ev ) {
	gi.SendServerCommand( edict - g_entities, "print \"%s : %s\n\"", GAMEVERSION, __DATE__ );
}

void Player::SetFov( float newFov ) {
	fov = newFov;

	if ( ( fov < 90 ) && DM_FLAG( DF_FIXED_FOV ) ) {
		fov = 90;
		return;
	}

	if ( fov < 1 ) {
		fov = 90;
	} else if ( fov > 160 ) {
		fov = 160;
	}
}

void Player::Fov( Event *ev ) {
	if ( ev->NumArgs() < 1 ) {
		gi.SendServerCommand( edict - g_entities, "print \"Fov = %d\n\"", fov );
		return;
	}

	SetFov( ev->GetFloat( 1 ) );
}

/*
===============
CalcRoll

===============
*/
float Player::CalcRoll( void ) {
	float  sign;
	float  side;
	float  value;
	Vector l;

	angles.AngleVectors( NULL, &l, NULL );
	side = velocity * l;
	sign = side < 0 ? 4 : -4;
	side = fabs( side );

	value = sv_rollangle->value;

	if ( side < sv_rollspeed->value ) {
		side = side * value / sv_rollspeed->value;
	} else {
		side = value;
	}

	return side * sign;
}

void Player::GravityNodes( void ) {
	Vector   grav;
	Vector   gravnorm;
	Vector   velnorm;
	float    dot;
	qboolean force;
	float    max_speed;

	//
	// Check for gravity pulling points
	//

	// no pull during waterjumps
	if ( client->ps.pm_flags & PMF_TIME_WATERJUMP ) {
		return;
	}

	grav = gravPathManager.CalculateGravityPull( *this, origin, &force, &max_speed );

	// Check for unfightable gravity.
	if ( force && grav != vec_zero ) {
		velnorm = velocity;
		velnorm.normalize();

		gravnorm = grav;
		gravnorm.normalize();

		dot = gravnorm.x * velnorm.x + gravnorm.y * velnorm.y + gravnorm.z * velnorm.z;

		// This prevents the player from trying to swim upstream
		if ( dot < 0 ) {
			float  tempdot;
			Vector tempvec;

			tempdot = 0.2f - dot;
			tempvec = velocity * tempdot;
			velocity = velocity - tempvec;
		}
	}

	if ( grav != vec_zero ) {
		Vector new_velocity;

		new_velocity = velocity + grav;

		if ( new_velocity.length() < velocity.length() ) {
			// Is slowing down, defintely need to apply grav
			velocity = new_velocity;
		} else if ( velocity.length() < max_speed ) {
			// Applay grav

			velocity = new_velocity;

			// Make sure we aren't making the player go too fast

			if ( velocity.length() > max_speed ) {
				velocity.normalize();
				velocity *= max_speed;
			}
		} else {
			// Going too fast but still want to pull the player up if any z velocity in grav

			grav.x = 0;
			grav.y = 0;

			velocity = velocity + grav;
		}
	}
}

//
// PMove Events
//
void Player::ProcessPmoveEvents( int event ) {
	float damage;

	switch ( event ) {
	case EV_NONE:
		break;
	case EV_FALL_SHORT:
		break;
	case EV_FALL_MEDIUM:
	case EV_FALL_FAR:
	case EV_FALL_FATAL:
		if ( event == EV_FALL_FATAL ) {
			damage = 1000;
		} else if ( event == EV_FALL_FAR ) {
			damage = 20;
		} else {
			damage = 5;
		}
		if ( !DM_FLAG( DF_NO_FALLING ) ) {
			Damage( world, world, (int)damage, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_FALLING );
		}
		break;
	case EV_TERMINAL_VELOCITY:
		Sound( "snd_fall", CHAN_VOICE );
		break;

	case EV_WATER_TOUCH: // foot touches
		if ( watertype & CONTENTS_LAVA ) {
			Sound( "snd_burn", CHAN_LOCAL );
		} else {
			Animate *water;
			trace_t  trace;
			Vector   start;
			float    scale;

			Sound( "impact_playersplash", CHAN_AUTO );

			// Find the correct place to put the splash

			start = origin + Vector( 0, 0, 90 );
			trace = G_Trace( start, vec_zero, vec_zero, origin, NULL, MASK_WATER, qfalse, "ProcessPmoveEvents" );

			// Figure out a good scale for the splash

			scale = 1 + ( velocity[2] + 400.0 ) / -1500.0;

			if ( scale < 1 )
				scale = 1;
			else if ( scale > 1.5 )
				scale = 1.5;

			// Spawn in a water splash

			water = new Animate;

			water->setOrigin( trace.endpos );
			water->setModel( "fx_splashsmall.tik" );
			water->setScale( scale );
			water->RandomAnimate( "idle" );
			water->PostEvent( EV_Remove, 5 );
		}
		break;
	case EV_WATER_LEAVE: // foot leaves
		Sound( "impact_playerleavewater", CHAN_AUTO );
		if ( mock_turtle_shell && shell_ent ) {
			shell_ent->ProcessEvent( EV_Detach );
			shell_ent->ProcessEvent( EV_Remove );
			shell_ent = NULL;
		}
		PostEvent( EV_Player_RestoreWeapon, 1 );
		if ( breath_effect ) {
			Event *ev;

			breath_effect->CancelEventsOfType( EV_Anim );
			ev = new Event( EV_Anim );
			ev->AddString( "bubble_off" );
			breath_effect->PostEvent( ev, level.fixedframetime );
			ev = new Event( EV_SetAlpha );
			ev->AddFloat( 1 );
			breath_effect->PostEvent( ev, level.fixedframetime );
		}
		break;
	case EV_WATER_UNDER: // head touches
		Sound( "impact_playersubmerge", CHAN_AUTO );
		break;
	case EV_WATER_CLEAR: // head leaves
		Sound( "snd_gasp", CHAN_LOCAL );
		break;
	}
}

/*
=============
WorldEffects
=============
*/
void Player::WorldEffects( void ) {
	Event *event;
	float  time;

	if ( deadflag == DEAD_DEAD ) {
		// if we are dead, no world effects
		if ( breath_effect ) {
			breath_effect->CancelEventsOfType( EV_Anim );
			breath_effect->CancelEventsOfType( EV_SetAlpha );

			event = new Event( EV_Anim );
			event->AddString( "bubble_off" );
			breath_effect->ProcessEvent( event );
		}
		return;
	}

	if ( movetype == MOVETYPE_NOCLIP ) {
		if ( old_waterlevel && breath_effect ) {
			breath_effect->CancelEventsOfType( EV_Anim );
			breath_effect->CancelEventsOfType( EV_SetAlpha );

			event = new Event( EV_Anim );
			event->AddString( "bubble_off" );
			breath_effect->ProcessEvent( event );
		}

		// don't need air
		ResetDrownTime();
		return;
	}

	//
	// check for on fire
	//
	if ( on_fire ) {
		if ( next_painsound_time < level.time ) {
			next_painsound_time = level.time + 4;
			Sound( "snd_onfire", CHAN_LOCAL );
		}
	}

	//
	// check for lava
	//
	if ( watertype & CONTENTS_LAVA ) {
		if ( next_drown_time < level.time ) {
			next_drown_time = level.time + 0.2f;
			Damage( world, world, 10 * waterlevel, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_LAVA );
		}
		if ( next_painsound_time < level.time ) {
			next_painsound_time = level.time + 3;
			Sound( "snd_burned", CHAN_LOCAL );
		}
	}

	//
	// check for slime
	//
	if ( watertype & CONTENTS_SLIME ) {
		if ( next_drown_time < level.time ) {
			next_drown_time = level.time + 0.4f;
			Damage( world, world, 3 * waterlevel, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_SLIME );
		}
		if ( next_painsound_time < level.time ) {
			next_painsound_time = level.time + 5;
			Sound( "snd_burned", CHAN_LOCAL );
		}
	}

	//
	// check for drowning
	//
	if ( waterlevel == 3 ) {
		if ( edict->s.renderfx2 & RF2_FROZEN ) {
			ResetDrownTime();
		}

		if ( flags & FL_GODMODE ) {
			air_finished = level.time + 5;
		}

		// if out of air, start drowning
		if ( ( air_finished < level.time ) && !( flags & FL_GODMODE ) ) {
			// drown!
			if ( next_drown_time < level.time && health > 0 ) {
				next_drown_time = level.time + 0.5f;

				if ( !breath_effect ) {
					breath_effect = new Animate;
					breath_effect->setModel( "fx_alicebreath.tik" );
					breath_effect->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" ), qtrue, vec_zero );
				}

				event = new Event( EV_Anim );
				event->AddString( "bubble_on" );
				breath_effect->ProcessEvent( event );

				event = new Event( EV_SetAlpha );
				event->AddFloat( 1.0f );
				breath_effect->ProcessEvent( event );

				event = new Event( EV_Anim );
				event->AddString( "bubble_off" );
				breath_effect->PostEvent( event, 0.3f );

				drown_damage = 12;

				// play a gurp sound instead of a normal pain sound
				if ( health <= drown_damage ) {
					Sound( "snd_drown", CHAN_LOCAL );
					BroadcastSound( SOUND_RADIUS );
				} else if ( rand() & 1 ) {
					Sound( "snd_choke", CHAN_LOCAL );
					BroadcastSound( SOUND_RADIUS );
				} else {
					Sound( "snd_choke", CHAN_LOCAL );
					BroadcastSound( SOUND_RADIUS );
				}

				Damage( world, world, drown_damage, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_DROWN );
			}
		}
	} else {
		ResetDrownTime();
		drown_damage = 2;
	}

	// If on a rope, increase gravity on the player
//   if ( rope_grabbed )
//      {
//      velocity.z += -1250 * level.frametime;
//      }

	GravityNodes();

	if ( waterlevel != old_waterlevel ) {
		if ( ( waterlevel > 1 ) && ( old_waterlevel < 2 ) && mock_turtle_shell && !swims_in_water && !( watertype & CONTENTS_LAVA ) ) {
			if ( !shell_ent ) {
				shell_ent = new Animate;
				shell_ent->setModel( "mock_shell_alice.tik" );
				shell_ent->SurfaceCommand( "all", "+skin1" );
				shell_ent->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "tag_back" ), qtrue, vec_zero );
			}

			if ( !weapon_to_restore ) {
				weapon_to_restore = GetActiveWeapon( WEAPON_RIGHT );

				event = new Event( EV_Player_UseItem );
				event->AddString( "knife" );
				ProcessEvent( event );
			}
		}

		if ( ( waterlevel < 2 ) && ( old_waterlevel > 1 ) ) {
			breath_effect->CancelEventsOfType( EV_Anim );
			breath_effect->CancelEventsOfType( EV_SetAlpha );

			event = new Event( EV_Anim );
			event->AddString( "bubble_off" );
			breath_effect->ProcessEvent( event );

			if ( shell_ent ) {
				shell_ent->ProcessEvent( EV_Detach );
				shell_ent->ProcessEvent( EV_Remove );
				shell_ent = NULL;
			}

			PostEvent( EV_Player_RestoreWeapon, 1.0f );
		}

		if ( !waterlevel ) {
			if ( breath_effect ) {
				breath_effect->CancelEventsOfType( EV_Anim );
				breath_effect->CancelEventsOfType( EV_SetAlpha );

				event = new Event( EV_Anim );
				event->AddString( "bubble_off" );
				breath_effect->ProcessEvent( event );
			}

			PostEvent( EV_Player_RestoreWeapon, 1.0f );
		}

		if ( waterlevel == 3 ) {
			if ( !breath_effect ) {
				breath_effect = new Animate;
				breath_effect->setModel( "fx_alicebreath.tik" );
				breath_effect->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" ), qtrue, vec_zero );
			} else {
				breath_effect->CancelEventsOfType( EV_Anim );
				breath_effect->CancelEventsOfType( EV_SetAlpha );

				event = new Event( EV_Anim );
				event->AddString( "bubble_off" );
				breath_effect->ProcessEvent( event );
			}

			event = new Event( EV_Anim );
			event->AddString( "bubble_off" );
			breath_effect->ProcessEvent( event );

			time = mock_turtle_shell * 11.25 + 3.75;

			event = new Event( EV_Anim );
			event->AddString( "bubble_off" );
			breath_effect->PostEvent( event, time );

			event = new Event( EV_Anim );
			event->AddString( "bubble_on" );
			breath_effect->PostEvent( event, time );

			event = new Event( EV_SetAlpha );
			event->AddFloat( 1.0f );
			breath_effect->PostEvent( event, time );
		} else if ( old_waterlevel == 3 ) {
			breath_effect->CancelEventsOfType( EV_Anim );
			breath_effect->CancelEventsOfType( EV_SetAlpha );

			if ( shell_ent ) {
				shell_ent->ProcessEvent( EV_Detach );
				shell_ent->ProcessEvent( EV_Remove );
				shell_ent = NULL;

				event = new Event( EV_Anim );
				event->AddString( "bubble_off" );
				breath_effect->ProcessEvent( event );
			}
		}
	}

	old_waterlevel = waterlevel;
}

void Player::GetNextWeapon( Event *ev ) {
	Weapon *weapon;
	Event  *event;

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( !weapon ) {
		event = new Event( EV_Player_UseItem );
		event->AddString( "knife" );
		ProcessEvent( event );
	} else {
		weapon = NextWeapon( weapon );
		if ( weapon ) {
			event = new Event( EV_Player_UseItem );
			event->AddString( weapon->getName().c_str() );
			ProcessEvent( event );
		}
	}
}

void Player::GetPrevWeapon( Event *ev ) {
	Weapon *weapon;
	Event  *event;

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( !weapon ) {
		weapon = (Weapon *)FindItem( "w_knife.tik" );
		if ( !weapon ) {
			return;
		}
	}

	weapon = PreviousWeapon( weapon );
	if ( weapon ) {
		event = new Event( EV_Player_UseItem );
		event->AddString( weapon->getName().c_str() );
		ProcessEvent( event );
	}
}

/*
=============
AddBlend
=============
*/
void Player::AddBlend( float r, float g, float b, float a ) {
	float a2;
	float a3;

	if ( a <= 0 ) {
		return;
	}

	// new total alpha
	a2 = blend[3] + ( 1 - blend[3] ) * a;

	// fraction of color from old
	a3 = blend[3] / a2;

	blend[0] = blend[0] * a3 + r * ( 1 - a3 );
	blend[1] = blend[1] * a3 + g * ( 1 - a3 );
	blend[2] = blend[2] * a3 + b * ( 1 - a3 );
	blend[3] = a2;
}

/*
=============
CalcBlend
=============
*/
void Player::CalcBlend( void ) {
	int    contents;
	Vector vieworg;

	client->ps.stats[STAT_ADDFADE] = 0;
	blend[0] = blend[1] = blend[2] = blend[3] = 0;

	// add for contents
	vieworg = origin;
	vieworg[2] += viewheight;

	contents = gi.pointcontents( vieworg, 0 );

	if ( contents & CONTENTS_SOLID ) {
		// Outside of world
		//AddBlend( 0.8, 0.5, 0.0, 0.2 );
	} else if ( contents & CONTENTS_LAVA ) {
		AddBlend( level.lava_color[0], level.lava_color[1], level.lava_color[2], level.lava_alpha );
	} else if ( contents & CONTENTS_WATER ) {
		AddBlend( level.water_color[0], level.water_color[1], level.water_color[2], level.water_alpha );
	}

	// add for damage
	if ( damage_alpha > 0 ) {
		AddBlend( damage_blend[0], damage_blend[1], damage_blend[2], damage_alpha );

		// drop the damage value
		damage_alpha -= 0.06;
		if ( damage_alpha < 0 ) {
			damage_alpha = 0;
		}
		client->ps.blend[0] = blend[0];
		client->ps.blend[1] = blend[1];
		client->ps.blend[2] = blend[2];
		client->ps.blend[3] = blend[3];
	}

	// Do the cinematic fading
	float alpha = 1;

	level.m_fade_time -= level.frametime;

	// Return if we are completely faded in
	if ( ( level.m_fade_time <= 0 ) && ( level.m_fade_type == fadein ) ) {
		client->ps.blend[3] = 0 + damage_alpha;
		return;
	}

	// If we are faded out, and another fade out is coming in, then don't bother
	if ( ( level.m_fade_time_start > 0 ) && ( level.m_fade_type == fadeout ) ) {
		if ( client->ps.blend[3] >= 1 )
			return;
	}

	if ( level.m_fade_time_start > 0 )
		alpha = level.m_fade_time / level.m_fade_time_start;

	if ( level.m_fade_type == fadeout )
		alpha = 1.0f - alpha;

	if ( alpha < 0 )
		alpha = 0;

	if ( alpha > 1 )
		alpha = 1;

	switch ( level.m_fade_style ) {
	case alphablend:
		client->ps.blend[0] = level.m_fade_color[0];
		client->ps.blend[1] = level.m_fade_color[1];
		client->ps.blend[2] = level.m_fade_color[2];
		client->ps.blend[3] = level.m_fade_alpha * alpha;
		client->ps.stats[STAT_ADDFADE] = alphablend;
		break;
	case additive:
		client->ps.blend[0] = level.m_fade_color[0] * level.m_fade_alpha * alpha;
		client->ps.blend[1] = level.m_fade_color[1] * level.m_fade_alpha * alpha;
		client->ps.blend[2] = level.m_fade_color[2] * level.m_fade_alpha * alpha;
		client->ps.blend[3] = level.m_fade_alpha * alpha;
		client->ps.stats[STAT_ADDFADE] = additive;
		break;
	case drug:
		client->ps.blend[0] = level.m_fade_color[0] * level.m_fade_alpha * alpha;
		client->ps.blend[1] = level.m_fade_color[1] * level.m_fade_alpha * alpha;
		client->ps.blend[2] = level.m_fade_color[2] * level.m_fade_alpha * alpha;
		client->ps.blend[3] = level.m_fade_alpha * alpha;
		client->ps.stats[STAT_ADDFADE] = drug;
		break;
	case ice:
		client->ps.blend[0] = level.m_fade_color[0];
		client->ps.blend[1] = level.m_fade_color[1];
		client->ps.blend[2] = level.m_fade_color[2];
		client->ps.blend[3] = level.m_fade_alpha * alpha;
		client->ps.stats[STAT_ADDFADE] = ice;
		break;
	}
}

/*
===============
P_DamageFeedback

Handles color blends and view kicks
===============
*/

void Player::DamageFeedback( void ) {
	float realcount;
	float count;

	// if we are dead, don't setup any feedback
	if ( health <= 0 ) {
		damage_count = 0;
		damage_blood = 0;
		damage_alpha = 0;
		VectorClear( damage_angles );
		return;
	}

#define DAMAGE_MAX_PITCH_SCALE 0.3f
#define DAMAGE_MAX_YAW_SCALE 0.3f

	if ( damage_blood > damage_count ) {
		float pitch_delta;
		float yaw_delta;

		damage_angles = damage_from.toAngles();
		pitch_delta = AngleDelta( angles.x, damage_angles.x ) / 90.0f;
		yaw_delta = AngleDelta( angles.y, damage_angles.y ) / 90.0f;

		if ( pitch_delta > DAMAGE_MAX_PITCH_SCALE )
			pitch_delta = DAMAGE_MAX_PITCH_SCALE;
		else if ( pitch_delta < -DAMAGE_MAX_PITCH_SCALE )
			pitch_delta = -DAMAGE_MAX_PITCH_SCALE;

		if ( yaw_delta > DAMAGE_MAX_YAW_SCALE )
			yaw_delta = DAMAGE_MAX_YAW_SCALE;
		else if ( yaw_delta < -DAMAGE_MAX_YAW_SCALE )
			yaw_delta = -DAMAGE_MAX_YAW_SCALE;

		damage_angles[PITCH] = pitch_delta;
		damage_angles[ROLL] = yaw_delta;
		damage_count = damage_blood * 2.0f;
	}

	if ( damage_count ) {
		// decay damage_count over time
		damage_count *= 0.90f;
		if ( damage_count < 0.1f )
			damage_count = 0;
	}

	// total points of damage shot at the player this frame
	if ( !damage_blood ) {
		// didn't take any damage
		return;
	}

	count = damage_blood;
	realcount = count;
	if ( count < 10 ) {
		// always make a visible effect
		count = 10;
	}

	// the total alpha of the blend is always proportional to count
	if ( damage_alpha < 0 ) {
		damage_alpha = 0;
	}

	damage_alpha += count * 0.001;
	if ( damage_alpha < 0.2 ) {
		damage_alpha = 0.2;
	}
	if ( damage_alpha > 0.6 ) {
		// don't go too saturated
		damage_alpha = 0.6;
	}

	// the color of the blend will vary based on how much was absorbed
	// by different armors
	damage_blend = vec_zero;
	if ( damage_blood ) {
		damage_blend += ( damage_blood / realcount ) * bcolor;
	}

	//
	// clear totals
	//
	damage_blood = 0;
}

void Player::SetGrabbed( int new_grabbed ) {
	grabbed = (qboolean)new_grabbed;
}

void Player::GetPlayerView( Vector *pos, Vector *angle ) {
	if ( pos ) {
		*pos = origin;
		pos->z += viewheight;
	}

	if ( angle ) {
		*angle = Vector( client->ps.viewangles );
	}
}

void Player::SetPlayerView( Camera *camera, Vector position, float cameraoffset, Vector ang, Vector vel, float camerablend[4], float camerafov ) {
	client->ps.viewangles[0] = ang[0];
	client->ps.viewangles[1] = ang[1];
	client->ps.viewangles[2] = ang[2];

	client->ps.viewheight = cameraoffset;

	client->ps.origin[0] = position[0];
	client->ps.origin[1] = position[1];
	client->ps.origin[2] = position[2];

	client->ps.velocity[0] = vel[0];
	client->ps.velocity[1] = vel[1];
	client->ps.velocity[2] = vel[2];

	/*
	client->ps.blend[ 0 ] = camerablend[ 0 ];
	client->ps.blend[ 1 ] = camerablend[ 1 ];
	client->ps.blend[ 2 ] = camerablend[ 2 ];
	client->ps.blend[ 3 ] = camerablend[ 3 ];
   */

	client->ps.fov = camerafov;

	if ( camera ) {
		client->ps.camera_angles[0] = camera->angles[0];
		client->ps.camera_angles[1] = camera->angles[1];
		client->ps.camera_angles[2] = camera->angles[2];

		client->ps.camera_origin[0] = camera->origin[0];
		client->ps.camera_origin[1] = camera->origin[1];
		client->ps.camera_origin[2] = camera->origin[2];
		client->ps.pm_flags |= PMF_CAMERA_VIEW;

		//
		// clear out the flags, but preserve the CF_CAMERA_CUT_BIT
		//
		client->ps.camera_flags = client->ps.camera_flags & CF_CAMERA_CUT_BIT;
	} else {
		client->ps.pm_flags &= ~PMF_CAMERA_VIEW;
		//
		// make sure the third person camera is setup correctly.
		//

		if ( getMoveType() != MOVETYPE_NOCLIP ) {
			qboolean do_cut;
			int      camera_type;

			camera_type = currentState_Torso->getCameraType();
			if ( ( camera_type == CAMERA_BEHIND ) && ( waterlevel > 2 ) ) {
				camera_type = CAMERA_SWIM_BEHIND;
			}
			if ( ( last_camera_type != camera_type ) || ( currentState_Torso != camera_torso_state ) ) {
				camera_torso_state = currentState_Torso;
				//
				// clear out the flags, but preserve the CF_CAMERA_CUT_BIT
				//
				client->ps.camera_flags = client->ps.camera_flags & CF_CAMERA_CUT_BIT;
				do_cut = qtrue;
				switch ( camera_type ) {
				case CAMERA_TOPDOWN:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_offset[YAW] = 0;
					client->ps.camera_offset[PITCH] = -75;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					do_cut = qfalse;
					break;
				case CAMERA_FRONT:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					client->ps.camera_offset[YAW] = 180;
					client->ps.camera_offset[PITCH] = 0;
					break;
				case CAMERA_SIDE:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					// randomly invert the YAW
					if ( G_Random( 1 ) > 0.5f ) {
						client->ps.camera_offset[YAW] = -90;
					} else {
						client->ps.camera_offset[YAW] = 90;
					}
					client->ps.camera_offset[PITCH] = 0;
					break;
				case CAMERA_FRONTLEFT:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					client->ps.camera_offset[YAW] = 120;
					client->ps.camera_offset[PITCH] = 0;
					do_cut = qfalse;
					break;
				case CAMERA_FRONTRIGHT:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					client->ps.camera_offset[YAW] = 210;
					client->ps.camera_offset[PITCH] = 0;
					do_cut = qfalse;
					break;
				case CAMERA_SIDE_LEFT:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					client->ps.camera_offset[YAW] = 90;
					client->ps.camera_offset[PITCH] = 0;
					break;
				case CAMERA_SIDE_RIGHT:
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					client->ps.camera_offset[YAW] = -90;
					client->ps.camera_offset[PITCH] = 0;
					break;
				case CAMERA_BEHIND_FIXED:
					do_cut = qfalse;
					client->ps.camera_offset[YAW] = 0;
					client->ps.camera_offset[PITCH] = 0;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_ALLOWOFFSET;
					break;
				case CAMERA_BEHIND_NOPITCH:
					do_cut = qfalse;
					client->ps.camera_flags |= CF_CAMERA_ANGLES_IGNORE_PITCH;
					client->ps.camera_offset[YAW] = 0;
					client->ps.camera_offset[PITCH] = 0;
					break;
				case CAMERA_BEHIND:
					do_cut = qfalse;
					client->ps.camera_offset[YAW] = 0;
					client->ps.camera_offset[PITCH] = 0;
					break;
				case CAMERA_SWIM_BEHIND:
					do_cut = qfalse;
					client->ps.camera_offset[YAW] = 0;
					client->ps.camera_offset[PITCH] = 0;
					client->ps.camera_flags |= CF_CAMERA_SWIM_BEHIND;
					break;
				case CAMERA_BULLETCAM: {
					qshared_t  *cam;
					byte        mode;
					vec3_t      offset;
					vec3_t      rotated;
					vec3_t      axis[3];

					cam = gi.GetSharedHandle();
					Vector forward;
					mode = currentState_Torso->bulletcamFlags >> BULLETCAM_MODE_SHIFT;
					Vector delta;
					client->ps.camera_flags |= CF_CAMERA_BULLETCAM;
					bulletcam_target = centroid;
					bulletcam_dest = cam->cameraOrigin;
					bulletcam_origin = cam->cameraOrigin;
					AngleVectors( cam->cameraAngles, forward, NULL, NULL );
					delta = centroid - bulletcam_origin;
					forward = forward * delta.length();
					bulletcam_lookat = bulletcam_origin + forward;

					Vector v1;
					Vector v2;
					offset[0] = currentState_Torso->bulletcam.points[3];
					offset[1] = currentState_Torso->bulletcam.points[4];
					offset[2] = currentState_Torso->bulletcam.points[5];
					AnglesToAxis( angles, axis );
					MatrixTransformVector( offset, axis, rotated );
					bulletcam_target = AddVectors( centroid, rotated );

					if ( mode == BULLETCAM_MODE_RADIAL ) {
						offset[0] = currentState_Torso->bulletcam.points[0];
						offset[1] = currentState_Torso->bulletcam.points[1];
						offset[2] = currentState_Torso->bulletcam.points[2];
						AnglesToAxis( angles, axis );
						MatrixTransformVector( offset, axis, rotated );
						v1 = bulletcam_origin - bulletcam_lookat;
						v1.normalize();
						v2 = rotated;
						v2.normalize();
						CrossProduct( v2, v1, bulletcam_axis );
						bulletcam_axis.normalize();
						if ( currentState_Torso->bulletcamFlags & BULLETCAM_LINEAR ) {
							float d;

							d = v2 * bulletcam_axis;
							currentState_Torso->bulletcamAngularSpeed = acos( d ) * 180.0 / ( currentState_Torso->bulletcamTime * 20.0f * 3.1415927 );
							v1 = bulletcam_origin - bulletcam_lookat;
							currentState_Torso->bulletcamSpeed = ( ( (Vector *)&currentState_Torso->bulletcam.points[0] )->length() - v1.length() ) / ( currentState_Torso->bulletcamTime * 20.0f );
						}
					} else if ( mode == BULLETCAM_MODE_LINEAR ) {
						offset[0] = currentState_Torso->bulletcam.points[0];
						offset[1] = currentState_Torso->bulletcam.points[1];
						offset[2] = currentState_Torso->bulletcam.points[2];
						AnglesToAxis( angles, axis );
						MatrixTransformVector( offset, axis, rotated );
						v1 = AddVectors( centroid, rotated );
						v2 = v1 - bulletcam_origin;
						currentState_Torso->bulletcamSpeed = v2.length() / ( currentState_Torso->bulletcamTime * 20.0f );
					} else if ( mode == BULLETCAM_MODE_ANIMATE ) {
						Event *ev;
						Vector org;

						if ( !bulletcam_ent ) {
							bulletcam_ent = new Animate;
							bulletcam_ent->setModel( "fx_bulletcam.tik" );
						}
						ev = new Event( EV_Anim );
						ev->AddString( currentState_Torso->bulletcamAnim );
						bulletcam_ent->ProcessEvent( ev );
						if ( bulletcam_ent->edict->s.parent == ENTITYNUM_NONE && !bulletcam_ent->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "origin" ), qtrue, vec_zero ) ) {
							GetTag( gi.Tag_NumForName( edict->s.modelindex, "origin" ), &org, NULL, NULL, NULL );
							bulletcam_ent->setOrigin( org );
						}
						bulletcam_ent->GetTag( gi.Tag_NumForName( bulletcam_ent->edict->s.modelindex, "tag_target" ), &bulletcam_target, NULL, NULL, NULL );
						bulletcam_ent->GetTag( gi.Tag_NumForName( bulletcam_ent->edict->s.modelindex, "tag_camera" ), &bulletcam_dest, NULL, NULL, NULL );
					}
				}
					do_cut = qfalse;
					break;
				default:
					do_cut = qfalse;
					client->ps.camera_offset[YAW] = 0;
					client->ps.camera_offset[PITCH] = 0;
					break;
				}
				if ( ( camera_type != CAMERA_BULLETCAM ) && bulletcam_ent ) {
					bulletcam_ent->ProcessEvent( EV_Detach );
					bulletcam_ent->ProcessEvent( EV_Remove );
					bulletcam_ent = NULL;
				}
				last_camera_type = camera_type;
				if ( do_cut )
					CameraCut();
			}

			if ( camera_type == CAMERA_BULLETCAM ) {
				byte    mode = currentState_Torso->bulletcamFlags >> BULLETCAM_MODE_SHIFT;
				Vector  dir;
				vec3_t  rotated;
				Vector  tmpa;
				Vector  tmpb;
				Vector  tmpc;
				vec3_t  offset;
				vec3_t  axis[3];
				trace_t trace;
				float   len;
				float   len2;
				float   angle;
				double  speed;
				float   scale;

				offset[0] = currentState_Torso->bulletcam.points[0];
				offset[1] = currentState_Torso->bulletcam.points[1];
				offset[2] = currentState_Torso->bulletcam.points[2];
				if ( currentState_Torso->bulletcamViewTarget ) {
					AnglesToAxis( v_angle, axis );
				} else {
					AnglesToAxis( angles, axis );
				}
				MatrixTransformVector( offset, axis, rotated );
				dir = rotated;
				if ( mode != BULLETCAM_MODE_ANIMATE ) {
					bulletcam_dest = Vector( rotated ) + centroid;
					offset[0] = currentState_Torso->bulletcam.points[3];
					offset[1] = currentState_Torso->bulletcam.points[4];
					offset[2] = currentState_Torso->bulletcam.points[5];
					if ( currentState_Torso->bulletcamViewTarget ) {
						AnglesToAxis( v_angle, axis );
					} else {
						AnglesToAxis( angles, axis );
					}
					MatrixTransformVector( offset, axis, rotated );
					bulletcam_target = centroid + rotated;
				}

				if ( mode == BULLETCAM_MODE_RADIAL ) {
					tmpc = dir;
					dir = bulletcam_origin - bulletcam_target;
					len = dir.length();
					len2 = ( (Vector *)&currentState_Torso->bulletcam.points[0] )->length();
					tmpb = dir;
					tmpb.normalize();
					tmpc.normalize();
					dir = tmpc;
					angle = tmpc.x * tmpb.x + tmpc.y * tmpb.y + tmpc.z * tmpb.z;
					angle = acos( angle );
					angle = angle * 180.0 / 3.1415927f;
					if ( currentState_Torso->bulletcamFlags & BULLETCAM_LINEAR ) {
						angle -= fabs( currentState_Torso->bulletcamAngularSpeed );
					} else {
						angle = ( 1.0f - currentState_Torso->bulletcamTime ) * angle;
					}
					if ( angle >= 1.0f ) {
						RotatePointAroundVector( tmpc, bulletcam_axis, dir, angle );
						if ( currentState_Torso->bulletcamFlags & BULLETCAM_LINEAR ) {
							len = currentState_Torso->bulletcamSpeed + len;
						} else {
							len = ( len2 - len ) * currentState_Torso->bulletcamTime + len;
						}
						tmpc = tmpc * len;
						bulletcam_origin = tmpc + bulletcam_target;
					}
				} else {
					dir = bulletcam_dest - bulletcam_origin;
					if ( currentState_Torso->bulletcamFlags & BULLETCAM_LINEAR ) {
						dir.normalize();
						speed = fabs( currentState_Torso->bulletcamSpeed );
						dir = dir * speed;
					} else {
						dir = dir * currentState_Torso->bulletcamTime;
					}
					bulletcam_origin = dir + bulletcam_origin;
				}
				if ( mode == BULLETCAM_MODE_ANIMATE ) {
					if ( !bulletcam_ent ) {
						Event *ev;

						bulletcam_ent = new Animate;
						bulletcam_ent->setModel( "fx_bulletcam.tik" );
						ev = new Event( EV_Anim );
						ev->AddString( currentState_Torso->bulletcamAnim );
						bulletcam_ent->ProcessEvent( ev );
					}
					if ( bulletcam_ent->edict->s.parent == ENTITYNUM_NONE && !bulletcam_ent->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "origin" ), qtrue, vec_zero ) ) {
						GetTag( gi.Tag_NumForName( edict->s.modelindex, "origin" ), &tmpb, NULL, NULL, NULL );
						bulletcam_ent->setOrigin( tmpb );
					}
					bulletcam_ent->GetTag( gi.Tag_NumForName( bulletcam_ent->edict->s.modelindex, "tag_target" ), &bulletcam_target, NULL, NULL, NULL );
					bulletcam_ent->GetTag( gi.Tag_NumForName( bulletcam_ent->edict->s.modelindex, "tag_camera" ), &bulletcam_dest, NULL, NULL, NULL );
				}

				dir = bulletcam_target - bulletcam_lookat;
				if ( currentState_Torso->bulletcamFlags & BULLETCAM_LINEAR ) {
					if ( currentState_Torso->bulletcamTime > 1.0f ) {
						scale = 1.0f / currentState_Torso->bulletcamTime;
						dir = dir * scale;
					} else {
						dir = dir * currentState_Torso->bulletcamTime;
					}
				} else {
					dir = dir * currentState_Torso->bulletcamTime;
				}
				if ( dir.length() > 3.0f ) {
					bulletcam_lookat = dir + bulletcam_lookat;
				}

				tmpa = Vector( -5, -5, -5 );
				tmpc = Vector( 5, 5, 5 );
				trace = G_Trace( bulletcam_lookat, tmpa, tmpc, bulletcam_origin, this, CONTENTS_SOLID | CONTENTS_LAVA | CONTENTS_CAMERACLIP | CONTENTS_BODY, qfalse, "bulletcamtrace1" );
				bulletcam_origin[0] = trace.endpos[0];
				bulletcam_origin[1] = trace.endpos[1];
				bulletcam_origin[2] = trace.endpos[2];
				dir = bulletcam_lookat - bulletcam_origin;
				dir.normalize();
				vectoangles( dir, client->ps.camera_angles );
				client->ps.camera_origin[0] = bulletcam_origin[0];
				client->ps.camera_origin[1] = bulletcam_origin[1];
				client->ps.camera_origin[2] = bulletcam_origin[2];
			}
		}

		//
		// these are explicitly not cleared so that when the client lerps it still has the last
		// camera position for reference. Additionally this causes no extra hits to the network
		// traffic.
		//
		//VectorClear( client->ps.camera_angles );
		//VectorClear( client->ps.camera_origin );
	}

#define EARTHQUAKE_SCREENSHAKE_PITCH 2
#define EARTHQUAKE_SCREENSHAKE_YAW 2
#define EARTHQUAKE_SCREENSHAKE_ROLL 3

	if ( level.earthquake > level.time ) {
		client->ps.damage_angles[PITCH] = G_CRandom() * level.earthquake_magnitude * EARTHQUAKE_SCREENSHAKE_PITCH;
		client->ps.damage_angles[YAW] = G_CRandom() * level.earthquake_magnitude * EARTHQUAKE_SCREENSHAKE_YAW;
		client->ps.damage_angles[ROLL] = G_CRandom() * level.earthquake_magnitude * EARTHQUAKE_SCREENSHAKE_ROLL;
	} else if ( damage_count ) {
		client->ps.damage_angles[PITCH] = damage_angles[PITCH] * damage_count;
		client->ps.damage_angles[ROLL] = damage_angles[ROLL] * damage_count;
	} else {
		VectorClear( client->ps.damage_angles );
	}
}

void Player::SetupView( void ) {
	// if we currently are not in a camera or the camera we are looking through is automatic, evaluate our camera choices

	if ( actor_to_watch || actor_camera ) {
		Vector   dir;
		Vector   watch_angles;
		float    dist = 0;
		Vector   focal_point;
		Vector   left;
		trace_t  trace;
		qboolean delete_actor_camera = qfalse;
		Vector   camera_mins;
		Vector   camera_maxs;

		if ( actor_to_watch ) {
			dir = actor_to_watch->origin - origin;
			dist = dir.length();
		}

		// See if we still want to watch this actor

		if ( !actor_to_watch || dist > 150 || actor_to_watch->deadflag ) {
			delete_actor_camera = qtrue;
		} else {
			// Create the camera if we don't have one yet

			if ( !actor_camera ) {
				actor_camera = new Camera();

				if ( G_Random() < .5 ) {
					actor_camera_right = qtrue;
					starting_actor_camera_right = qtrue;
				} else {
					actor_camera_right = qfalse;
					starting_actor_camera_right = qfalse;
				}
			}

			// Setup the new position of the actor camera

			// Go a little above the view height

			actor_camera->origin = origin;
			actor_camera->origin[2] += DEFAULT_VIEWHEIGHT + 10;

			// Find the focal point ( either the actor's watch offset or top of the bounding box)

			if ( actor_to_watch->watch_offset != vec_zero ) {
				MatrixTransformVector( actor_to_watch->watch_offset, actor_to_watch->orientation, focal_point );
				focal_point += actor_to_watch->origin;
			} else {
				focal_point = actor_to_watch->origin;
				focal_point[2] = actor_to_watch->maxs[2];
			}

			// Shift the camera back just a little

			dir = focal_point - actor_camera->origin;
			dir.normalize();
			actor_camera->origin -= dir * 15;

			// Shift the camera a little to the left or right

			watch_angles = dir.toAngles();
			watch_angles.AngleVectors( NULL, &left );

			if ( actor_camera_right )
				actor_camera->origin -= left * 15;
			else
				actor_camera->origin += left * 15;

			// Make sure this camera position is ok

			camera_mins = "-5 -5 -5";
			camera_maxs = "5 5 5";

			trace = G_Trace( actor_camera->origin, camera_mins, camera_maxs, actor_camera->origin, actor_camera, MASK_DEADSOLID, qfalse, "SetupView" );

			if ( trace.startsolid ) {
				// Try other side

				if ( actor_camera_right == starting_actor_camera_right ) {
					if ( actor_camera_right )
						actor_camera->origin += left * 30;
					else
						actor_camera->origin -= left * 30;

					actor_camera_right = (qboolean)!actor_camera_right;

					trace = G_Trace( actor_camera->origin, camera_mins, camera_maxs, actor_camera->origin, actor_camera, MASK_DEADSOLID, qfalse, "SetupView2" );

					if ( trace.startsolid ) {
						// Both spots have failed stop doing actor camera
						delete_actor_camera = qtrue;
					}
				} else {
					// Both spots have failed stop doing actor camera
					delete_actor_camera = qtrue;
				}
			}

			if ( !delete_actor_camera ) {
				// Set the camera's position

				actor_camera->setOrigin( actor_camera->origin );

				// Set the camera's angles

				dir = focal_point - actor_camera->origin;
				watch_angles = dir.toAngles();
				actor_camera->setAngles( watch_angles );

				// Set this as our camera

				SetCamera( actor_camera, .5 );
			}
		}

		if ( delete_actor_camera ) {
			// Get rid of this camera

			actor_to_watch = NULL;

			if ( actor_camera ) {
				delete actor_camera;
				actor_camera = NULL;
				SetCamera( NULL, .5 );
			}
		}
	} else if ( ( level.automatic_cameras.NumObjects() > 0 ) && ( !camera || camera->IsAutomatic() ) ) {
		int     i;
		float   score, bestScore;
		Camera *cam, *bestCamera;

		bestScore = 999;
		bestCamera = NULL;
		for ( i = 1; i <= level.automatic_cameras.NumObjects(); i++ ) {
			cam = level.automatic_cameras.ObjectAt( i );
			score = cam->CalculateScore( this, currentState_Torso->getName() );
			// if this is our current camera, scale down the score a bit to favor it.
			if ( cam == camera ) {
				score *= 0.9f;
			}

			if ( score < bestScore ) {
				bestScore = score;
				bestCamera = cam;
			}
		}
		if ( bestScore <= 1.0f ) {
			// we have a camera to switch to
			if ( bestCamera != camera ) {
				float time;

				if ( camera ) {
					camera->AutomaticStop( this );
				}
				time = bestCamera->AutomaticStart( this );
				SetCamera( bestCamera, time );
			}
		} else {
			// we don't have a camera to switch to
			if ( camera ) {
				float time;

				time = camera->AutomaticStop( this );
				SetCamera( NULL, time );
			}
		}
	}
	// If there is no camera, use the player's view
	if ( !camera ) {
		SetPlayerView( NULL, origin, viewheight, v_angle, velocity, blend, fov );
	} else {
		SetPlayerView( camera, origin, viewheight, v_angle, velocity, blend, camera->Fov() );
	}
}

/*
==================
SwingAngles
==================
*/
void Player::SwingAngles( float destination, float swingTolerance, float clampTolerance, float speed, float *angle, qboolean *swinging ) {
	float swing;
	float move;
	float scale;

	if ( !*swinging ) {
		// see if a swing should be started
		swing = AngleSubtract( *angle, destination );
		if ( swing > swingTolerance || swing < -swingTolerance ) {
			*swinging = qtrue;
			// we intentionally return so that we can start the animation before turning
			return;
		}
	}

	if ( !*swinging ) {
		return;
	}

	// modify the speed depending on the delta
	// so it doesn't seem so linear
	swing = AngleSubtract( destination, *angle );
	scale = fabs( swing );

	if ( scale < swingTolerance * 0.5 ) {
		scale = 0.5;
	} else if ( scale < swingTolerance ) {
		scale = 1.0;
	} else {
		scale = 2.0;
	}

	// swing towards the destination angle
	if ( swing >= 0 ) {
		move = level.frametime * scale * speed;
		if ( move >= swing ) {
			move = swing;
			*swinging = qfalse;
		}

		*angle = AngleMod( *angle + move );
	} else if ( swing < 0 ) {
		move = level.frametime * scale * -speed;
		if ( move <= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	}

	// clamp to no more than tolerance
	swing = AngleSubtract( destination, *angle );
	if ( swing > clampTolerance ) {
		*angle = AngleMod( destination - ( clampTolerance - 1 ) );
	} else if ( swing < -clampTolerance ) {
		*angle = AngleMod( destination + ( clampTolerance - 1 ) );
	}
}

void Player::SetHeadTarget( Event *ev ) {
	str ht = ev->GetString( 1 );

	head_target = G_FindTarget( 0, ht );
}

qboolean Player::GetTagPositionAndOrientation( int tagnum, orientation_t *new_or ) {
	int           i;
	orientation_t tag_or;
	vec3_t        axis[3];

	tag_or = gi.Tag_OrientationEx( edict->s.modelindex,
		CurrentAnim( legs ),
		CurrentFrame( legs ),
		tagnum & TAG_MASK,
		edict->s.scale,
		edict->s.bonemod,
		0,
		0,
		1.0f,
		( edict->s.anim & ANIM_BLEND ) != 0,
		( edict->s.torso_anim & ANIM_BLEND ) != 0,
		CurrentAnim( torso ),
		CurrentFrame( torso ),
		0,
		0,
		1.0f );

	AnglesToAxis( angles, axis );
	VectorCopy( origin, new_or->origin );

	for ( i = 0; i < 3; i++ )
		VectorMA( new_or->origin, tag_or.origin[i], axis[i], new_or->origin );

	MatrixMultiply( tag_or.axis, axis, new_or->axis );
	return qtrue;
}

qboolean Player::GetTagPositionAndOrientation( str tagname, orientation_t *new_or ) {
	int tagnum;

	tagnum = gi.Tag_NumForName( edict->s.modelindex, tagname );

	if ( tagnum < 0 ) {
		warning( "Player::GetTagPositionAndOrientation", "Could not find tag \"%s\"", tagname.c_str() );
		return qfalse;
	}

	return GetTagPositionAndOrientation( tagnum, new_or );
}

Vector Player::GetAngleToTarget( Entity *ent, str tag, float yawclamp, float pitchclamp, Vector baseangles ) {
	assert( ent );

	if ( ent ) {
		Vector        delta, angs;
		orientation_t tag_or;

		int tagnum = gi.Tag_NumForName( edict->s.modelindex, tag.c_str() );

		if ( tagnum < 0 )
			return Vector( 0, 0, 0 );

		GetTagPositionAndOrientation( tagnum, &tag_or );

		delta = ent->centroid - tag_or.origin;
		delta.normalize();

		angs = delta.toAngles();

		AnglesSubtract( angs, baseangles, angs );

		angs[PITCH] = AngleNormalize180( angs[PITCH] );
		angs[YAW] = AngleNormalize180( angs[YAW] );

		if ( angs[PITCH] > pitchclamp )
			angs[PITCH] = pitchclamp;
		else if ( angs[PITCH] < -pitchclamp )
			angs[PITCH] = -pitchclamp;

		if ( angs[YAW] > yawclamp )
			angs[YAW] = yawclamp;
		else if ( angs[YAW] < -yawclamp )
			angs[YAW] = -yawclamp;

		return angs;
	} else {
		return Vector( 0, 0, 0 );
	}
}

void Player::DebugWeaponTags( int controller_tag, Weapon *weapon, str weapon_tagname ) {
	int           i;
	orientation_t bone_or, tag_weapon_or, barrel_or, final_barrel_or;

	GetTagPositionAndOrientation( edict->s.bonemod[controller_tag].tag, &bone_or );
	//G_DrawCoordSystem( Vector( bone_or.origin ), Vector( bone_or.axis[0] ), Vector( bone_or.axis[1] ), Vector( bone_or.axis[2] ), 20 );

	GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, weapon_tagname ), &tag_weapon_or );
	//G_DrawCoordSystem( Vector( tag_weapon_or.origin ), Vector( tag_weapon_or.axis[0] ), Vector( tag_weapon_or.axis[1] ), Vector( tag_weapon_or.axis[2] ), 40 );

	weapon->GetRawTag( "tag_barrel", &barrel_or );
	VectorCopy( tag_weapon_or.origin, final_barrel_or.origin );

	for ( i = 0; i < 3; i++ )
		VectorMA( final_barrel_or.origin, barrel_or.origin[i], tag_weapon_or.axis[i], final_barrel_or.origin );

	MatrixMultiply( barrel_or.axis, tag_weapon_or.axis, final_barrel_or.axis );
	//G_DrawCoordSystem( Vector( final_barrel_or.origin ), Vector( final_barrel_or.axis[0] ), Vector( final_barrel_or.axis[1] ), Vector( final_barrel_or.axis[2] ), 80 );

	if ( g_crosshair->integer ) {
		trace_t trace;
		Vector  start, end, ang, dir, delta;
		vec3_t  mat[3];

		AnglesToAxis( v_angle, mat );

		dir = mat[0];
		start = final_barrel_or.origin;
		end = start + ( dir * MAX_MAP_BOUNDS );

		G_DrawCoordSystem( start, Vector( mat[0] ), Vector( mat[1] ), Vector( mat[2] ), 80 );

		trace = G_Trace( start, vec_zero, vec_zero, end, this, MASK_PROJECTILE | MASK_WATER, qfalse, "Crosshair" );
		crosshair->setOrigin( trace.endpos );

		delta = trace.endpos - start;
		float length = delta.length();
		float scale = g_crosshair_maxscale->value * length / MAX_MAP_BOUNDS;

		if ( scale < 1 )
			scale = 1;

		crosshair->setScale( scale );

		if ( trace.ent ) {
			vectoangles( trace.plane.normal, ang );
		} else {
			vectoangles( dir, ang );
		}

		crosshair->setAngles( ang );
	}
}

Vector Player::CalcArmTracking( int controller_tag, str weapon_tagname, Vector baseAngles, Entity *target, Weapon *weapon ) {
	Vector        forward, delta, angs;
	orientation_t bone_or, tag_weapon_or, barrel_or, final_barrel_or;
	int           i;

	assert( target );

	if ( !target ) {
		warning( "Player::CalcArmTracking", "NULL target for Arm Tracking." );
		return Vector( 0, 0, 0 );
	}

	GetTagPositionAndOrientation( edict->s.bonemod[controller_tag].tag, &bone_or );

	if ( g_showautoaim->integer )
		G_DebugLine( bone_or.origin, bone_or.origin + Vector( bone_or.axis[0] ) * 200, 1, 1, 1, 1 );

	GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, weapon_tagname ), &tag_weapon_or );

	if ( g_showautoaim->integer )
		G_DebugLine( tag_weapon_or.origin, tag_weapon_or.origin + Vector( tag_weapon_or.axis[0] ) * 50, 1, 0, 0, 1 );

	if ( !weapon->GetRawTag( "tag_barrel", &barrel_or ) ) {
		warning( "Player::CalcArmTracking", "Could not find tag_barrel." );
		return Vector( 0, 0, 0 );
	}

	VectorCopy( tag_weapon_or.origin, final_barrel_or.origin );

	for ( i = 0; i < 3; i++ )
		VectorMA( final_barrel_or.origin, barrel_or.origin[i], tag_weapon_or.axis[i], final_barrel_or.origin );

	MatrixMultiply( barrel_or.axis, tag_weapon_or.axis, final_barrel_or.axis );

	delta = target->centroid - final_barrel_or.origin;
	delta.normalize();

	angs = delta.toAngles();
	AnglesSubtract( angs, torsoAngles, angs );

	if ( g_showautoaim->integer )
		G_DebugLine( final_barrel_or.origin, final_barrel_or.origin + Vector( final_barrel_or.axis[0] ) * 50, 0, 0, 1, 1 );
	if ( g_showautoaim->integer )
		G_DebugLine( final_barrel_or.origin, target->centroid, 0, 1, 0, 1 );

	return angs;
}

void Player::PrevTarget( Event *ev ) {
	Vector    forward;
	Sentient *list;

	Vector( 0, v_angle[YAW], 0 ).AngleVectors( &forward );

	if ( right_arm_target ) {
		right_arm_target->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN );
		right_arm_target->target_value = -1.0f;
	}

	list = BuildTargetList( centroid, forward, 90, 2048, qtrue );

	if ( right_arm_target && ( right_arm_target->target_value > -1.0f ) ) {
		right_arm_target = right_arm_target->next_target;
	}

	if ( !right_arm_target || ( right_arm_target->target_value < 0.0f ) ) {
		right_arm_target = list;
	}

	if ( right_arm_target ) {
		Weapon *weapon;

		weapon = GetActiveWeapon( WEAPON_RIGHT );
		if ( weapon && WithinDistance( right_arm_target, weapon->GetMaxRange() ) ) {
			right_arm_target->edict->s.renderfx2 |= RF2_TARGETED;
		} else {
			right_arm_target->edict->s.renderfx2 |= RF2_OUTOFRANGE;
		}
	}
}

void Player::NextTarget( Event *ev ) {
	Vector    forward;
	Sentient *list;

	Vector( 0, v_angle[YAW], 0 ).AngleVectors( &forward );

	if ( right_arm_target ) {
		right_arm_target->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN );
		right_arm_target->target_value = -1.0f;
	}

	list = BuildTargetList( centroid, forward, 90, 2048, qfalse );

	if ( right_arm_target && ( right_arm_target->target_value > -1.0f ) ) {
		right_arm_target = right_arm_target->next_target;
	}

	if ( !right_arm_target || ( right_arm_target->target_value < 0.0f ) ) {
		right_arm_target = list;
	}

	if ( right_arm_target ) {
		Weapon *weapon;

		weapon = GetActiveWeapon( WEAPON_RIGHT );
		if ( weapon && WithinDistance( right_arm_target, weapon->GetMaxRange() ) ) {
			right_arm_target->edict->s.renderfx2 |= RF2_TARGETED;
		} else {
			right_arm_target->edict->s.renderfx2 |= RF2_OUTOFRANGE;
		}
	}
}

void Player::AcquireTarget( void ) {
	Vector forward;
	float  dist;
	float  dot;

	v_angle.AngleVectors( &forward );

	if ( right_arm_target ) {
		right_arm_target->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN );
		right_arm_target = NULL;
	}

	if ( !right_arm_target ) {
		right_arm_target = BuildTargetList( centroid, forward, 90, 2048, qfalse );
	} else {
		Vector delta = right_arm_target->centroid - centroid;

		dist = delta.length();
		if ( dist > 2048 ) {
			right_arm_target = BuildTargetList( centroid, forward, 90, 2048, qfalse );
		} else {
			delta *= 1.0f / dist;
			dot = DotProduct( delta, forward );
			if ( dot < 0 ) {
				right_arm_target = BuildTargetList( centroid, forward, 90, 2048, qfalse );
			}
		}
	}
}

void Player::RemoveTarget( Entity *ent_to_remove ) {
	if ( right_arm_target == ent_to_remove ) {
		right_arm_target->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN );
		right_arm_target = NULL;
	}
}

void Player::AutoAim( void ) {
	Weapon *weapon;
	Vector  newAimAngles;

	// Check for auto targeting on right side
	weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon && weapon->GetTorsoAim() && ( ( weapon->firetype[FIRE_PRIMARY] == FT_PROJECTILE ) || ( weapon->firetype[FIRE_ALTERNATE] == FT_PROJECTILE ) ) ) {
		// Check for targets in the FOV
		AcquireTarget();
	}

	if ( weapon && weapon->autoaim && right_arm_target ) {
		newAimAngles = CalcArmTracking( R_ARM_TAG, "tag_weapon", torsoAngles, right_arm_target, weapon );

		// Clamp newAimAngles
		if ( newAimAngles[YAW] > 30 )
			newAimAngles[YAW] = 30;
		if ( newAimAngles[YAW] < -30 )
			newAimAngles[YAW] = -30;
		if ( newAimAngles[PITCH] > 30 )
			newAimAngles[PITCH] = 30;
		if ( newAimAngles[PITCH] < -30 )
			newAimAngles[PITCH] = -30;

		rightArmAimAngles[PITCH] = LerpAngle( rightArmAimAngles[PITCH], newAimAngles[PITCH], 0.5f );
		rightArmAimAngles[YAW] = LerpAngle( rightArmAimAngles[YAW], newAimAngles[YAW], 0.5f );
	} else {
		rightArmAimAngles[PITCH] = LerpAngle( rightArmAimAngles[PITCH], 0, 0.5f );
		rightArmAimAngles[YAW] = LerpAngle( rightArmAimAngles[YAW], 0, 0.5f );
	}

	SetControllerAngles( R_ARM_TAG, rightArmAimAngles );
}

/*
===============
PlayerAngles
===============
*/
void Player::PlayerAngles( void ) {
	float  deltayaw;
	float  speed;
	float  yawAngle;
	float  speedscale;
	vec3_t temp;
	Vector dir;
	Vector newAimAngles;
	int    aimpitch;
	int    aimyaw;

	// Adjust the angles of the player for attacking an enemy
	// AdjustAnglesForAttack();

	if ( gi.Anim_Flags( edict->s.modelindex, CurrentAnim( legs ) ) & MDL_ANIM_DEFAULT_ANGLES ) {
		SetControllerAngles( HEAD_TAG, vec_zero );
		SetControllerAngles( TORSO_TAG, vec_zero );
		setAngles( Vector( 0, v_angle.y, 0 ) );
		AutoAim();
		return;
	}

	// set the head and torso directly
	headAngles.setXYZ( v_angle.x, AngleMod( v_angle.y ), v_angle.z );
	torsoAngles.setXYZ( v_angle.x, AngleMod( v_angle.y ), v_angle.z );

	dir = Vector( velocity.x, velocity.y, 0 );
	speed = VectorNormalize( dir );

	if ( ( speed > 32 ) && groundentity && ( last_ucmd.forwardmove || last_ucmd.rightmove ) ) {
		speedscale = 3;
		yawing = qtrue; // always center
		deltayaw = AngleSubtract( dir.toYaw(), headAngles[YAW] );
	} else {
		speedscale = 1;
		deltayaw = 0;
	}

	// --------- yaw -------------
	// Clamp to g_legclampangle
	if ( last_ucmd.forwardmove < 0 ) {
		if ( fabs( deltayaw ) > 90 )
			deltayaw = AngleSubtract( deltayaw, 180 );
	}

	if ( deltayaw > g_legclampangle->value )
		deltayaw = g_legclampangle->value;
	else if ( deltayaw < -g_legclampangle->value )
		deltayaw = -g_legclampangle->value;

	yawAngle = headAngles[YAW] + deltayaw;

	yawing_left = qfalse;
	yawing_right = qfalse;

	if ( client->ps.walking && client->ps.groundPlane && ( movecontrol == MOVECONTROL_LEGS ) &&
		!last_ucmd.forwardmove && !last_ucmd.rightmove && ( client->ps.groundTrace.plane.normal[2] < 0.7 ) ) {
		float groundyaw;
		float yawdelta;

		groundyaw = (int)vectoyaw( client->ps.groundTrace.plane.normal );
		yawdelta = anglemod( v_angle.y - groundyaw );
		yawdelta = ( ( (int)yawdelta + 45 ) / 90 ) * 90.0f;
		angles.y = groundyaw + yawdelta;
	} else {
		SwingAngles( yawAngle, g_legtolerance->value, g_legclamptolerance->value, g_legswingspeed->value * speedscale, &angles[YAW], &yawing );
		if ( yawing ) {
			float swing;
			swing = AngleSubtract( yawAngle, angles[YAW] );
			if ( swing > 0 ) {
				yawing_left = qtrue;
			} else {
				yawing_right = qtrue;
			}
		}
	}

	// --------- pitch -------------

	// only show a fraction of the pitch angle in the torso
	if ( headAngles[PITCH] > 180 ) {
		torsoAngles[PITCH] = ( -360 + headAngles[PITCH] ) * 0.75;
	} else {
		torsoAngles[PITCH] = headAngles[PITCH] * 0.75;
	}

	// Adjust head and torso angles for the target if needed
	if ( head_target ) {
		//newAimAngles   = GetAngleToTarget( head_target, "Bip01 Head", 60, 45, torsoAngles );
		newAimAngles = GetAngleToTarget( head_target, "Bip01 Head", 40, 30, torsoAngles );

		headAimAngles[PITCH] = LerpAngle( headAimAngles[PITCH], newAimAngles[PITCH], 0.25f );
		headAimAngles[YAW] = LerpAngle( headAimAngles[YAW], newAimAngles[YAW], 0.25f );

		torsoAimAngles[PITCH] = LerpAngle( torsoAimAngles[PITCH], 0, 0.5f );
		torsoAimAngles[YAW] = LerpAngle( torsoAimAngles[YAW], 0, 0.5f );
	} else {
		aimpitch = 0;
		aimyaw = 0;
		if ( ( edict->s.torso_anim & ANIM_BLEND ) &&
			( gi.Anim_Flags( edict->s.modelindex, edict->s.torso_anim & ANIM_MASK ) & MDL_ANIM_TORSO_ADJUST ) &&
			client->ps.walking && ( last_ucmd.forwardmove || last_ucmd.rightmove ) ) {
			if ( last_ucmd.buttons & BUTTON_RUN ) {
				aimpitch = -4;
				aimyaw = -5;
			} else {
				aimpitch = 8;
				aimyaw = -9;
			}
		}

		headAimAngles[PITCH] = LerpAngle( headAimAngles[PITCH], 0, 0.5f );
		headAimAngles[YAW] = LerpAngle( headAimAngles[YAW], 0, 0.1f );

		torsoAimAngles[PITCH] = LerpAngle( torsoAimAngles[PITCH], aimpitch, 0.5f );
		torsoAimAngles[YAW] = LerpAngle( torsoAimAngles[YAW], aimyaw, 0.5f );
	}

	headAngles += headAimAngles;
	// pull the head angles back out of the hierarchial chain
	AnglesSubtract( headAngles, torsoAngles, temp );

	// Add in the aim angles for the head
	VectorAdd( temp, headAimAngles, temp );

	// Update the head controller
	SetControllerAngles( HEAD_TAG, temp );

	// pull the torso angles back out of the hierarchial chain
	AnglesSubtract( torsoAngles, angles, temp );

	// Add in the aim angles for the torso
	VectorAdd( temp, torsoAimAngles, temp );

	// Update the torso controller
	SetControllerAngles( TORSO_TAG, temp );

	// Auto aim for the arms
	AutoAim();

	// Set the rest (legs)
	setAngles( angles );

//   warning( "PlayerAngles", "head %.2f torso %.2f legs %.2f\n", headAngles.y, torsoAngles.y, angles.y );
}

void Player::FinishMove( void ) {
	//
	// If the origin or velocity have changed since ClientThink(),
	// update the pmove values.  This will happen when the client
	// is pushed by a bmodel or kicked by an explosion.
	//
	// If it wasn't updated here, the view position would lag a frame
	// behind the body position when pushed -- "sinking into plats"
	//
	if ( !( client->ps.pm_flags & PMF_FROZEN ) && !( client->ps.pm_flags & PMF_NO_MOVE ) ) {
		origin.copyTo( client->ps.origin );
		velocity.copyTo( client->ps.velocity );
	}

	if ( !( client->ps.pm_flags & PMF_FROZEN ) ) {
		PlayerAngles();
	}

	// burn from lava, etc
	WorldEffects();

	// determine the view offsets
	DamageFeedback();
	CalcBlend();
}

void Player::StatCount( int index, int count ) {
	// If stat is going up
	if ( oldstats[index] < count ) {
		oldstats[index] += count * level.frametime * 4;

		// Clamp
		if ( oldstats[index] > count ) {
			oldstats[index] = count;
		}

		client->ps.stats[index] = oldstats[index];
	} else {
		client->ps.stats[index] = count;
	}
}

void Player::UpdateStats( void ) {
	int i, count;

	//
	// Health
	//
	if ( ( health < 1 ) && ( health > 0 ) ) {
		client->ps.stats[STAT_HEALTH] = 1;
	} else {
		client->ps.stats[STAT_HEALTH] = health;
	}

	client->ps.stats[STAT_MANA] = mana;

	Weapon *rightweapon = GetActiveWeapon( WEAPON_RIGHT );

	client->ps.activeItems[ITEM_NAME_AMMO_LEFT] = -1;
	client->ps.activeItems[ITEM_NAME_AMMO_RIGHT] = -1;
	client->ps.activeItems[ITEM_NAME_WEAPON_LEFT] = -1;
	client->ps.activeItems[ITEM_NAME_WEAPON_RIGHT] = -1;
	client->ps.activeItems[ITEM_NAME_WEAPON_DUAL] = -1;

	if ( rightweapon ) {
		client->ps.activeItems[ITEM_NAME_AMMO_RIGHT] = AmmoIndex( rightweapon->GetAmmoType( FIRE_PRIMARY ) );
		client->ps.activeItems[ITEM_NAME_WEAPON_RIGHT] = rightweapon->getIndex();
	} else {
		client->ps.activeItems[ITEM_NAME_AMMO_RIGHT] = -1;
		client->ps.activeItems[ITEM_NAME_WEAPON_RIGHT] = -1;
	}

	//
	// set boss health
	//
	client->ps.stats[STAT_BOSSHEALTH] = bosshealth->value * 100.0;

	if ( bosshealth->value * 100.0 > 0 && client->ps.stats[STAT_BOSSHEALTH] == 0 )
		client->ps.stats[STAT_BOSSHEALTH] = 1;

	// Set cinematic stuff

	client->ps.stats[STAT_CINEMATIC] = 0;

	if ( level.cinematic )
		client->ps.stats[STAT_CINEMATIC] = ( 1 << 0 );

	if ( actor_camera )
		client->ps.stats[STAT_CINEMATIC] += ( 1 << 1 );

	// Go through all the player's weapons and send over the indexes of the names
	memset( client->ps.inventory_name_index, 0, sizeof( client->ps.inventory_name_index ) );

	count = inventory.NumObjects();

	assert( count < MAX_INVENTORY );
	if ( count > MAX_INVENTORY ) {
		gi.Error( ERR_DROP, "Player::UpdateStats : Exceeded MAX_ITEMS\n" );
	}

	for ( i = 1; i <= count; i++ ) {
		int   entnum = inventory.ObjectAt( i );
		Item *item = (Item *)G_GetEntity( entnum );

		if ( item )
			client->ps.inventory_name_index[i - 1] = item->getIndex();
	}

	// Go through all the player's ammo and send over the names/amounts
	memset( client->ps.ammo_amount, 0, sizeof( client->ps.ammo_amount ) );

	count = ammo_inventory.NumObjects();

	assert( count < MAX_AMMO );
	if ( count > MAX_AMMO ) {
		gi.Error( ERR_DROP, "Player::UpdateStats : Exceeded MAX_AMMO\n" );
	}

	for ( i = 1; i <= count; i++ ) {
		Ammo *ammo = ammo_inventory.ObjectAt( i );

		if ( ammo ) {
			client->ps.ammo_amount[i - 1] = ammo->getAmount();
			client->ps.max_ammo_amount[i - 1] = ammo->getMaxAmount();
			client->ps.ammo_name_index[i - 1] = ammo->getIndex();
		}
	}

	// Do letterbox

	// Check for letterbox fully out
	if ( ( level.m_letterbox_time <= 0 ) && ( level.m_letterbox_dir == letterbox_in ) ) {
		client->ps.stats[STAT_LETTERBOX] = level.m_letterbox_fraction * MAX_LETTERBOX_SIZE;
		return;
	} else if ( ( level.m_letterbox_time <= 0 ) && ( level.m_letterbox_dir == letterbox_out ) ) {
		client->ps.stats[STAT_LETTERBOX] = 0;
		return;
	}

	float frac;

	level.m_letterbox_time -= level.frametime;

	frac = level.m_letterbox_time / level.m_letterbox_time_start;

	if ( frac > 1 )
		frac = 1;
	if ( frac < 0 )
		frac = 0;

	if ( level.m_letterbox_dir == letterbox_in )
		frac = 1.0f - frac;

	client->ps.stats[STAT_LETTERBOX] = ( frac * level.m_letterbox_fraction ) * MAX_LETTERBOX_SIZE;
}

void Player::UpdateMusic( void ) {
	if ( music_forced ) {
		client->ps.current_music_mood = music_current_mood;
		client->ps.fallback_music_mood = music_fallback_mood;
	} else if ( action_level > 30 ) {
		client->ps.current_music_mood = mood_action;
		client->ps.fallback_music_mood = mood_normal;
	} else if ( action_level < 15 ) {
		client->ps.current_music_mood = music_current_mood;
		client->ps.fallback_music_mood = music_fallback_mood;
	}

	if ( action_level > 0 ) {
		action_level -= level.fixedframetime * 2.0f;
		if ( action_level > 80 ) {
			action_level = 80;
		}
	} else {
		action_level = 0;
	}

	//
	// set the music
	// naturally decay the action level
	//
	if ( s_debugmusic->integer ) {
		gi.DPrintf( "%s's action_level = %4.2f\n", client->pers.netname, action_level );
	}

	// Copy music volume and fade time to player state
	client->ps.music_volume = music_current_volume;
	client->ps.music_volume_fade_time = music_volume_fade_time;
}

void Player::SetReverb( int type, float level ) {
	reverb_type = type;
	reverb_level = level;
}

void Player::SetReverb( str type, float level ) {
	reverb_type = EAXMode_NameToNum( type );
	reverb_level = level;
}

void Player::SetReverb( Event *ev ) {
	if ( ev->NumArgs() < 2 )
		return;

	SetReverb( ev->GetInteger( 1 ), ev->GetFloat( 2 ) );
}

void Player::UpdateReverb( void ) {
	client->ps.reverb_type = reverb_type;
	client->ps.reverb_level = reverb_level;
}

void Player::EndAnim_Legs( Event *ev ) {
	animdone_Legs = true;
	SetAnimDoneEvent( EV_Player_AnimLoop_Legs, legs );
	EvaluateState();
}

void Player::EndAnim_Torso( Event *ev ) {
	animdone_Torso = true;
	SetAnimDoneEvent( EV_Player_AnimLoop_Torso, torso );
	EvaluateState();
}

void Player::SetAnim( const char *anim, bodypart_t part ) {
	assert( anim );

	if ( ( part != all ) && ( partAnim[part] == anim ) ) {
		return;
	}

	if ( ( part == all ) && ( partAnim[legs] == anim ) && ( partAnim[torso] == anim ) ) {
		return;
	}

	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		anim = "noclip";
	}

	if ( part != all ) {
		partAnim[part] = anim;
	} else {
		partAnim[legs] = anim;
		partAnim[torso] = anim;
	}

	switch ( part ) {
	default:
	case all:
		RandomAnimate( anim, EV_Player_AnimLoop_Legs, part );
		break;

	case legs:
		RandomAnimate( anim, EV_Player_AnimLoop_Legs, part );
		break;

	case torso:
		RandomAnimate( anim, EV_Player_AnimLoop_Torso, part );
		break;
	}

	if ( ( part == legs ) || ( part == all ) ) {
		Vector animmove;
		float  time;
		float  len;

		time = gi.Anim_Time( edict->s.modelindex, CurrentAnim() );
		gi.Anim_Delta( edict->s.modelindex, CurrentAnim(), animmove );
		len = animmove.length();
		if ( len == 0 || time == 0 ) {
			animspeed = 0;
		} else {
			animspeed = len / time;
		}
	}
}

void Player::CheckReloadWeapons( void ) {
	Weapon *weap;

	weap = GetActiveWeapon( WEAPON_RIGHT );
	if ( weap ) {
		weap->CheckReload( FIRE_PRIMARY );
	}
}

void Player::UpdateWeapons( void ) {
}

void Player::UpdateMisc( void ) {
	//
	// clear out the level exit flag
	//
	client->ps.pm_flags &= ~PMF_LEVELEXIT;

	//
	// see if our camera is the level exit camera
	//
	if ( camera && camera->IsLevelExit() ) {
		client->ps.pm_flags |= PMF_LEVELEXIT;
	} else if ( level.near_exit ) {
		client->ps.pm_flags |= PMF_LEVELEXIT;
	}
	//
	// do anything special for level exits
	//
	if ( client->ps.pm_flags & PMF_LEVELEXIT ) {
		//
		// change music
		//
		if ( music_current_mood != mood_success ) {
			ChangeMusic( "success", "normal", qfalse );
		}
	}
}

/*
=================
EndFrame

Called for each player at the end of the server frame
and right after spawning
=================
*/
void Player::EndFrame( Event *ev ) {
	FinishMove();
	CheckReloadWeapons();
	UpdateStats();
	UpdateMusic();
	UpdateReverb();
	UpdateMisc();
	SetupView();
}

void Player::GibEvent( Event *ev ) {
	qboolean hidemodel;

	hidemodel = (qboolean)!ev->GetInteger( 1 );

	if ( com_blood->integer ) {
		if ( hidemodel ) {
			gibbed = qtrue;
			takedamage = DAMAGE_NO;
			setSolidType( SOLID_NOT );
			hideModel();
		}

		CreateGibs( this, health, 0.75f, 3 );
	}
}

void Player::GotKill( Event *ev ) {
/*
	Entity *victim;
   Entity *inflictor;
   float   damage;
   int     meansofdeath;
   qboolean gibbed;

   if ( deathmatch->integer )
		{
      return;
		}

	victim = ev->GetEntity( 1 );
	damage = ev->GetInteger( 2 );
	inflictor = ev->GetEntity( 3 );
	meansofdeath = ev->GetInteger( 4 );
	gibbed = ev->GetInteger( 5 );
*/
}

void Player::SetPowerupTimer( Event *ev ) {
	Event *event;

	CancelEventsOfType( EV_Player_UpdatePowerupTimer );
	edict->s.renderfx2 &= ~RF2_RAGE;

	poweruptimer = ev->GetInteger( 1 );
	poweruptype = ev->GetInteger( 2 );
	new_powerup = qtrue;
	if ( poweruptimer ) {
		switch ( skill->integer ) {
		case 2:
			poweruptimer -= poweruptimer * 0.2;
			break;
		case 3:
			poweruptimer -= poweruptimer * 0.4;
			break;
		}
	}

	if ( poweruptype & POWERUP_RAGEBOX ) {
		edict->s.renderfx2 |= RF2_RAGE;
	}

	CancelEventsOfType( EV_Sentient_DoBlink );
	SurfaceCommand( "MATERIAL1", "-skin1" );
	blink_state = 0;
	event = new Event( EV_Player_UpdatePowerupTimer );
	PostEvent( event, 1 );
}

void Player::UpdatePowerupTimer( Event *ev ) {
	poweruptimer -= 1;
	if ( poweruptimer > 0 ) {
		PostEvent( new Event( EV_Player_UpdatePowerupTimer ), 1 );
	} else {
		if ( poweruptype & POWERUP_RAGEBOX ) {
			edict->s.renderfx2 &= ~RF2_RAGE;
		}

		poweruptype = 0;
		new_powerup = qtrue;
		CancelEventsOfType( EV_Sentient_DoBlink );
		PostEvent( EV_Sentient_DoBlink, 2 );
	}
}

void Player::ChangeMusic( const char *current, const char *fallback, qboolean force ) {
	int current_mood_num;
	int fallback_mood_num;

	music_forced = force;
	if ( str( current ) == "normal" ) {
		music_forced = qfalse;
	}
	//
	// we no longer let any music be forced
	//
	music_forced = qfalse;

	// zero out action_level so that we do get a change
	//
	action_level = 0;

	if ( current ) {
		current_mood_num = MusicMood_NameToNum( current );
		if ( current_mood_num < 0 ) {
			gi.DPrintf( "current music mood %s not found", current );
		} else {
			music_current_mood = current_mood_num;
		}
	}

	if ( fallback ) {
		fallback_mood_num = MusicMood_NameToNum( fallback );
		if ( fallback_mood_num < 0 ) {
			gi.DPrintf( "fallback music mood %s not found", fallback );
			fallback = NULL;
		} else {
			music_fallback_mood = fallback_mood_num;
		}
	}
}

void Player::AttackEndEvent( Event *ev ) {
	if ( firing_weapon ) {
		firing_weapon->ClientFireDone();
	}
}

void Player::ChangeMusicVolume( float volume, float fade_time ) {
	music_volume_fade_time = fade_time;
	music_saved_volume = music_current_volume;
	music_current_volume = volume;
}

void Player::RestoreMusicVolume( float fade_time ) {
	music_volume_fade_time = fade_time;
	music_current_volume = music_saved_volume;
	music_saved_volume = -1.0;
}

void Player::GiveOxygen( float time ) {
	air_finished = level.time + time;
}

void Player::Jump( Event *ev ) {
	int     maxdistance;
	int     maxspeed;
	float   distance;
	float   time;
	Entity *target;

	if ( poweruptype & POWERUP_GRASSHOPPERTEA ) {
		maxspeed = 400;
		maxdistance = 400;
	} else {
		maxspeed = 200;
		maxdistance = 200;
	}

	target = jump_reticule;
	if ( ( target->edict->s.renderfx2 & RF2_TARGETED ) && ( velocity.length() < 2.0f ) ) {
		velocity = target->origin - origin;
		distance = velocity.length();
		time = 0.85f;
	} else {
		if ( poweruptype & POWERUP_GRASSHOPPERTEA ) {
			distance = maxdistance * 1.5;
		} else {
			distance = maxdistance;
		}
		time = distance / maxspeed;
	}

	airspeed = distance;
	velocity.z += time * sv_gravity->integer * 0.5f;
	jumped = qtrue;

	// make sure the player leaves the ground
	client->ps.walking = qfalse;
}

void Player::JumpXY( Event *ev ) {
	float forwardmove;
	float sidemove;
	float distance;
	float time;
	float speed;

	forwardmove = ev->GetFloat( 1 );
	sidemove = ev->GetFloat( 2 );
	speed = ev->GetFloat( 3 );

	velocity = yaw_forward * forwardmove - yaw_left * sidemove;
	distance = velocity.length();
	velocity *= speed / distance;
	time = distance / speed;
	velocity[2] = sv_gravity->integer * time * 0.5f;

	airspeed = distance;

	// make sure the player leaves the ground
	client->ps.walking = qfalse;
}

void Player::StartFakePlayer( void ) {
	Actor *fake;

	//
	// if we don't have a fakePlayer active, no need to check
	//
	if ( !fakePlayer_active ) {
		return;
	}

	damage_count = 0;
	damage_blood = 0;
	damage_alpha = 0;
	VectorClear( damage_angles );

	if ( blink_state ) {
		SurfaceCommand( "MATERIAL1", "-skin1" );
		blink_state = 0;
	}

	fakePlayer_active = qfalse;

	fakePlayer = new Actor;

	if ( !fakePlayer )
		return;

	fake = fakePlayer;

	ProcessEvent( EV_Sentient_StopOnFire );
	CloneEntity( fake, this );
	fake->edict->s.renderfx &= ~RF_LIGHTOFFSET;
	fake->edict->s.renderfx2 &= ~( RF2_FROZEN | RF2_SHOCK | RF2_STEALTH );

	fake->SetTargetName( "fakeplayer" );
	fake->ProcessEvent( EV_Actor_AIOff );

	// make sure it thinks so that it can fall when necessary
	fake->flags |= FL_THINK;

	// Make the fake player a stepsize shorter to prevent some collision issues

	fake->maxs[2] -= STEPSIZE;
	fake->setSize( mins, maxs );

	fake->takedamage = DAMAGE_NO;

	// hide the player
	this->hideModel();
	this->ProcessEvent( EV_Sentient_TurnOffShadow );
	//
	// immobolize the player
	//
	this->flags |= FL_IMMOBILE;
	// make the player not solid
	setSolidType( SOLID_NOT );

	// let the scripts now we are ready
	PostEvent( EV_Player_Done, 0 );
}

void Player::FakePlayer( qboolean holster ) {
	//
	// make sure we don't have one already
	//
	if ( fakePlayer ) {
		return;
	}

	fakePlayer_active = qtrue;

	// if we are in the holster state, wait until next frame
	// if we aren't process immediately
	if ( !holster ) {
		StartFakePlayer();
	} else {
		if ( WeaponsOut() ) {
			SafeHolster( qtrue );
		}
	}
}

void Player::RemoveFakePlayer( void ) {
	Actor *fake;

	//
	// make sure we have one
	//
	if ( !fakePlayer ) {
		return;
	}
	fake = fakePlayer;

	velocity = vec_zero;

	//
	// warp the real player to the fakeplayer location
	//
	this->setOrigin( fake->origin );
	this->setAngles( fake->angles );
	this->SetViewAngles( fake->angles );
	// show the player
	this->showModel();
	this->ProcessEvent( EV_Sentient_TurnOnShadow );
	// allow the player to move
	this->flags &= ~FL_IMMOBILE;
	// make the player solid
	setSolidType( SOLID_BBOX );
	// remove the fake
	fake->PostEvent( EV_Remove, 0.f );
	// null out the fake player
	fakePlayer = NULL;
	SafeHolster( qfalse );
}

void Player::SetViewAngles( Vector newViewangles ) {
	// set the delta angle
	client->ps.delta_angles[0] = ANGLE2SHORT( newViewangles.x - client->cmd_angles[0] );
	client->ps.delta_angles[1] = ANGLE2SHORT( newViewangles.y - client->cmd_angles[1] );
	client->ps.delta_angles[2] = ANGLE2SHORT( newViewangles.z - client->cmd_angles[2] );

	v_angle = newViewangles;

	// get the pitch and roll from our leg angles
	newViewangles.x = angles.x;
	newViewangles.z = angles.z;
	AnglesToMat( newViewangles, orientation );
	yaw_forward = orientation[0];
	yaw_left = orientation[1];

	MatrixTransformVector( base_righthand_pos, orientation, righthand_pos );
	MatrixTransformVector( base_lefthand_pos, orientation, lefthand_pos );
	righthand_pos += origin;
	lefthand_pos += origin;
}

void Player::DumpState( Event *ev ) {
	gi.DPrintf( "Legs: %s Torso: %s\n", currentState_Legs ? currentState_Legs->getName() : "NULL", currentState_Torso->getName() );
}

void Player::ForceTorsoState( Event *ev ) {
	State *ts = statemap_Torso->FindState( ev->GetString( 1 ) );
	EvaluateState( ts );
}

void Player::TouchedUseAnim( Entity *ent ) {
	toucheduseanim = ent;
}

void Player::ClearTarget( Event *ev ) {
	if ( right_arm_target ) {
		right_arm_target->edict->s.renderfx2 &= ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN );
	}

	right_arm_target = NULL;
}

void Player::AdjustTorso( Event *ev ) {
	adjust_torso = (qboolean)( ev->GetInteger( 1 ) != 0 );
}

void Player::EvaluateTorsoAnim( Event *ev ) {
	str torsoAnim( currentState_Torso->getTorsoAnim( *this, &torso_conditionals ) );

	if ( torsoAnim == "" ) {
		partAnim[torso] = "";
		ClearTorsoAnim();
	} else if ( torsoAnim != "none" ) {
		SetAnim( torsoAnim.c_str(), torso );
	}
}

void Player::NextPainTime( Event *ev ) {
	nextpaintime = (int)( level.time + ev->GetFloat( 1 ) + 0.5f );
	pain_type = MOD_NONE;
	pain = 0;
}

void Player::SetMouthAngle( Event *ev ) {
	int    tag_num;
	float  angle_percent;
	Vector mouth_angles;


	angle_percent = ev->GetFloat( 1 );

	if ( angle_percent < 0 )
		angle_percent = 0;

	if ( angle_percent > 1 )
		angle_percent = 1;

	tag_num = gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" );

	if ( tag_num != -1 ) {
		SetControllerTag( MOUTH_TAG, tag_num );

		mouth_angles = vec_zero;
		mouth_angles[PITCH] = max_mouth_angle * angle_percent;

		SetControllerAngles( MOUTH_TAG, mouth_angles );
	}
}

qboolean Player::WeaponsOut( void ) {
	return (qboolean)( GetActiveWeapon( WEAPON_RIGHT ) != NULL );
}

void Player::Holster( qboolean putaway ) {
	Weapon *rightWeap;

	rightWeap = GetActiveWeapon( WEAPON_RIGHT );

	// Holster
	if ( rightWeap ) {
		if ( putaway ) {
			rightWeap->SetPutAway( qtrue );
			holsteredWeapons[WEAPON_RIGHT] = rightWeap;
		}
	} else {
		if ( !putaway ) {
			// Unholster
			if ( holsteredWeapons[WEAPON_RIGHT] ) {
				useWeapon( holsteredWeapons[WEAPON_RIGHT], WEAPON_RIGHT );
			}

			holsteredWeapons[WEAPON_RIGHT] = NULL;
		}
	}
}

void Player::SafeHolster( qboolean putaway ) {
	if ( WeaponsOut() ) {
		if ( putaway ) {
			weapons_holstered_by_code = qtrue;
			Holster( qtrue );
		}
	} else {
		if ( putaway ) {
			if ( !fakePlayer_active ) {
				WeaponsHolstered();
			}
		} else {
			if ( weapons_holstered_by_code ) {
				weapons_holstered_by_code = qfalse;
				Holster( qfalse );
			}
		}
	}
}

void Player::WeaponsNotHolstered( void ) {
}

void Player::WeaponsHolstered( void ) {
}

void Player::HolsterToggle( Event *ev ) {
	if ( WeaponsOut() ) {
		Holster( qtrue );
	} else {
		Holster( qfalse );
	}
}

void Player::Holster( Event *ev ) {
	SafeHolster( (qboolean)( ev->GetInteger( 1 ) != 0 ) );
}

void Player::ForceState( str torsostate, str legsstate ) {
	State *legs = NULL;
	State *torso = NULL;

	if ( !strcmp( currentState_Torso->getName(), "USELEVER" ) ) {
		return;
	}

	if ( torsostate.c_str() )
		torso = statemap_Torso->FindState( torsostate.c_str() );
	if ( legsstate.c_str() )
		legs = statemap_Legs->FindState( legsstate.c_str() );

	if ( legs || torso )
		EvaluateState( torso, legs );
}

void Player::GrabRope( Rope *rope ) {
	rope_grabbed = rope;
}

void Player::TouchRope( Entity *ent ) {
	rope_touch = (Rope *)ent;
}

qboolean Player::OnRope( void ) {
	return (qboolean)( rope_grabbed != NULL );
}

bool Player::allowDeadTime( void ) {
	return false;
}

void Player::IncreaseActionLevel( float action_level_increase ) {
	action_level += action_level_increase;
}

void Player::WatchActor( Event *ev ) {
	if ( camera || currentState_Torso->getCameraType() != CAMERA_BEHIND )
		return;

	actor_to_watch = (Actor *)ev->GetEntity( 1 );
}

void Player::StopWatchingActor( Event *ev ) {
	Actor *old_actor;

	old_actor = (Actor *)ev->GetEntity( 1 );

	if ( old_actor == actor_to_watch )
		actor_to_watch = NULL;
}

void Player::setAngles( Vector ang ) {
	// set the angles normally
	Entity::setAngles( ang );

	// set the orientation based off of the current view, also update our yaw_forward and yaw_left
	ang[YAW] = v_angle[YAW];
	AnglesToMat( ang, orientation );
	yaw_forward = orientation[0];
	yaw_left = orientation[1];
}

void Player::WeaponCommand( Event *ev ) {
	weaponhand_t hand;
	Weapon      *weap;
	int          i;

	if ( ev->NumArgs() < 2 )
		return;

	hand = WeaponHandNameToNum( ev->GetString( 1 ) );
	weap = GetActiveWeapon( hand );

	if ( !weap )
		return;

	Event *e;
	e = new Event( ev->GetToken( 2 ) );

	for ( i = 3; i <= ev->NumArgs(); i++ )
		e->AddToken( ev->GetToken( i ) );

	weap->ProcessEvent( e );
}

qboolean TryPush( int entnum, vec3_t move_origin, vec3_t move_end ) {
	Actor  *act;
	Vector  dir;
	Vector  dir2;
	Entity *ent;

	if ( entnum == ENTITYNUM_NONE )
		return qfalse;

	ent = G_GetEntity( entnum );

	if ( ent->isSubclassOf( Actor ) ) {
		act = (Actor *)ent;

		dir = act->origin - move_origin;
		dir.z = 0;
		dir.normalize();

		dir2 = move_end;
		dir2 -= move_origin;

		if ( act->flags & FL_FLY ) {
			dir *= dir2.length() / 2;

			if ( act->Push( dir ) )
				return qtrue;
		} else {
			dir *= dir2.length();

			Event *event = new Event( EV_Actor_Push );
			event->AddVector( dir );
			act->PostEvent( event, 0 );
		}
	}

	return qfalse;
}

void Player::PlayerDone( Event *ev ) {
	// This is used to let scripts know that the player is done doing something

	// let any threads waiting on us know they can go ahead
	Director.PlayerSpawned();
}

painDirection_t Player::Pain_string_to_int( str pain ) {
	if ( !pain.icmp( pain.c_str(), "Front" ) )
		return PAIN_FRONT;
	else if ( !pain.icmp( pain.c_str(), "Left" ) )
		return PAIN_LEFT;
	else if ( !pain.icmp( pain.c_str(), "Right" ) )
		return PAIN_RIGHT;
	else if ( !pain.icmp( pain.c_str(), "Rear" ) )
		return PAIN_REAR;
	else
		return PAIN_NONE;
}

void Player::ArchivePersistantData( Archiver &arc ) {
	int i;
	str model_name;

	Sentient::ArchivePersistantData( arc );

	arc.ArchiveFloat( &mana );
	arc.ArchiveFloat( &max_mana );

	model_name = g_playermodel->string;

	arc.ArchiveString( &model_name );

	if ( arc.Loading() ) {
		// set the cvar
		gi.cvar_set( "g_playermodel", model_name.c_str() );

		model_name += ".tik";
		setModel( model_name.c_str() );
	}

	for ( i = 0; i < MAX_ACTIVE_WEAPONS; i++ ) {
		str name;
		if ( arc.Saving() ) {
			if ( holsteredWeapons[i] ) {
				name = holsteredWeapons[i]->getName();
			} else {
				name = "none";
			}
		}
		arc.ArchiveString( &name );
		if ( arc.Loading() ) {
			if ( name != "none" ) {
				Item *item;

				item = FindItem( name );
				if ( item && item->isSubclassOf( Weapon ) ) {
					holsteredWeapons[i] = (Weapon *)item;
				}
			}
		}
	}
	// Force a re-evaluation of the player's state
	LoadStateTable();
}

void Player::SpawnDamageEffect( meansOfDeath_t mod ) {
	switch ( mod ) {
	case MOD_ELECTRIC:
	case MOD_ELECTRICWATER: {
		SpawnEffect( "fx_elecstrike.tik", centroid );
	}
	default: {
	}
	}
}

void Player::VelocityModified( void ) {
	if ( velocity.z > 32 ) {
		do_rise = qtrue;
	}
}

int Player::GetKnockback( int original_knockback, qboolean blocked ) {
	int new_knockback;

	new_knockback = original_knockback;

	// If blocked, absorb some of the knockback

	if ( blocked ) {
		new_knockback -= 50;
	}

	// See if we still have enough knockback to knock the player down

	if ( new_knockback >= 200 && take_pain ) {
		knockdown = true;

		if ( blocked ) {
			float damage;

			damage = new_knockback / 50;

			if ( damage > 10 )
				damage = 10;

			Damage( world, world, damage, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_CRUSH );
		}
	}

	// Make sure knockback is still at least 0

	if ( new_knockback < 0 )
		new_knockback = 0;

	return new_knockback;
}

void Player::ResetHaveItem( Event *ev ) {
}

void Player::ReceivedItem( Item *item ) {
	qboolean forced;
	str      fullname;
	str      dialog;
	str      anim;

	if ( item->IsItemCool( &dialog, &anim, &forced ) ) {
		if ( forced ) {
			cool_item = item;
			cool_dialog = dialog;
			cool_anim = anim;
		}
	}
}

void Player::RemovedItem( Item *item ) {
	str fullname;
}

void Player::StartCoolItem( Event *ev ) {
	// turn off ai off during the cinematic
	level.ai_on = qfalse;
	// make sure we don't take damage during this time
	takedamage = DAMAGE_NO;
	// freeze the player
	level.playerfrozen = qtrue;
	// turn on cinematic mode
	G_StartCinematic();

	assert( (Camera *)cool_camera == NULL );
	// start playing the success music
	if ( music_current_mood != mood_success ) {
		ChangeMusic( "success", MusicMood_NumToName( music_current_mood ), qfalse );
	}

	// create an orbit cam
	cool_camera = new Camera();
	cool_camera->SetOrbitHeight( 150 );
	cool_camera->Orbit( this, 200, this, -90 );
	cool_camera->Cut( NULL );
	SetCamera( cool_camera, 1 );
}

void Player::ShowCoolItem( Event *ev ) {
	Animate *fx;
	Vector   org;

	org = origin;
	org.z += 128;

	fx = new Animate;

	fx->setOrigin( org );
	fx->setModel( "fx_coolitem.tik" );
	fx->RandomAnimate( "idle" );
	fx->PostEvent( EV_Remove, 1 );

	if ( cool_item ) {
		cool_item->setOrigin( org );
		cool_item->PostEvent( EV_Show, 0.1f );
		// place a lens flare on the object
		cool_item->edict->s.renderfx |= RF_VIEWLENSFLARE;

		if ( cool_dialog.length() ) {
			Sound( cool_dialog, CHAN_DIALOG );
		}
	}
}

void Player::HideCoolItem( Event *ev ) {
	Animate *fx;
	Vector   org;

	org = origin;
	org.z += 128;

	fx = new Animate;

	fx->setOrigin( org );
	fx->setModel( "fx_coolitem_reverse.tik" );
	fx->RandomAnimate( "idle" );
	fx->PostEvent( EV_Remove, 1 );

	if ( cool_item ) {
		Event *event;

		cool_item->PostEvent( EV_Hide, 1.0f );

		event = new Event( EV_SetOrigin );
		event->AddVector( vec_zero );
		cool_item->PostEvent( event, 1.0f );
		// remove the lens flare on the object
		cool_item->edict->s.renderfx &= ~RF_VIEWLENSFLARE;
	}
}

static qboolean logfile_started = qfalse;

void Player::Init( void ) {
	InitClient();
	InitPhysics();
	InitPowerups();
	InitWorldEffects();
	InitSound();
	InitView();
	InitState();
	InitEdict();
	InitModel();
	InitHealth();
	InitMana();

	LoadStateTable();

	if ( !LoadingSavegame ) {
		ChooseSpawnPoint();
	}

	// make sure we put the player back into the world
	link();
	logfile_started = qfalse;
}

void Player::Respawn( Event *ev ) {
	if ( deathmatch->integer ) {
		assert( deadflag == DEAD_DEAD );

		respawn_time = level.time;

		Init();

		// hold in place briefly
		client->ps.pm_time = 50;
		client->ps.pm_flags |= PMF_TIME_TELEPORT;

		return;
	} else {
		gi.SendConsoleCommand( "forcemenu main; forcemenu loadsave\n" );
		logfile_started = qfalse;
	}
}

void Player::SetMoveInfo( pmove_t *pm, usercmd_t *ucmd ) {
	Vector move;

	// set up for pmove
	memset( pm, 0, sizeof( pmove_t ) );

	velocity.copyTo( client->ps.velocity );

	pm->ps = &client->ps;

	if ( ucmd ) {
		pm->cmd = *ucmd;
	}

	pm->tracemask = MASK_PLAYERSOLID;
	pm->trace = gi.trace;
	pm->pointcontents = gi.pointcontents;
	pm->trypush = TryPush;

	pm->ps->origin[0] = origin.x;
	pm->ps->origin[1] = origin.y;
	pm->ps->origin[2] = origin.z;

	pm->ps->velocity[0] = velocity.x;
	pm->ps->velocity[1] = velocity.y;
	pm->ps->velocity[2] = velocity.z;

	pm->waterlevel = waterlevel;
	pm->watertype = watertype;

	// save off pm_runtime
	if ( pm->ps->pm_runtime )
		pm_lastruntime = pm->ps->pm_runtime;
}

void Player::CheckGround( void ) {
	pmove_t pm;

	SetMoveInfo( &pm, current_ucmd );
	Pmove_GroundTrace( &pm );
	GetMoveInfo( &pm );

	motion_flags &= ~( MOTION_SLIDING | MOTION_SLICK );

	if ( pm.ps->groundTrace.surfaceFlags & SURF_SLICK ) {
		if ( velocity.length() > 30.0 ) {
			motion_flags |= MOTION_SLICK;
		}
	}

	if ( pm.ps->groundTrace.surfaceFlags & SURF_SLIDE ) {
		if ( velocity.length() > 30.0 ) {
			motion_flags |= MOTION_SLIDING;
		}
	}
}

void Player::ClientMove( usercmd_t *ucmd ) {
	pmove_t pm;
	Vector  move;
	Entity *ent;

	oldorigin = origin;

	client->ps.pm_type = GetMovePlayerMoveType();

	// set move flags
	client->ps.pm_flags &= ~( PMF_FROZEN | PMF_NO_PREDICTION | PMF_PREDICT_ANGLES | PMF_NO_MOVE | PMF_DUCKED | PMF_LEGS_LIFTED | PMF_NO_GRAVITY );

	if ( level.playerfrozen ) {
		client->ps.pm_flags |= PMF_FROZEN;
	}

	if ( flags & FL_IMMOBILE || flags & FL_PARTIAL_IMMOBILE ) {
		client->ps.pm_flags |= PMF_NO_MOVE;
		client->ps.pm_flags |= PMF_NO_PREDICTION;
	}

	if ( mock_turtle_shell ) {
		client->ps.pm_flags |= PMF_MOCKTURTLESHELL;
	}

	switch ( movecontrol ) {
	case MOVECONTROL_USER:
	case MOVECONTROL_LEGS:
		// FIXME, should be done properly, but not enough time
		// turn off prediction when standing on platforms that are moving
		if ( groundentity && ( groundentity->entity ) && groundentity->entity->isSubclassOf( ScriptSlave ) ) {
			//
			// we kill the delta, so we don't move twice as fast
			//
			total_delta = vec_zero;
			for ( ent = groundentity->entity; ent; ent = ent->bindmaster ) {
				if ( ( ent->velocity != vec_zero ) || ( ent->avelocity != vec_zero ) || ( ent->getMoveType() != MOVETYPE_PUSH ) ||
					( ent->edict->s.parent != ENTITYNUM_NONE ) ) {
					client->ps.pm_flags |= PMF_NO_PREDICTION | PMF_PREDICT_ANGLES;
					break;
				}
			}
		}
		break;

	case MOVECONTROL_ANIM:
		client->ps.pm_flags |= PMF_NO_PREDICTION | PMF_PREDICT_ANGLES;
		break;

	default:
		client->ps.pm_flags |= PMF_NO_PREDICTION;
	}

	// No prediction on a rope
	if ( rope_grabbed ) {
		client->ps.pm_flags |= PMF_NO_PREDICTION | PMF_PREDICT_ANGLES | PMF_NO_GRAVITY;
	}

	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		if ( last_ucmd.buttons & BUTTON_RUN )
			client->ps.speed = 200;
		else
			client->ps.speed = 50;
	} else if ( waterlevel > 1 ) {
		client->ps.speed = 200;
	} else if ( !groundentity ) {
		client->ps.speed = airspeed;
	} else if ( poweruptype & POWERUP_GRASSHOPPERTEA ) {
		client->ps.speed = animspeed * 2.5;
	} else {
		client->ps.speed = animspeed * 1.25;
	}

	if (
		client->ps.feetfalling &&
		( !rope_grabbed ) &&
		( waterlevel < 2 ) &&
		client->ps.pm_time ) {
		ucmd->forwardmove = 0;
		ucmd->rightmove = 0;
	}
	if ( fakePlayer_active ) {
		ucmd->forwardmove = 0;
		ucmd->rightmove = 0;
		ucmd->upmove = 0;
	}

	client->ps.gravity = sv_gravity->value * gravity;

	// FIXME
	// do this a better way
	if ( ( movecontrol != MOVECONTROL_HANGING ) && ( movecontrol != MOVECONTROL_ABSOLUTE ) &&
		( movecontrol != MOVECONTROL_STEPUP ) && ( movecontrol != MOVECONTROL_PUSH ) ) {
		Vector   oldpos( origin );
		qboolean standing;

		if ( getMoveType() != MOVETYPE_NOCLIP ) {
			CheckGround();
		}

		//FIXME
		// There's probably a better way to do this
		// this assumes we are moving less than 5 units per second or about 3 inches per second
		if ( client->ps.walking && ( getMoveType() != MOVETYPE_NOCLIP ) && ( velocity == vec_zero ) && ( animspeed < 5 ) &&
			( waterlevel < 2 ) ) {
			// pretend that we can really move
			client->ps.speed = 200;

			standing = qtrue;

			Vector oldvel( velocity );

			SetMoveInfo( &pm, ucmd );
			Pmove( &pm );
			GetMoveInfo( &pm );

			client->ps.speed = animspeed;

			// save off origin
			velocity = oldvel;
			VectorCopy( velocity, client->ps.velocity );
		} else {
			standing = qfalse;

			SetMoveInfo( &pm, ucmd );
			Pmove( &pm );
			GetMoveInfo( &pm );
		}

		ProcessPmoveEvents( pm.pmoveEvent );

		// if we're not moving, set the blocked flag in case the user is trying to move
		if ( ( ucmd->forwardmove || ucmd->rightmove ) && ( ( oldpos - origin ).length() < 0.01f ) ) {
			moveresult = MOVERESULT_BLOCKED;
		}
		if ( standing && client->ps.walking && !client->ps.feetfalling ) {
			setOrigin( oldpos );
			VectorCopy( origin, client->ps.origin );
		}
	} else {
		//FIXME
		// should collect objects to touch against
		memset( &pm, 0, sizeof( pmove_t ) );

		// keep the command time up to date or else the next PMove we run will try to catch up
		client->ps.commandTime = ucmd->serverTime;

		velocity = vec_zero;
	}

	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		total_delta = vec_zero;
	} else {
		if ( ( movecontrol == MOVECONTROL_ABSOLUTE ) || ( movecontrol == MOVECONTROL_HANGING ) ||
			( movecontrol == MOVECONTROL_STEPUP ) ) {
			velocity = vec_zero;
		}

		if ( total_delta != vec_zero ) {
			if ( movecontrol == MOVECONTROL_STEPUP ) {
				total_delta.y = 0;
			}
			MatrixTransformVector( total_delta, orientation, move );
			if ( ( movecontrol == MOVECONTROL_PUSH ) && atobject &&
				checkInheritance( &PushObject::ClassInfo, atobject->classinfo() ) ) {
				( (PushObject *)(Entity *)atobject )->Push( this, move );
				// move the player right up to the object
				StartPush();
			} else {
				CheckMove( move, &origin );
				setOrigin( origin );
				CheckGround();
			}
		}
	}

	total_delta = vec_zero;

	motion_flags &= ~MOTION_THERMAL;

	TouchStuff( &pm );

	if ( ( whereami->integer ) && ( origin != oldorigin ) ) {
		gi.DPrintf( "x:%5.0f y:%5.0f z:%5.0f area:%2d  Pitch:%.0f  Yaw:%.0f\n", origin[0], origin[1], origin[2],
			edict->areanum, v_angle[0], v_angle[1] );
	}
}

/*
==============
ClientThink

This will be called once for each client frame, which will
usually be a couple times for each server frame.
==============
*/
void Player::ClientThink( Event *ev ) {
	Weapon     *weapon;
	Sentient   *target;
	Event      *event;
	trace_t     trace;
	float       alpha;
	float       time;
	float       radius;
	bool        outofrange;
	qshared_t  *hud;
	Item       *item;
	int         msec;

	action_level = 0;

	if ( !Director.PlayerReady() ) {
		Director.PlayerSpawned();
	}

	// sanity check the command time to prevent speedup cheating
	if ( current_ucmd->serverTime > level.inttime ) {
		//
		// we don't want any future commands, these could be from the previous game
		//
		return;
	}

	if ( current_ucmd->serverTime < level.inttime - 1000 ) {
		current_ucmd->serverTime = level.inttime - 1000;
	}

	msec = current_ucmd->serverTime - client->ps.commandTime;
	if ( msec < 1 ) {
		return;
	}
	if ( msec > 50 ) {
		msec = 50;
	}

	last_ucmd = *current_ucmd;
	new_buttons = current_ucmd->buttons & ~buttons;
	buttons = current_ucmd->buttons;

	if ( level.intermissiontime ) {
		client->ps.pm_flags |= PMF_FROZEN;

		// can exit intermission after five seconds
		if ( level.time > level.intermissiontime ) {
			if ( deathmatch->integer ) {
				if ( new_buttons & BUTTON_ANY ) {
					level.exitintermission = true;
				}
			} else {
				level.exitintermission = true;
			}
		}

		// Save cmd angles so that we can get delta angle movements next frame
		client->cmd_angles[0] = SHORT2ANGLE( current_ucmd->angles[0] );
		client->cmd_angles[1] = SHORT2ANGLE( current_ucmd->angles[1] );
		client->cmd_angles[2] = SHORT2ANGLE( current_ucmd->angles[2] );

		return;
	}

	if ( level.dead_time_end > level.time ) {
		client->ps.pm_flags |= PMF_DEADTIME;
	} else {
		client->ps.pm_flags &= ~PMF_DEADTIME;
	}

	moveresult = MOVERESULT_NONE;

	ClientMove( current_ucmd );

	// only evaluate the state when not noclipping
	if ( getMoveType() == MOVETYPE_NOCLIP ) {
		// force the stand animation if were in noclip
		SetAnim( "noclip", all );
	} else {
		// set flags for state machine
		CheckMoveFlags();
		EvaluateState();

		if ( groundentity && groundentity->entity && groundentity->entity->isSubclassOf( Actor ) ) {
			Event *event = new Event( EV_Actor_Push );
			event->AddVector( Vector( 0, 0, -10 ) );
			groundentity->entity->PostEvent( event, 0 );
		}
	}

	// clear out rope_touch flag after evalutating the state
	rope_touch = NULL;

	oldvelocity = velocity;
	if ( old_v_angle != v_angle ) {
		vangle_changed = qtrue;
	} else {
		vangle_changed = qfalse;
	}
	old_v_angle = v_angle;

	if ( level.cinematic ) {
		vangle_changed = qtrue;
	}

	auto_target = false;

	if ( !deadflag && ( ( movecontrol == MOVECONTROL_USER ) || ( movecontrol == MOVECONTROL_LEGS ) ) ) {
		UpdateJumpingReticle();

		static Vector tmpv;
		static Vector tmpv3;

		weapon = GetActiveWeapon( WEAPON_RIGHT );
		if ( weapon && !level.cinematic && g_crosshair->integer ) {
			target = right_arm_target;

			time = level.time - last_fired_time;
			if ( time < 10 ) {
				alpha = 1;
			} else {
				time -= 10;
				alpha = 1 - time * 0.1;
				if ( alpha < 0.15 ) {
					alpha = 0.15f;
				}
			}

			outofrange = false;

			switch ( weapon->GetReticle() ) {
			case 4:
				if ( !reticle1 ) {
					reticle1 = new Animate;
					reticle1->setModel( sv_reticlename->string );
				}

				event = new Event( EV_Anim );
				event->AddString( "red" );
				reticle1->ProcessEvent( event );

				AngleVectors( v_angle, tmpv, NULL, NULL );
				tmpv.normalize();
				tmpv3 = centroid;
				trace = G_Trace( tmpv3 + tmpv * weapon->GetMinRange(), vec_zero, vec_zero, tmpv3 + tmpv * weapon->GetMaxRange(),
					weapon, MASK_SHOT, qtrue, "reticletrace" );
				tmpv = trace.endpos - tmpv3;
				tmpv = tmpv * 0.9f;
				reticle1->setOrigin( tmpv3 + tmpv );
				break;

			case 3:
				if ( target ) {
					tmpv3 = target->centroid - centroid;
					tmpv3.normalize();
					AngleVectors( v_angle, tmpv, NULL, NULL );
					tmpv.normalize();
					if ( tmpv * tmpv3 < 0.95 ) {
						outofrange = true;
					} else {
						auto_target = true;
					}
				} else {
					outofrange = true;
				}

			case 2:
				if ( right_arm_target && !( target->edict->s.renderfx & RF_DONTDRAW ) && target->takedamage && !outofrange ) {
					alpha = 1;
					last_fired_time = level.time;

					if ( !reticle1 ) {
						reticle1 = new Animate;
						reticle1->setModel( sv_reticlename->string );

						event = new Event( EV_Anim );
						event->AddString( "blue" );
						reticle1->ProcessEvent( event );
					}

					if ( !reticle2 ) {
						reticle2 = new Animate;
						reticle2->setModel( sv_reticlename->string );

						event = new Event( EV_Anim );
						event->AddString( "blue" );
						reticle2->ProcessEvent( event );
					}

					tmpv = target->centroid;
					radius = target->reticle_size;
					if ( !radius ) {
						radius = target->edict->radius * 0.5;
					}

					tmpv3.z = 0;
					tmpv3.x = sin( level.time * 8 ) * radius;
					tmpv3.y = cos( level.time * 8 ) * radius;
					reticle1->setOrigin( tmpv + tmpv3 );
					reticle2->setOrigin( tmpv - tmpv3 );
					break;
				}

			case 1:
				if ( reticle2 ) {
					reticle2->ProcessEvent( EV_Remove );
					reticle2 = NULL;
				}

				if ( !reticle1 ) {
					reticle1 = new Animate;
					reticle1->setModel( sv_reticlename->string );

					event = new Event( EV_Anim );
					event->AddString( "blue" );
					reticle1->ProcessEvent( event );
				}

				AngleVectors( v_angle, tmpv, NULL, NULL );
				tmpv.normalize();
				tmpv3 = centroid;
				trace = G_Trace( tmpv3 + tmpv * weapon->GetMinRange(), vec_zero, vec_zero, tmpv3 + tmpv * weapon->GetMaxRange(),
					weapon, MASK_SHOT, qtrue, "reticletrace" );
				tmpv = trace.endpos - tmpv3;
				tmpv = tmpv * 0.9f;
				reticle1->setOrigin( tmpv3 + tmpv );
				break;

			default:
				if ( reticle1 ) {
					reticle1->ProcessEvent( EV_Remove );
					reticle1 = NULL;
				}

				if ( reticle2 ) {
					reticle2->ProcessEvent( EV_Remove );
					reticle2 = NULL;
				}
				break;
			}

			if ( reticle1 ) {
				reticle1->edict->s.renderfx2 |= RF2_HIDDEN;
				reticle1->setAlpha( alpha );
			}

			if ( reticle2 ) {
				reticle2->edict->s.renderfx2 |= RF2_HIDDEN;
				reticle2->setAlpha( alpha );
			}
		} else {
			if ( reticle1 ) {
				reticle1->ProcessEvent( EV_Remove );
				reticle1 = NULL;
			}

			if ( reticle2 ) {
				reticle2->ProcessEvent( EV_Remove );
				reticle2 = NULL;
			}
		}
	} else {
		if ( reticle1 ) {
			reticle1->hideModel();
			reticle1->ProcessEvent( EV_Remove );
			reticle1 = NULL;
		}

		if ( reticle2 ) {
			reticle2->hideModel();
			reticle2->ProcessEvent( EV_Remove );
			reticle2 = NULL;
		}
	}

	// If we're dying, check for respawn
	if ( ( deadflag == DEAD_DEAD ) && ( level.time > respawn_time ) ) {
		G_PlayerDied( 2 );
	}

	if ( !deadflag && ( skill->integer < 2 ) ) {
		int ticks;

		ticks = level.time * 100;
		if ( ( skill->integer == 0 ) && ( mana < max_mana ) ) {
			if ( !( ticks % 100 ) ) {
				mana += 0.3f * msec * 0.085f;
			}
		} else if ( ( skill->integer == 1 ) && ( mana < 10 ) ) {
			if ( !( ticks % 100 ) ) {
				mana += 0.1f * msec * 0.085f;
			}
		}

		if ( mana > max_mana ) {
			mana = max_mana;
		}
	}

	// Save cmd angles so that we can get delta angle movements next frame
	client->cmd_angles[0] = SHORT2ANGLE( current_ucmd->angles[0] );
	client->cmd_angles[1] = SHORT2ANGLE( current_ucmd->angles[1] );
	client->cmd_angles[2] = SHORT2ANGLE( current_ucmd->angles[2] );

	hud = gi.GetSharedHandle();
	if ( hud ) {
		hud->tea = (qboolean)( poweruptype & POWERUP_GRASSHOPPERTEA );
		hud->rageBox = (qboolean)( poweruptype & POWERUP_RAGEBOX );
		hud->glass = (qboolean)( poweruptype & POWERUP_LOOKINGGLASS );
		hud->pocketWatch = (qboolean)( level.dead_time_end > level.time );
		hud->deadTime = dead_time;
		if ( hud->tea || hud->rageBox || hud->glass ) {
			hud->timeLeft = poweruptimer;
		} else if ( hud->pocketWatch ) {
			hud->timeLeft = level.dead_time_end - level.time;
		} else {
			hud->timeLeft = 0;
		}

		item = FindItem( "demondice" );
		if ( item ) {
			hud->demonDice = item->getAmount();
		} else {
			hud->demonDice = 0;
		}
	}

	if ( g_logstats->integer ) {
		if ( !logfile_started ) {
			ProcessEvent( EV_Player_LogStats );
			logfile_started = qtrue;
		}
	}
}

void Player::GiveCheat( Event *ev ) {
	str name;

	if ( deadflag ) {
		return;
	}

	name = ev->GetString( 1 );

	if ( !name.icmp( "all" ) ) {
		GiveAllCheat( ev );
		return;
	}
	EventGiveItem( ev );
}

Player::Player() {
	//
	// set the entity type
	//
	edict->s.eType = ET_PLAYER;
	respawn_time = -1;
	statemap_Legs = NULL;
	statemap_Torso = NULL;
	legs_state_time = level.time;
	dead_time = level.time;
	last_fired_time = level.time;
	camera_torso_state = 0;
	weapon_to_restore = NULL;
	bulletcam_origin = Vector( 0, 0, 1 );
	bulletcam_speed = 0.3f;
	reticle1 = NULL;
	reticle2 = NULL;
	auto_target = false;
	bulletcam_lookat = bulletcam_origin;
	bulletcam_dest = bulletcam_origin;
	bulletcam_target = bulletcam_lookat;
	bulletcam_ent = 0;
	cat_help_time = 0;
	cat_message = "";
	allow_cat_help = 1;
	camera = NULL;
	camera_cut_frame = -1;
	jump_reticule = NULL;
	atobject = NULL;
	atobject_dist = 0;
	toucheduseanim = NULL;
	useitem_in_use = NULL;
	horizontalpipe = NULL;
	damage_blood = 0;
	damage_count = 0;
	damage_from = vec_zero;
	damage_alpha = 0;
	last_attack_button = 0;
	attack_blocked = qfalse;
	shield_active = qfalse;
	ledgeheight_left = 0;
	ledgeheight_right = 0;
	monkeybar_left = 0;
	monkeybar_right = 0;
	monkeybar_dir = 0;
	canfall = false;
	move_left_dist = 0;
	move_right_dist = 0;
	move_backward_dist = 0;
	move_forward_dist = 0;
	moveresult = MOVERESULT_NONE;
	animspeed = 0;
	airspeed = 200;
	action_level = 0;
	pickup_enemy = false;
	adjust_torso = qfalse;
	weapons_holstered_by_code = qfalse;
	actor_camera = NULL;
	cool_camera = NULL;
	damage_multiplier = 1;
	take_pain = true;
	look_at_time = 0;
	fakePlayer_active = qfalse;
	music_volume_fade_time = 0;
	music_current_volume = 1;
	music_saved_volume = -1;

	memset( oldstats, 0, sizeof( oldstats ) );

	fov = atof( Info_ValueForKey( client->pers.userinfo, "fov" ) );
	if ( fov < 1 ) {
		fov = 90;
	} else if ( fov > 160 ) {
		fov = 160;
	}

	grabbed = qfalse;

	if ( !LoadingSavegame ) {
		crosshair = new Entity;
		crosshair->setModel( "crosshair.spr" );
		crosshair->setSolidType( SOLID_NOT );
		crosshair->setMoveType( MOVETYPE_NONE );
		crosshair->takedamage = DAMAGE_NO;
		crosshair->hideModel();
	}

	in_queen2 = false;
	swims_in_water = false;
	mock_turtle_shell = false;

	//
	// set targetnameplayer
	//
	SetTargetName( "player" );

	Init();

	g_player = this;
}

void Player::StartCoolItemAnim( void ) {
	movecontrol = MOVECONTROL_ABSOLUTE;

	if ( cool_item && cool_anim.length() ) {
		SetAnim( cool_anim, legs );
		// clear out anim till next time
		cool_anim = "";
	}
}

void Player::StopCoolItem( Event *ev ) {
	if ( cool_item && cool_anim.length() ) {
		State *newState;

		newState = statemap_Torso->FindState( "DO_COOL_ITEM_ANIM" );
		if ( newState ) {
			currentState_Torso = newState;
			return;
		}
	}

	// turn ai back on
	level.ai_on = qtrue;

	// turn damage back on
	takedamage = DAMAGE_AIM;

	// unfreeze the player
	level.playerfrozen = qfalse;

	// turn off cinematic mode
	G_StopCinematic();

	cool_item = NULL;

	// delete our camera
	if ( cool_camera ) {
		SetCamera( NULL, 1 );
		delete cool_camera;
		cool_camera = NULL;
	}
}

void Player::WaitForState( Event *ev ) {
	waitForState = ev->GetString( 1 );
}

void Player::SetDamageMultiplier( Event *ev ) {
	damage_multiplier = ev->GetFloat( 1 );
}

void Player::SetTakePain( Event *ev ) {
	take_pain = ev->GetBoolean( 1 );
}

qboolean Player::checkcrouch( Conditional &condition ) {
	// If the crouch_flag is set, then return true and clear the flag
	if ( crouch_flag ) {
		crouch_flag = qfalse;
		return qtrue;
	} else if ( ( last_ucmd.upmove < 0 ) || ( rope_grabbed && ( last_ucmd.buttons & BUTTON_ATTACKRIGHT ) ) ) { // check for downward movement
		if ( client->ps.walking ) {
			// Player has a weapon, so we can't crouch yet
			// and we must putaway the weapons first. The crouch_flag is
			// set so we can allow the state machine to crouch after
			// the weapons have been put away
			if ( WeaponsOut() ) {
				Holster( qfalse );
				crouch_flag = qtrue;
				return qfalse;
			} else { // no weapons
				return qtrue;
			}
		} else { // No weapons out, or not on the ground, and moving down
			return qtrue;
		}
	}

	return qfalse;
}

qboolean Player::checkcanturn( Conditional &condition ) {
	float    yaw;
	Vector   oldang( v_angle );
	qboolean result;

	yaw = atof( condition.getParm( 1 ) );

	v_angle[YAW] = (int)( anglemod( v_angle[YAW] + yaw ) / 22.5f ) * 22.5f;
	SetViewAngles( v_angle );

	result = CheckMove( vec_zero );

	SetViewAngles( oldang );

	return result;
}

void Player::Loaded( void ) {
}

void Player::PlayerShowModel( Event *ev ) {
	Entity::showModel();
}

void Player::showModel( void ) {
	Entity::showModel();
}

void Player::FullStats( Event *ev ) {
	mana = max_mana;
	health = max_health;
}

void ActiveWeapon::Archive( Archiver &arc ) {
	arc.ArchiveSafePointer( &weapon );
	ArchiveEnum( hand, weaponhand_t );
}
