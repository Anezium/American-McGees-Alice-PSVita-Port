//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Base class for character AI.
//

#include "g_local.h"
#include "actor.h"
#include "behavior.h"
#include "game.h"
#include "characterstate.h"
#include "player.h"
#include "worldspawn.h"
#include "globalcmd.h"
#include "g_spawn.h"
#include "dialog.h"
#include "object.h"
#include "scriptslave.h"
#include "weaputils.h"
#include "eyestaff.h"
#include "health.h"
#include "gibs.h"

Container<Actor *> SleepList;
Container<Actor *> ActiveList;

#define TURN_SPEED		20

Event EV_Actor_AddBoundingBox
	(
	"addboundingbox",
	EV_DEFAULT,
	"svvs",
	"tagname minsize maxsize name",
	"Adds a bounding box to the actor that will pass on all the damage recieved to the main actor."
	);
Event EV_Actor_EyebeamAttack
	(
	"eyebeamattack",
	EV_DEFAULT,
	"s",
	"tag_name",
	"attach eyebeam attack to tag_name"
	);

template Entity &SafePtr<Entity>::operator*( void ) const;

Event EV_Actor_EyebeamStop
	(
	"eyebeamstop",
	EV_DEFAULT,
	NULL,
	NULL,
	"stop eyebeam attack"
	);

Event EV_Actor_EyebeamUpdate
	(
	"eyebeamupdate",
	EV_DEFAULT,
	NULL,
	NULL,
	"eyebeam update -- not for scripts"
	);

Event EV_Actor_SetBBoxDamage
	(
	"setbboxdamage",
	EV_DEFAULT,
	"sb",
	"name candamage",
	"Specify if a specific bounding box on an actor is damageable or not."
	);

Event EV_Actor_Sleep
	(
	"sleep",
	EV_DEFAULT,
	NULL,
	NULL,
	"Put the actor to sleep."
	);

Event EV_Actor_Wakeup
	(
	"wakeup",
	EV_DEFAULT,
	NULL,
	NULL,
	"Wake up the actor."
	);

Event EV_Actor_Fov
	(
	"fov",
	EV_CONSOLE,
	"f",
	"fov",
	"Sets the actor's field of view (fov)."
	);

Event EV_Actor_VisionDistance
	(
	"visiondistance",
	EV_DEFAULT,
	"f",
	"vision_distance",
	"Sets the distance the actor can see."
	);

Event EV_Actor_Start
	(
	"start",
	EV_DEFAULT,
	NULL,
	NULL,
	"Initializes the actor a little, it is not meant to be called from script."
	);

Event EV_Actor_Dead
	(
	"dead",
	EV_DEFAULT,
	NULL,
	NULL,
	"Does everything necessary when an actor dies, it is not meant to be called from script."
	);

Event EV_Actor_Friend
	(
	"friend",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor allied to the player."
	);

Event EV_Actor_Civilian
	(
	"civilian",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor nuetral to all, runs from danger."
	);

Event EV_Actor_Enemy
	(
	"enemy",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor an enemy to the player."
	);

Event EV_Actor_Monster
	(
	"monster",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor an enemy to player, civilians, and inanimate objects."
	);

Event EV_Actor_Animal
	(
	"animal",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor neutral to all."
	);

Event EV_Actor_Inanimate
	(
	"inanimate",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor an inanimate object."
	);

Event EV_Actor_SetEnemyType
	(
	"enemytype",
	EV_DEFAULT,
	"s",
	"enemytype",
	"Sets the name of this actor's enemy type."
	);

Event EV_Actor_Swim
	(
	"swim",
	EV_DEFAULT,
	NULL,
	NULL,
	"Specifies actor as being able to swim."
	);

Event EV_Actor_Fly
	(
	"fly",
	EV_DEFAULT,
	"B",
	"fly_bool",
	"Specifies actor as being able to fly (optional bool can turn fly on or off)."
	);

Event EV_Actor_NotLand
	(
	"noland",
	EV_DEFAULT,
	NULL,
	NULL,
	"Specifies actor as not being able to walk on land."
	);

Event EV_Actor_Thread
	(
	"thread",
	EV_DEFAULT,
	"s",
	"label",
	"Sets which thread to use for this actor."
	);

Event EV_Actor_EndThread
	(
	"endthread",
	EV_DEFAULT,
	NULL,
	NULL,
	"Ends the actors thread."
	);

Event EV_Actor_Statemap
	(
	"statemap",
	EV_DEFAULT,
	"sS",
	"statemap_name state_name",
	"Sets which statemap file to use and optionally what the first state to go to."
	);

Event EV_Actor_IfEnemyVisible
	(
	"ifenemyvisible",
	EV_DEFAULT,
	"SSSSSS",
	"token1 token2 token3 token4 token5 token6",
	"Process the following command if enemy is visible"
	);

Event EV_Actor_IfNear
	(
	"ifnear",
	EV_DEFAULT,
	"sfSSSSSS",
	"name distance token1 token2 token3 token4 token5 token6",
	"Process the following command if enemy is within specified distance"
	);

Event EV_Actor_CheckReload
	(
	"checkreload",
	EV_DEFAULT,
	NULL,
	NULL,
	"If the Ladybug needs to reload, and is out of view of the player, do the reload."
	);

Event EV_Actor_ForwardSpeed
	(
	"forwardspeed",
	EV_DEFAULT,
	"f",
	"forwardspeed",
	"Sets the actor's forward speed."
	);

Event EV_Actor_Idle
	(
	"idle",
	EV_DEFAULT,
	"S",
	"state_name",
	"Tells the actor to go into idle mode."
	);

Event EV_Actor_LookAt
	(
	"lookat",
	EV_DEFAULT,
	"e",
	"ent",
	"Specifies an entity to look at."
	);

Event EV_Actor_TurnTo
	(
	"turntoangle",
	EV_DEFAULT,
	"f",
	"direction",
	"Specifies the direction to look in."
	);

Event EV_Actor_HeadWatch
	(
	"headwatch",
	EV_DEFAULT,
	"eF",
	"entity_to_watch max_speed",
	"Actor watches the specified entity by turning his head."
	);

Event EV_Actor_ResetHead
	(
	"resethead",
	EV_DEFAULT,
	"F",
	"max_speed",
	"Actor resets its head back to looking forwards."
	);

Event EV_Actor_FinishedBehavior
	(
	"finishedbehavior",
	EV_DEFAULT,
	NULL,
	NULL,
	"Ends the current behavior, it is not meant to be called from script."
	);

Event EV_Actor_NotifyBehavior
	(
	"notifybehavior",
	EV_DEFAULT,
	NULL,
	NULL,
	"Notifies the current behavior of an event,it is not meant to be called from script."
	);

Event EV_Actor_RunToPathnode
	(
	"runto_pathnode",
	EV_DEFAULT,
	"sES",
	"pathnode_name ent_to_watch optional_animation",
	"Actor runs to specified path node"
	);

Event EV_Actor_RunToEntity
	(
	"runto_entity",
	EV_DEFAULT,
	"eES",
	"entity ent_to_watch optional_animation",
	"Actor runs to specified entity"
	);

Event EV_Actor_RunToPosition
	(
	"runto_position",
	EV_DEFAULT,
	"vES",
	"position ent_to_watch optional_animation",
	"Actor runs to specified entity"
	);

Event EV_Actor_WalkToPathnode
	(
	"walkto_pathnode",
	EV_DEFAULT,
	"sES",
	"pathnode ent_to_watch optional_animation",
	"Actor walks to specified path node"
	);

Event EV_Actor_WalkToEntity
	(
	"walkto_entity",
	EV_DEFAULT,
	"eES",
	"entity ent_to_watch optional_animation",
	"Actor walks to specified path node and watches the specified entity"
	);

Event EV_Actor_WalkToPosition
	(
	"walkto_position",
	EV_DEFAULT,
	"vES",
	"position ent_to_watch optional_animation",
	"Actor walks to specified path node and watches the specified entity"
	);

Event EV_Actor_WarpTo
	(
	"warpto",
	EV_DEFAULT,
	"s",
	"node_name",
	"Warps the actor to the specified node"
	);

Event EV_Actor_JumpTo
	(
	"jumpto",
	EV_DEFAULT,
	"SSSSSS",
	"token1 token2 token3 token4 token5 token6",
	"Actor jumps to specified path node"
	);

Event EV_Actor_PickupEnt
	(
	"pickupent",
	EV_DEFAULT,
	"es",
	"entity_to_pickup pickup_anim_name",
	"Makes actor pick up the specified entity"
	);

Event EV_Actor_ThrowEnt
	(
	"throwent",
	EV_DEFAULT,
	"s",
	"throw_anim_name",
	"Makes actor throw the entity in hands"
	);

Event EV_Actor_Anim
	(
	"anim",
	EV_DEFAULT,
	"s",
	"anim_name",
	"Starts the PlayAnim behavior."
	);

Event EV_Actor_FollowSpline
	(
	"followspline",
	EV_DEFAULT,
	"sSSSS",
	"pathname optional optional optional optional",
	"Makes the actor follow a spline path."
	);

Event EV_Actor_Attack
	(
	"attack",
	EV_DEFAULT,
	"e",
	"ent",
	"Makes the actor attack the specified entity."
	);

Event EV_Actor_AttackPlayer
	(
	"attackplayer",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes enemies of all the players."
	);

Event EV_Actor_ReserveNode
	(
	"reservenode",
	EV_DEFAULT,
	"vf",
	"pos time",
	"Reserves a path node for the specified amount of time."
	);

Event EV_Actor_ReleaseNode
	(
	"releasenode",
	EV_DEFAULT,
	"v",
	"pos",
	"Releases a path node from being reserved."
	);

Event EV_Actor_IfCanHideAt
	(
	"ifcanhideat",
	EV_DEFAULT,
	"vSSSSSS",
	"pos token1 token2 token3 token4 token5 token6",
	"Processes command if actor can hide at specified position."
	);

Event EV_Actor_IfEnemyWithin
	(
	"ifenemywithin",
	EV_DEFAULT,
	"fSSSSSS",
	"distance token1 token2 token3 token4 token5 token6",
	"Processes command if actor is within distance of its current enemy."
	);

Event EV_Actor_Remove
	(
	"remove_useless",
	EV_DEFAULT,
	NULL,
	NULL,
	"Removes a useless dead body from the game."
	);

Event EV_Actor_Melee
	(
	"melee",
	EV_DEFAULT,
	"FSSVFIF",
	"damage tag_name means_of_death attack_vector knockback use_pitch_to_enemy attack_min_height",
	"Makes the actor do a melee attack.\n  attack_vector = \"width length height\""
	);

Event EV_Actor_PainThreshold
	(
	"painthreshold",
	EV_DEFAULT,
	"f",
	"pain_threshold",
	"Sets the actor's pain threshold."
	);

Event EV_Actor_SetKillThread
	(
	"killthread",
	EV_DEFAULT,
	"s",
	"kill_thread",
	"Sets the actor's kill thread."
	);

Event EV_Actor_EyePositionOffset
	(
	"eyeoffset",
	EV_DEFAULT,
	"v",
	"eyeoffset",
	"Sets the actor's eye position."
	);

Event EV_Actor_DeathFade
	(
	"deathfade",
	EV_DEFAULT,
	"F",
	"time",
	"Makes the actor fade when dead (optionally set time til fade)."
	);

Event EV_Actor_DeathShrink
	(
	"deathshrink",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor shrink when dead."
	);

Event EV_Actor_DeathSink
	(
	"deathsink",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor sink into the ground when dead."
	);

Event EV_Actor_StaySolid
	(
	"staysolid",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor stay solid after death."
	);

Event EV_Actor_NoChatter
	(
	"nochatter",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor not chatter."
	);

Event EV_Actor_TurnSpeed
	(
	"turnspeed",
	EV_DEFAULT,
	"f",
	"turnspeed",
	"Sets the actor's turnspeed."
	);

Event EV_Actor_WatchOffset
	(
	"watchoffset",
	EV_DEFAULT,
	"v",
	"offset",
	"Sets the actor's watch offset."
	);

Event EV_Actor_WatchEnemy
	(
	"watchenemy",
	EV_DEFAULT,
	"B",
	"yes_no",
	"Sets the actor to adjust their head to watch the current enemy at all times."
	);

Event EV_Actor_SetEnemy
	(
	"setenemy",
	EV_DEFAULT,
	"e",
	"ihateyou",
	"Sets the actor's currentEnemy in script, does not turn on AI."
	);

Event EV_Actor_SetProjAccuracy
	(
	"proj_accuracy",
	EV_DEFAULT,
	"f",
	"accuracy",
	"Sets the actor's Projectile aiming accuracy( 0.0 - 1.0 ), 1.0 is perfect and default."
	);

Event EV_Actor_SetProjLeadingAccuracy
	(
	"proj_leading_accuracy",
	EV_DEFAULT,
	"f",
	"accuracy",
	"Sets the actor's Projectile leading accuracy( 0.0 - 1.0 ), 0.0 is NONE and default."
	);

Event EV_Actor_SetPostThink
	(
	"setpostthink",
	EV_DEFAULT,
	"b",
	"on_off",
	"Set the FL_POSTTHINK flag for this actor."
	);

Event EV_Actor_SetStealthy
	(
	"stealthy",
	EV_DEFAULT,
	"b",
	"on_off",
	"Set the stealthy flag for this actor."
	);

Event EV_Anim_Done
	(
	"anim_done",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when the actor's animation is done, it is not meant to be called from script."
	);

Event EV_Actor_ProjAttack
	(
	"proj",
	EV_DEFAULT,
	"ssIBFF",
	"tag_name projectile_name number_of_tags arc_bool speed offset",
	"Fires a projectile from the actor towards the current enemy."
	);

Event EV_Actor_Q2ProjAttack
	(
	"q2_proj",
	EV_DEFAULT,
	"ssIBFF",
	"tag_name projectile_name number_of_tags arc_bool speed offset",
	"Fires a projectile from the actor towards the current enemy."
	);

Event EV_Actor_BulletAttack
	(
	"bullet",
	EV_DEFAULT,
	"sB",
	"tag_name use_current_pitch",
	"Fires a bullet from the actor from the specified tag towards the current enemy."
	);

Event EV_Actor_BeamAttack
	(
	"beamattack",
	EV_DEFAULT,
	"sffifSIFFSS",
	"tag_name damage life tracking range beamshader nseg beamlife scale interceptmodel meansofdeath",
	"Fires a beam from the actor towards the current enemy."
	);

Event EV_Actor_Active
	(
	"active",
	EV_DEFAULT,
	"i",
	"active_flag",
	"Specifies whether the actor's is active or not."
	);

Event EV_Actor_SpawnGib
	(
	"spawngib",
	EV_DEFAULT,
	"vffsssSSSSSSSS",
	"offset final_pitch width cap_name gib_animation surface_name1 surface_name2 surface_name3 surface_name4 surface_name5 surface_name6 surface_name7 surface_name8 surface_name9",
	"Spawns a body part."
	);

Event EV_Actor_SpawnGibAtTag
	(
	"spawngibattag",
	EV_DEFAULT,
	"sffssSSSSSSSS",
	"tag_name final_pitch width cap_name surface_name1 surface_name2 surface_name3 surface_name4 surface_name5 surface_name6 surface_name7 surface_name8 surface_name9",
	"Spawns a body part."
	);

Event EV_Actor_SpawnNamedGib
	(
	"spawnnamedgib",
	EV_DEFAULT,
	"ssff",
	"gib_name tag_name final_pitch width",
	"Spawns a body named gib."
	);

Event EV_Actor_SpawnBlood
	(
	"spawnblood",
	EV_DEFAULT,
	"ssB",
	"blood_name tag_name use_last_spawn_result",
	"Spawns blood at the specified tag."
	);

Event EV_Actor_AIOn
	(
	"ai_on",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turns the AI on for this actor."
	);

Event EV_Actor_AIOff
	(
	"ai_off",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turns the AI off for this actor."
	);

Event EV_Actor_AIDeaf
	(
	"ai_deaf",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor ignore sounds."
	);

Event EV_Actor_AIDumb
	(
	"ai_dumb",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor ignore sounds and sight."
	);

Event EV_Actor_Deaf
	(
	"deaf",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor permanently deaf (will always ignore sounds)."
	);

Event EV_Actor_Blind
	(
	"blind",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor permanently blind (will never try to see)."
	);

Event EV_Actor_SetIdleThread
	(
	"setidlethread",
	EV_DEFAULT,
	"s",
	"thread",
	"Sets the thread that will be run if this actor gets back to the idle state again."
	);

Event EV_Actor_SetMaxInactiveTime
	(
	"max_inactive_time",
	EV_DEFAULT,
	"f",
	"max_inactive_time",
	"Sets the maximum amount of time an actor will stay idle before going to sleep.\nAlso sepecifies the maximum amount of time an actor will keep looking for an\nenemy that the actor can no longer see."
	);

Event EV_ActorRegisterParts
	(
	"register_parts",
	EV_DEFAULT,
	"ei",
	"entity forward",
	"Registers the passed in part as another part of this actor and specifies\nwhether or not to forward this message to the other parts."
	);

Event EV_ActorRegisterSelf
	(
	"register_self",
	EV_DEFAULT,
	NULL,
	NULL,
	"Starts registration process for multi-entity actors"
	);

Event EV_ActorName
	(
	"name",
	EV_DEFAULT,
	"s",
	"name",
	"Specifies the name of this actor type."
	);

Event EV_ActorPartName
	(
	"part_name",
	EV_DEFAULT,
	"s",
	"part_name",
	"Specifies the name of this part (implying that this is a multi-part creature."
	);

Event EV_ActorSetLeader
	(
	"followLeader",
	EV_DEFAULT,
	"effS",
	"leader mindistance maxdistance animname",
	"Specify the entity to follow when walking in formation."
	);

Event EV_ActorSetupTriggerField
	(
	"trigger_field",
	EV_DEFAULT,
	"vv",
	"min max",
	"Specifies to create a trigger field around the actor of the specified size."
	);

Event EV_ActorTriggerTouched
	(
	"trigger_touched",
	EV_DEFAULT,
	"e",
	"ent",
	"Notifies the actor that its trigger field has been touched."
	);

Event EV_ActorOnlyShootable
	(
	"only_shootable",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor solid only to projectiles."
	);

Event EV_ActorIncomingProjectile
	(
	"incoming_proj",
	EV_DEFAULT,
	"e",
	"ent",
	"Notifies the actor of an incoming projectile."
	);

Event EV_ActorSpawnActor
	(
	"spawnactor",
	EV_DEFAULT,
	"ssibffFF",
	"model_name tag_name how_many attack width height spawn_offset spawn_velocity",
	"Spawns the specified number of actors."
	);

Event EV_ActorSpawnActorAtLocation
	(
	"spawnactoratlocation",
	EV_DEFAULT,
	"ssibff",
	"model_name pathnode_name how_many_path_nodes attack width height",
	"Spawns the specified actor at the specified pathnode."
	);

Event EV_Actor_AddDialog
	(
	"dialog",
	EV_DEFAULT,
	"sSSSSSS",
	"alias token1 token2 token3 token4 token5 token6",
	"Add a dialog to this sentient."
	);

Event EV_Actor_DialogDone
	(
	"dialogdone",
	EV_DEFAULT,
	NULL,
	NULL,
	"Called when the sentient's dialog is done, it is not meant to be called from script."
	);

Event EV_Actor_PlayDialog
	(
	"playdialog",
	EV_DEFAULT,
	"SSE",
	"sound_file state_name user",
	"Plays a dialog."
	);

Event EV_Actor_StopDialog
	(
	"stopdialog",
	EV_DEFAULT,
	NULL,
	NULL,
	"Stops the actor's dialog."
	);

Event EV_Actor_SetMaxMouthAngle
	(
	"maxmouthangle",
	EV_DEFAULT,
	"f",
	"max_mouth_angle",
	"Sets the max mouth angle."
	);

Event EV_Actor_AllowTalk
	(
	"allowtalk",
	EV_DEFAULT,
	"i",
	"allow_bool",
	"Sets whether or not the actor will bother to talk to the player."
	);

Event EV_Actor_AllowHangBack
	(
	"allowhangback",
	EV_DEFAULT,
	"i",
	"allow_bool",
	"Sets whether or not the actor will bother to hang back."
	);

Event EV_Actor_SolidMask
	(
	"solidmask",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor use a solid mask."
	);

Event EV_Actor_NotSolidMask
	(
	"notsolidmask",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor use a nonsolid mask."
	);

Event EV_Actor_NoMask
	(
	"nomask",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor use a mask of 0."
	);

Event EV_Actor_SetMask
	(
	"setmask",
	EV_DEFAULT,
	"s",
	"mask_name",
	"Sets the actor's mask to the specified mask."
	);

Event EV_Actor_Pickup
	(
	"actor_pickup",
	EV_DEFAULT,
	"s",
	"tag_name",
	"Makes the actor pickup current pickup_ent (should only be called from a tiki)."
	);

Event EV_Actor_Throw
	(
	"actor_throw",
	EV_DEFAULT,
	"s",
	"tag_name",
	"Makes the actor throw whatever is in its hand (should only be called from a tiki)."
	);

Event EV_Actor_DamageOnceStart
	(
	"damage_once_start",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor only do melee damage at most once during this attack."
	);

Event EV_Actor_DamageOnceStop
	(
	"damage_once_stop",
	EV_DEFAULT,
	NULL,
	NULL,
	"Specifies that the actor is done with the damage once event."
	);

Event EV_Actor_GetNearestEnemy
	(
	"getnearestenemy",
	EV_DEFAULT,
	NULL,
	NULL,
	"Sets currentEnemy to the nearest enemy."
	);

Event EV_Actor_GetRandomEnemy
	(
	"getrandomenemy",
	EV_DEFAULT,
	"f",
	"range",
	"Sets currentEnemy to a random enemy in range."
	);

Event EV_Actor_DamageEnemy
	(
	"damageenemy",
	EV_DEFAULT,
	"fS",
	"damage tagname",
	"Damages the current enemy by the specified amount."
	);

Event EV_Actor_TurnTowardsEnemy
	(
	"turntowardsenemy",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turns the actor towards the current enemy."
	);

Event EV_Actor_Suicide
	(
	"suicide",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor commit suicide."
	);

Event EV_Actor_GotoNextStage
	(
	"gotonextstage",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor goto his next stage."
	);

Event EV_Actor_GotoPrevStage
	(
	"gotoprevstage",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor goto his previous stage."
	);

Event EV_Actor_GotoStage
	(
	"gotostage",
	EV_DEFAULT,
	"i",
	"stage_number",
	"Makes the actor goto the specified stage."
	);

Event EV_Actor_NotifyOthersAtDeath
	(
	"notifyothersatdeath",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor notify other actors of the same type when killed."
	);

Event EV_Actor_SetBounceOff
	(
	"bounceoff",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes projectiles bounce off of actor (if they can't damage actor)."
	);

Event EV_Actor_SetHaveThing
	(
	"havething",
	EV_DEFAULT,
	"ib",
	"thing_number have_bool",
	"Sets whether or not the actor has this thing number."
	);

Event EV_Actor_SetUseGravity
	(
	"usegravity",
	EV_DEFAULT,
	"b",
	"use_gravity",
	"Tells the actor whether or not to use gravity for this animation."
	);

Event EV_Actor_SetDeathSize
	(
	"deathsize",
	EV_DEFAULT,
	"vv",
	"min max",
	"Sets the actors new size for death."
	);

Event EV_Actor_Fade
	(
	"actorfade",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor fade out."
	);

Event EV_Actor_AttackMode
	(
	"attackmode",
	EV_DEFAULT,
	"b",
	"attack_bool",
	"Makes the actor go directly into attacking the player if bool is true."
	);

Event EV_Actor_AddHealth
	(
	"addhealth",
	EV_DEFAULT,
	"ff",
	"health_to_add maxhealth",
	"Adds health to the actor."
	);

Event EV_Actor_SetMaxGibs
	(
	"maxgibs",
	EV_DEFAULT,
	"i",
	"max_number_of_gibs",
	"Sets the maximum amount of generic gibs this actor will spawn when hit."
	);

Event EV_Actor_DialogValidate
	(
	"dialog_validate",
	EV_DEFAULT,
	"s",
	"alias",
	"Sets a dialog group as valid"
	);

Event EV_Actor_DialogInvalidate
	(
	"dialog_invalidate",
	EV_DEFAULT,
	"s",
	"alias",
	"Sets a dialog group as valid"
	);

Event EV_Actor_GivePlayerItem
	(
	"give_player",
	EV_DEFAULT,
	"s",
	"animname",
	"Gives the player the specified item."
	);

Event EV_Actor_Freeze
	(
	"freeze",
	EV_DEFAULT,
	"i",
	"freezetoggle",
	"freeze (add frozen character secondary shader) a given entity"
	);

Event EV_Actor_SyncEnemy
	(
	"syncenemy",
	EV_DEFAULT,
	NULL,
	NULL,
	"Set the actor's weapon animation"
	);

Event EV_Actor_BounceOff
	(
	"bounceoffevent",
	EV_DEFAULT,
	"vV",
	"object_origin orientation",
	"Lets the actor know something just bounces off of it."
	);

Event EV_Actor_SetBounceOffEffect
	(
	"bounceoffeffect",
	EV_DEFAULT,
	"s",
	"bounce_off_effect_name",
	"Sets the name of the effect to play when something bounces off the actor."
	);

Event EV_Actor_AddSpawnItem
	(
	"spawnitem",
	EV_DEFAULT,
	"s",
	"spawn_item_name",
	"Adds this names item to what will be spawned when this actor is killed."
	);

Event EV_Actor_SetSpawnChance
	(
	"spawnchance",
	EV_DEFAULT,
	"f",
	"spawn_chance",
	"Sets the chance that this actor will spawn something when killed."
	);

Event EV_Actor_ClearSpawnItems
	(
	"clearspawnitems",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clears the list of items to spawn when this actor is killed."
	);

Event EV_Actor_SetAllowFall
	(
	"allowfall",
	EV_DEFAULT,
	"B",
	"allow_fall_bool",
	"Makes the actor ignore falls when trying to move."
	);

Event EV_Actor_SetCanBeFinishedBy
	(
	"canbefinishedby",
	EV_DEFAULT,
	"sSSSSS",
	"mod1 mod2 mod3 mod4 mod5 mod6",
	"Adds to the can be finished by list for this actor."
	);

Event EV_Actor_SetFeetWidth
	(
	"feetwidth",
	EV_DEFAULT,
	"f",
	"feet_width",
	"Sets the width of the feet for this actor if different than the bounding box size."
	);

Event EV_Actor_SetCanWalkOnOthers
	(
	"canwalkonothers",
	EV_DEFAULT,
	NULL,
	NULL,
	"Allows the actor to walk on top of others."
	);

Event EV_Actor_Push
	(
	"push",
	EV_DEFAULT,
	"v",
	"dir",
	"Pushes the actor in the specified direction."
	);

Event EV_Actor_Pushable
	(
	"pushable",
	EV_DEFAULT,
	NULL,
	NULL,
	"Sets whether or not an actor can be pushed out of the way."
	);

Event EV_Actor_ChargeWater
	(
	"chargewater",
	EV_DEFAULT,
	"ff",
	"damage range",
	"Does a charge water attack."
	);

Event EV_Actor_SendCommand
	(
	"sendcommand",
	EV_DEFAULT,
	"ss",
	"command part_name",
	"Sends a command to another one of its parts."
	);

Event EV_Actor_SetAttackableByActors
	(
	"attackablebyactors",
	EV_DEFAULT,
	"b",
	"attackable_by_actors",
	"Sets whether or not this actor is allowed to be attacked by other actors."
	);

Event EV_Actor_SetAttackActors
	(
	"attackactors",
	EV_DEFAULT,
	NULL,
	NULL,
	"Sets this actor to attack other actors."
	);

Event EV_Actor_SetTargetable
	(
	"targetable",
	EV_DEFAULT,
	"b",
	"should_target",
	"Sets whether or not this actor should be targetable by the player."
	);

Event EV_Actor_ChangeType
	(
	"changetype",
	EV_DEFAULT,
	"s",
	"new_model_name",
	"Changes the actor to the specified new type of actor."
	);

Event EV_Actor_IgnoreMonsterClip
	(
	"ignoremonsterclip",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor ignore monster clip brushes."
	);

Event EV_Actor_MinimumMeleeHeight
	(
	"minmeleeheight",
	EV_DEFAULT,
	"f",
	"minimum_height",
	"Sets the minimum height a melee attack has to be to hurt the actor."
	);

Event EV_Actor_SetDamageAngles
	(
	"damageangles",
	EV_DEFAULT,
	"f",
	"damage_angles",
	"Sets the the angles where the actor can be hurt (like fov)."
	);

Event EV_Actor_Immortal
	(
	"immortal",
	EV_DEFAULT,
	"b",
	"immortal_bool",
	"Sets whether or not the actor is immortal or not."
	);

Event EV_Actor_HeadTwitch
	(
	"headtwitch",
	EV_DEFAULT,
	"B",
	"end",
	"Makes the actors head twitch a little(used while talking)."
	);

Event EV_Actor_HeadTwitchEveryFrame
	(
	"headtwitcheveryframe",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actors head twitch a little(used while talking)."
	);

Event EV_Actor_SetDieCompletely
	(
	"diecompletely",
	EV_DEFAULT,
	"b",
	"die_bool",
	"Sets whether or not the actor dies completely (if he doesn't he mostly just  runs his kill_thread)."
	);

Event EV_Actor_SetBleedAfterDeath
	(
	"bleed_after_death",
	EV_DEFAULT,
	"b",
	"bleed_bool",
	"Sets whether or not the actor will bleed after dying."
	);

Event EV_Actor_IgnorePlacementWarning
	(
	"ignore_placement_warning",
	EV_DEFAULT,
	"s",
	"warning_string",
	"Makes the specified placement warning not get printed for this actor."
	);

Event EV_Actor_SetIdleStateName
	(
	"set_idle_state_name",
	EV_DEFAULT,
	"s",
	"new_idle_state_name",
	"Sets the actor's new idle state name."
	);

Event EV_Actor_SetNotAllowedToKill
	(
	"not_allowed_to_kill",
	EV_DEFAULT,
	NULL,
	NULL,
	"Player fails the level if he kills an actor with this set."
	);

Event EV_Actor_TouchTriggers
	(
	"touchtriggers",
	EV_DEFAULT,
	"b",
	"touch_triggers_bool",
	"Sets whether or not this actor can touch triggers or not."
	);

Event EV_Actor_IgnoreWater
	(
	"ignorewater",
	EV_DEFAULT,
	"b",
	"ignore_water_bool",
	"Sets whether or not this actor will ignore water when moving."
	);

Event EV_Actor_NeverIgnoreSounds
	(
	"neverignoresounds",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor always listen to sounds even if it already has an enemy."
	);

Event EV_Actor_SimplePathfinding
	(
	"simplepathfinding",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor use simplier path finding."
	);

Event EV_Actor_NoPainSounds
	(
	"nopainsounds",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the actor not broadcast sounds (AI stimuli) when taking pain or killed."
	);

Event EV_Actor_IncrementNumSpawns
	(
	"incrementnumspawns",
	EV_DEFAULT,
	NULL,
	NULL,
	"Increments the number of spawns this actor has."
	);

Event EV_Actor_DecrementNumSpawns
	(
	"decrementnumspawns",
	EV_DEFAULT,
	NULL,
	NULL,
	"Decrements the number of spawns this actor has."
	);

Event EV_Actor_SetWaterLevel
	(
	"waterlevel",
	EV_DEFAULT,
	"f",
	"waterlevel",
	"Sets the actor's water level."
	);

Event EV_Actor_UpdateBossHealth
	(
	"updatebosshealth",
	EV_DEFAULT,
	"f",
	"waterlevel",
	"Tells the actor to update the bosshealth cvar each time it thinks."
	);

Event EV_Actor_SetMaxBossHealth
	(
	"maxbosshealth",
	EV_DEFAULT,
	"f",
	"max_boss_health",
	"Sets the actor's max boss health."
	);

Event EV_Actor_IgnorePainFromActors
	(
	"ignorepainfromactors",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes this actor ignore pain from other actors."
	);

Event EV_Actor_DamageAllowed
	(
	"damageallowed",
	EV_DEFAULT,
	"b",
	"damage_allowed",
	"Turns melee damage on and off."
	);

Event EV_Actor_AlwaysGiveWater
	(
	"alwaysgivewater",
	EV_DEFAULT,
	"b",
	"give_water",
	"Turns the always give water bool on off (gives water from soul sucker weapon)."
	);

Event EV_Actor_TossPlayer
	(
	"tossplayer",
	EV_DEFAULT,
	"v",
	"throwvelocity",
	"Detaches the player from the enemy."
	);

Event EV_Actor_LetGo
	(
	"letgo",
	EV_DEFAULT,
	NULL,
	NULL,
	"Set player isGrabbed to false, so player can transition out of HELD state."
	);

Event EV_Actor_RadiusAttack
	(
	"radiusattack",
	EV_DEFAULT,
	"ff",
	"radius damage",
	"Damages all other actors within the radius specified, like an explosion"
	);

Event EV_Actor_SawEnemy
	(
	"sawenemy",
	EV_DEFAULT,
	NULL,
	NULL,
	"Updates the enemy sight time so that the AI doesn't clear out the enemy."
	);

CLASS_DECLARATION( Sentient, Actor, "monster_generic" ) {
	{ &EV_Activate, &Actor::ActivateEvent },
	{ &EV_Use, &Actor::UseEvent },
	{ &EV_Touch, &Actor::Touch },
	{ &EV_Actor_AddBoundingBox, &Actor::AddBoundingBox },
	{ &EV_Actor_SetBBoxDamage, &Actor::SetBBoxDamage },
	{ &EV_Actor_EyebeamAttack, &Actor::EyebeamAttack },
	{ &EV_Actor_EyebeamStop, &Actor::EyebeamStop },
	{ &EV_Actor_EyebeamUpdate, &Actor::EyebeamUpdate },
	{ &EV_Actor_Sleep, &Actor::Sleep },
	{ &EV_Actor_Wakeup, &Actor::Wakeup },
	{ &EV_Actor_Start, &Actor::Start },
	{ &EV_Pain, &Actor::Pain },
	{ &EV_Killed, &Actor::Killed },
	{ &EV_Actor_Dead, &Actor::Dead },
	{ &EV_Actor_Suicide, &Actor::Suicide },
	{ &EV_Actor_ForwardSpeed, &Actor::ForwardSpeedEvent },
	{ &EV_Actor_Fov, &Actor::SetFov },
	{ &EV_Actor_VisionDistance, &Actor::SetVisionDistance },
	{ &EV_Actor_Friend, &Actor::FriendEvent },
	{ &EV_Actor_Civilian, &Actor::CivilianEvent },
	{ &EV_Actor_Enemy, &Actor::EnemyEvent },
	{ &EV_Actor_Monster, &Actor::MonsterEvent },
	{ &EV_Actor_Animal, &Actor::AnimalEvent },
	{ &EV_Actor_Inanimate, &Actor::InanimateEvent },
	{ &EV_Actor_SetEnemyType, &Actor::SetEnemyType },
	{ &EV_Actor_Swim, &Actor::SwimEvent },
	{ &EV_Actor_Fly, &Actor::FlyEvent },
	{ &EV_Actor_NotLand, &Actor::NotLandEvent },
	{ &EV_Actor_Thread, &Actor::SetThread },
	{ &EV_Actor_EndThread, &Actor::EndThread },
	{ &EV_Actor_Statemap, &Actor::LoadStateMap },
	{ &EV_Actor_IfEnemyVisible, &Actor::IfEnemyVisibleEvent },
	{ &EV_Actor_IfNear, &Actor::IfNearEvent },
	{ &EV_Actor_Idle, &Actor::IdleEvent },
	{ &EV_Actor_LookAt, &Actor::LookAt },
	{ &EV_Actor_TurnTo, &Actor::TurnToEvent },
	{ &EV_Actor_HeadWatch, &Actor::HeadWatchEvent },
	{ &EV_Actor_ResetHead, &Actor::ResetHeadEvent },
	{ &EV_Actor_FinishedBehavior, &Actor::FinishedBehavior },
	{ &EV_Actor_NotifyBehavior, &Actor::NotifyBehavior },
	{ &EV_Actor_RunToPathnode, &Actor::RunTo },
	{ &EV_Actor_RunToEntity, &Actor::RunTo },
	{ &EV_Actor_RunToPosition, &Actor::RunTo },
	{ &EV_Actor_WalkToPathnode, &Actor::WalkWatch },
	{ &EV_Actor_WalkToEntity, &Actor::WalkWatch },
	{ &EV_Actor_WalkToPosition, &Actor::WalkWatch },
	{ &EV_Actor_JumpTo, &Actor::JumpToEvent },
	{ &EV_Actor_WarpTo, &Actor::WarpTo },
	{ &EV_Actor_Anim, &Actor::Anim },
	{ &EV_Actor_FollowSpline, &Actor::FollowSplineEvent },
	{ &EV_Actor_Attack, &Actor::AttackEntity },
	{ &EV_Actor_AttackPlayer, &Actor::AttackPlayer },
	{ &EV_Actor_Remove, &Actor::RemoveUselessBody },
	{ &EV_Actor_ReserveNode, &Actor::ReserveNodeEvent },
	{ &EV_Actor_ReleaseNode, &Actor::ReleaseNodeEvent },
	{ &EV_Actor_IfCanHideAt, &Actor::IfCanHideAtEvent },
	{ &EV_Actor_IfEnemyWithin, &Actor::IfEnemyWithinEvent },
	{ &EV_HeardSound, &Actor::HeardSound },
	{ &EV_Actor_Melee, &Actor::MeleeEvent },
	{ &EV_Actor_PainThreshold, &Actor::SetPainThresholdEvent },
	{ &EV_Actor_SetKillThread, &Actor::SetKillThreadEvent },
	{ &EV_SetHealth, &Actor::SetHealth },
	{ &EV_Actor_AddHealth, &Actor::AddHealth },
	{ &EV_Actor_EyePositionOffset, &Actor::EyeOffset },
	{ &EV_Actor_DeathFade, &Actor::DeathFadeEvent },
	{ &EV_Actor_DeathShrink, &Actor::DeathShrinkEvent },
	{ &EV_Actor_DeathSink, &Actor::DeathShrinkEvent },
	{ &EV_Actor_StaySolid, &Actor::StaySolidEvent },
	{ &EV_Actor_NoChatter, &Actor::NoChatterEvent },
	{ &EV_Actor_TurnSpeed, &Actor::SetTurnSpeed },
	{ &EV_Actor_WatchOffset, &Actor::SetWatchOffset },
	{ &EV_Actor_WatchEnemy, &Actor::SetWatchEnemy },
	{ &EV_Actor_SetEnemy, &Actor::SetEnemy },
	{ &EV_Actor_SetProjAccuracy, &Actor::SetProjAccuracy },
	{ &EV_Actor_SetProjLeadingAccuracy, &Actor::SetProjLeadingAccuracy },
	{ &EV_Actor_SetPostThink, &Actor::SetPostThink },
	{ &EV_Actor_SetStealthy, &Actor::SetStealth },
	{ &EV_ScriptThread_Goto, &Actor::GotoEvent },
	{ &EV_Actor_SetMaxInactiveTime, &Actor::SetMaxInactiveTime },
	{ &EV_Anim_Done, &Actor::AnimDone },
	{ &EV_Actor_ProjAttack, &Actor::FireProjectile },
	{ &EV_Actor_Q2ProjAttack, &Actor::Q2FireProjectile },
	{ &EV_Actor_BulletAttack, &Actor::FireBullet },
	{ &EV_Actor_BeamAttack, &Actor::FireBeam },
	{ &EV_Actor_Active, &Actor::Active },
	{ &EV_Actor_SpawnGib, &Actor::SpawnGib },
	{ &EV_Actor_SpawnGibAtTag, &Actor::SpawnGibAtTag },
	{ &EV_Actor_SpawnNamedGib, &Actor::SpawnNamedGib },
	{ &EV_Actor_SpawnBlood, &Actor::SpawnBlood },
	{ &EV_Actor_SetMaxGibs, &Actor::SetMaxGibs },
	{ &EV_Actor_AIOn, &Actor::TurnAIOn },
	{ &EV_Actor_AIOff, &Actor::TurnAIOff },
	{ &EV_Actor_AIDeaf, &Actor::Deaf },
	{ &EV_Actor_Deaf, &Actor::PermanentDeaf },
	{ &EV_Actor_Blind, &Actor::PermanentBlind },
	{ &EV_Actor_AIDumb, &Actor::Dumb },
	{ &EV_Actor_SetIdleThread, &Actor::SetIdleThread },
	{ &EV_ActorRegisterParts, &Actor::RegisterParts },
	{ &EV_ActorRegisterSelf, &Actor::RegisterSelf },
	{ &EV_ActorName, &Actor::Name },
	{ &EV_ActorPartName, &Actor::PartName },
	{ &EV_Actor_SendCommand, &Actor::SendCommand },
	{ &EV_ActorSetLeader, &Actor::SetLeader },
	{ &EV_ActorSetupTriggerField, &Actor::SetupTriggerField },
	{ &EV_ActorTriggerTouched, &Actor::TriggerTouched },
	{ &EV_ActorOnlyShootable, &Actor::OnlyShootable },
	{ &EV_ActorIncomingProjectile, &Actor::IncomingProjectile },
	{ &EV_ActorSpawnActor, &Actor::SpawnActorAtTag },
	{ &EV_ActorSpawnActorAtLocation, &Actor::SpawnActorAtLocation },
	{ &EV_Actor_AddDialog, &Actor::AddDialog },
	{ &EV_Actor_DialogDone, &Actor::DialogDone },
	{ &EV_Actor_PlayDialog, &Actor::PlayDialog },
	{ &EV_Actor_StopDialog, &Actor::StopDialog },
	{ &EV_Sentient_SetMouthAngle, &Actor::SetMouthAngle },
	{ &EV_Actor_SetMaxMouthAngle, &Actor::SetMaxMouthAngle },
	{ &EV_Actor_AllowTalk, &Actor::AllowTalk },
	{ &EV_Actor_AllowHangBack, &Actor::AllowHangBack },
	{ &EV_Actor_SolidMask, &Actor::SolidMask },
	{ &EV_Actor_IgnoreMonsterClip, &Actor::IgnoreMonsterClip },
	{ &EV_Actor_NotSolidMask, &Actor::NotSolidMask },
	{ &EV_Actor_NoMask, &Actor::NoMask },
	{ &EV_Actor_SetMask, &Actor::SetMask },
	{ &EV_Actor_PickupEnt, &Actor::PickupEnt },
	{ &EV_Actor_ThrowEnt, &Actor::ThrowEnt },
	{ &EV_Actor_Pickup, &Actor::Pickup },
	{ &EV_Actor_Throw, &Actor::Throw },
	{ &EV_Actor_DamageOnceStart, &Actor::DamageOnceStart },
	{ &EV_Actor_DamageOnceStop, &Actor::DamageOnceStop },
	{ &EV_Actor_GetNearestEnemy, &Actor::GetNearestEnemy },
	{ &EV_Actor_GetRandomEnemy, &Actor::GetRandomEnemy },
	{ &EV_Actor_DamageEnemy, &Actor::DamageEnemy },
	{ &EV_Actor_TurnTowardsEnemy, &Actor::TurnTowardsEnemy },
	{ &EV_Actor_GotoNextStage, &Actor::GotoNextStage },
	{ &EV_Actor_GotoPrevStage, &Actor::GotoPrevStage },
	{ &EV_Actor_GotoStage, &Actor::GotoStage },
	{ &EV_Actor_NotifyOthersAtDeath, &Actor::NotifyOthersAtDeath },
	{ &EV_Actor_SetBounceOff, &Actor::SetBounceOff },
	{ &EV_Actor_BounceOff, &Actor::BounceOffEvent },
	{ &EV_Actor_SetBounceOffEffect, &Actor::SetBounceOffEffect },
	{ &EV_Actor_SetHaveThing, &Actor::SetHaveThing },
	{ &EV_Actor_SetUseGravity, &Actor::SetUseGravity },
	{ &EV_Actor_SetAllowFall, &Actor::SetAllowFall },
	{ &EV_Actor_SetDeathSize, &Actor::SetDeathSize },
	{ &EV_Actor_Fade, &Actor::FadeEvent },
	{ &EV_Actor_AttackMode, &Actor::AttackModeEvent },
	{ &EV_Stun, &Actor::StunEvent },
	{ &EV_Actor_AddSpawnItem, &Actor::AddSpawnItem },
	{ &EV_Actor_SetSpawnChance, &Actor::SetSpawnChance },
	{ &EV_Actor_ClearSpawnItems, &Actor::ClearSpawnItems },
	{ &EV_Actor_SetCanBeFinishedBy, &Actor::SetCanBeFinishedBy },
	{ &EV_Actor_SetFeetWidth, &Actor::SetFeetWidth },
	{ &EV_Actor_SetCanWalkOnOthers, &Actor::SetCanWalkOnOthers },
	{ &EV_Actor_Push, &Actor::Push },
	{ &EV_Actor_Pushable, &Actor::Pushable },
	{ &EV_Actor_ChargeWater, &Actor::ChargeWater },
	{ &EV_Actor_SetAttackableByActors, &Actor::SetAttackableByActors },
	{ &EV_Actor_SetAttackActors, &Actor::SetAttackActors },
	{ &EV_Actor_SetTargetable, &Actor::SetTargetable },
	{ &EV_Actor_ChangeType, &Actor::ChangeType },
	{ &EV_Actor_MinimumMeleeHeight, &Actor::MinimumMeleeHeight },
	{ &EV_Actor_SetDamageAngles, &Actor::SetDamageAngles },
	{ &EV_Actor_Immortal, &Actor::SetImmortal },
	{ &EV_Actor_HeadTwitch, &Actor::HeadTwitch },
	{ &EV_Actor_HeadTwitchEveryFrame, &Actor::HeadTwitchEveryFrame },
	{ &EV_Actor_SetDieCompletely, &Actor::SetDieCompletely },
	{ &EV_Actor_SetBleedAfterDeath, &Actor::SetBleedAfterDeath },
	{ &EV_Actor_IgnorePlacementWarning, &Actor::IgnorePlacementWarning },
	{ &EV_Actor_SetIdleStateName, &Actor::SetIdleStateName },
	{ &EV_Actor_SetNotAllowedToKill, &Actor::SetNotAllowedToKill },
	{ &EV_Actor_TouchTriggers, &Actor::TouchTriggers },
	{ &EV_Actor_IgnoreWater, &Actor::IgnoreWater },
	{ &EV_Actor_NeverIgnoreSounds, &Actor::NeverIgnoreSounds },
	{ &EV_Actor_SimplePathfinding, &Actor::SimplePathfinding },
	{ &EV_Actor_NoPainSounds, &Actor::NoPainSounds },
	{ &EV_Actor_IncrementNumSpawns, &Actor::IncrementNumSpawns },
	{ &EV_Actor_DecrementNumSpawns, &Actor::DecrementNumSpawns },
	{ &EV_Actor_SetWaterLevel, &Actor::SetWaterLevel },
	{ &EV_Actor_UpdateBossHealth, &Actor::UpdateBossHealth },
	{ &EV_Actor_SetMaxBossHealth, &Actor::SetMaxBossHealth },
	{ &EV_Actor_IgnorePainFromActors, &Actor::IgnorePainFromActors },
	{ &EV_Actor_DamageAllowed, &Actor::DamageAllowed },
	{ &EV_Actor_AlwaysGiveWater, &Actor::AlwaysGiveWater },
	{ &EV_Actor_DialogValidate, &Actor::DialogValidate },
	{ &EV_Actor_DialogInvalidate, &Actor::DialogInvalidate },
	{ &EV_Actor_Freeze, &Actor::Freeze },
	{ &EV_Actor_GivePlayerItem, &Actor::GivePlayerItem },
	{ &EV_Actor_SyncEnemy, &Actor::SyncEnemy },
	{ &EV_Actor_TossPlayer, &Actor::TossPlayer },
	{ &EV_Actor_LetGo, &Actor::LetGo },
	{ &EV_Actor_SawEnemy, &Actor::SawEnemy },
	{ &EV_Actor_RadiusAttack, &Actor::RadiusAttackEvent },
	{ &EV_Actor_CheckReload, &Actor::LadybugCheckReload },
	{ NULL, NULL }
};
void Actor::EyebeamStop( Event *ev ) {
	if ( eyebeam )
		eyebeam->PostEvent( EV_Eyebeam_Stop, 0 );

	eyebeam = NULL;
}

void Actor::EyebeamUpdate( Event *ev ) {
	if ( eyebeam ) {
		GetTag( "tag_eye_emitter", &eyebeam->muzzle_pos, &eyebeam->muzzle_dir );
		PostEvent( EV_Actor_EyebeamUpdate, FRAMETIME * 3 );
	}
}


Event EV_SpinningPlant_GetClip
	(
	"get_clip",
	EV_DEFAULT,
	NULL,
	NULL,
	"Gets the clip brush for the spinning plant actor,it is not meant to be called from script."
	);

Actor::Actor() {
	Event *immunity_event;

	// don't spawn monsters in deathmatch
	if ( deathmatch->integer || nomonsters->integer ) {
		PostEvent( EV_Remove, EV_REMOVE );
		return;
	}

	//
	// make sure this is a modelanim entity
	//
	edict->s.eType = ET_MODELANIM;

	actortype = IS_ENEMY;

	setSolidType( SOLID_BBOX );
	setMoveType( MOVETYPE_STEP );

	boundingboxes = NULL;

	actorrange_time = 0;

	actor_flags1 = 0;
	actor_flags2 = 0;

	canseeenemy_time = 0;
	SetActorFlag( ACTOR_FLAG_LAST_CANSEEENEMY, qfalse );
	SetActorFlag( ACTOR_FLAG_LAST_CANSEEENEMY_NOFOV, qfalse );

	health = 100;
	max_health = health;
	takedamage = DAMAGE_AIM;
	mass = 200;
	deadflag = DEAD_NO;

	edict->clipmask = MASK_MONSTERSOLID;
	edict->svflags |= SVF_MONSTER;
	edict->ownerNum = ENTITYNUM_NONE;

	forwardspeed = 0; //FIXME
#ifdef ALICE_VITA
	// A scripted turn can run before ChangeAnim() sets a movement speed.
	// Use its stationary default so Seek never reads reclaimed heap bytes.
	movespeed = 1.0f;
	totallen = 0.0f;
#endif

	statemap = NULL;
	SetActorFlag( ACTOR_FLAG_INACTIVE, qfalse );
	SetActorFlag( ACTOR_FLAG_ANIM_DONE, qfalse );
	currentState = NULL;
	state_time = level.time;
	times_done = 0;
	SetActorFlag( ACTOR_FLAG_STATE_DONE_TIME_VALID, qfalse );
	SetActorFlag( ACTOR_FLAG_AI_ON, qtrue );
	stimuli = STIMULI_ALL;
	permanent_stimuli = STIMULI_ALL;
	last_enemy_sight_time = 0;
	next_enemy_try_sight_time = 0;
	next_try_sleep_time = 0;
	last_time_active = 0;
	next_player_near = 0;

	bullet_hits = 0;

	saved_anim_event_name = "";

	mode = ACTOR_MODE_IDLE;

	state_flags = 0;

	max_inactive_time = MAX_INACTIVE_TIME;

	num_of_spawns = 0;

	SetActorFlag( ACTOR_FLAG_NOISE_HEARD, qfalse );

	noise_time = 0;
	SetActorFlag( ACTOR_FLAG_INVESTIGATING, qfalse );

	dialog_list = NULL;
	SetActorFlag( ACTOR_FLAG_DIALOG_PLAYING, qfalse );
	dialog_done_time = 0;
	max_mouth_angle = 10;

	stage = 1;

	SetActorFlag( ACTOR_FLAG_NOTIFY_OTHERS_AT_DEATH, qfalse );
	SetActorFlag( ACTOR_FLAG_ALLOW_TALK, qtrue );
	SetActorFlag( ACTOR_FLAG_ALLOW_HANGBACK, qtrue );
	SetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_ON, qfalse );
	SetActorFlag( ACTOR_FLAG_BOUNCE_OFF, qfalse );

	SetActorFlag( ACTOR_FLAG_HAS_THING1, qfalse );
	SetActorFlag( ACTOR_FLAG_HAS_THING2, qfalse );
	SetActorFlag( ACTOR_FLAG_HAS_THING3, qfalse );
	SetActorFlag( ACTOR_FLAG_HAS_THING4, qfalse );

	SetActorFlag( ACTOR_FLAG_LAST_ATTACK_HIT, qtrue );

	SetActorFlag( ACTOR_FLAG_SPAWN_FAILED, qfalse );

	SetActorFlag( ACTOR_FLAG_FADING_OUT, qfalse );

	SetActorFlag( ACTOR_FLAG_USE_GRAVITY, qtrue );
	SetActorFlag( ACTOR_FLAG_ALLOW_FALL, qfalse );

	SetActorFlag( ACTOR_FLAG_STUNNED, qfalse );

	SetActorFlag( ACTOR_FLAG_PUSHABLE, qfalse );

	SetActorFlag( ACTOR_FLAG_WATCH_ENEMY, qfalse );

	lastmove = STEPMOVE_OK;

	ready_to_die = qfalse;
	deathfade_delay = 1.5;
	proj_accuracy = 1;
	proj_leading_accuracy = 0;
	last_seen_enemy_time = 0;
	last_known_enemy_pos = vec_zero;
	eyebeam = NULL;

	gunoffset = "0 0 44";

	behavior = NULL;
	path = NULL;

	newanimnum = -1;
	newanim = "";
	newanimevent = NULL;
	last_anim_event_name = "";

	vision_distance = 1536;

	fov = 150;
	fovdot = cos( fov * 0.5 * M_PI / 180.0 );

	eyeoffset = "0 0 0";
	eyeposition = "0 0 64";

	gib_limit = 0;

	SetActorFlag( ACTOR_FLAG_DEATHFADE, qfalse );
	SetActorFlag( ACTOR_FLAG_DEATHSHRINK, qfalse );
	SetActorFlag( ACTOR_FLAG_DEATHSINK, qfalse );
	SetActorFlag( ACTOR_FLAG_NOCHATTER, qfalse );

	SetActorFlag( ACTOR_FLAG_STAYSOLID, qfalse );

	SetActorFlag( ACTOR_FLAG_FINISHED, qfalse );
	SetActorFlag( ACTOR_FLAG_IN_LIMBO, qfalse );

	SetActorFlag( ACTOR_FLAG_CAN_WALK_ON_OTHERS, qfalse );

	SetActorFlag( ACTOR_FLAG_LAST_TRY_TALK, qfalse );

	SetActorFlag( ACTOR_FLAG_ATTACKABLE_BY_ACTORS, qtrue );
	SetActorFlag( ACTOR_FLAG_ATTACK_ACTORS, qfalse );

	SetActorFlag( ACTOR_FLAG_TARGETABLE, qtrue );

	SetActorFlag( ACTOR_FLAG_IMMORTAL, qfalse );

	SetActorFlag( ACTOR_FLAG_ALLOWED_TO_KILL, qtrue );

	turnspeed = TURN_SPEED;

	if ( com_blood->integer ) {
		flags |= FL_BLOOD;
		flags |= FL_DIE_GIBS;
	}

	// don't talk all at once initially

	chattime = G_Random( 20 );
	nextsoundtime = 0;

	//trig = NULL;
	SetActorFlag( ACTOR_FLAG_DEATHGIB, qfalse );

	// default pain_threshold
	pain_threshold = 20;

	startpos = origin;

	next_drown_time = 0;
	air_finished = level.time + 5;
	last_jump_time = 0;

	groundentity = NULL;
	lastgroundentity = NULL;
	velocity = "0 0 -20";

	CheckWater();

	setSize( "-16 -16 0", "16 16 116" );
	showModel();

	SetActorFlag( ACTOR_FLAG_STARTED, qfalse );

	spawn_chance = 0;

	currentEnemy = NULL;

	feet_width = 0;

	next_find_enemy_time = 0;

	saved_mode = ACTOR_MODE_NONE;

	minimum_melee_height = -100;
	damage_angles = 0;

	real_head_pitch = 0;
	SetActorFlag( ACTOR_FLAG_TURNING_HEAD, qfalse );

	SetActorFlag( ACTOR_FLAG_DIE_COMPLETELY, qtrue );

	SetActorFlag( ACTOR_FLAG_BLEED_AFTER_DEATH, qtrue );

	next_pain_sound_time = 0;

	SetActorFlag( ACTOR_FLAG_IGNORE_STUCK_WARNING, qfalse );
	SetActorFlag( ACTOR_FLAG_IGNORE_OFF_GROUND_WARNING, qfalse );

	SetActorFlag( ACTOR_FLAG_TOUCH_TRIGGERS, qtrue );

	SetActorFlag( ACTOR_FLAG_IGNORE_WATER, qfalse );

	SetActorFlag( ACTOR_FLAG_NEVER_IGNORE_SOUNDS, qfalse );

	SetActorFlag( ACTOR_FLAG_SIMPLE_PATHFINDING, qfalse );

	SetActorFlag( ACTOR_FLAG_NO_PAIN_SOUNDS, qfalse );

	// All actors start immune to falling damage

	immunity_event = new Event( EV_Sentient_AddImmunity );
	immunity_event->AddString( "falling" );
	ProcessEvent( immunity_event );

	water_level = 0;

	SetActorFlag( ACTOR_FLAG_UPDATE_BOSS_HEALTH, qfalse );
	max_boss_health = 0;

	SetActorFlag( ACTOR_FLAG_IGNORE_PAIN_FROM_ACTORS, qfalse );

	SetActorFlag( ACTOR_FLAG_DAMAGE_ALLOWED, qtrue );

	SetActorFlag( ACTOR_FLAG_ALWAYS_GIVE_WATER, qfalse );

	if ( spawnflags & ACTOR_START_HIDDEN ) {
		SetActorFlag( ACTOR_FLAG_TARGETABLE, qfalse );
		SetActorFlag( ACTOR_FLAG_AI_ON, qfalse );
		stimuli = STIMULI_NONE;
		hideModel();
		setSolidType( SOLID_NOT );
	} else if ( !LoadingSavegame ) {
		PostEvent( EV_Actor_Start, EV_POSTSPAWN );
	}
}

void Actor::Archive( Archiver &arc ) {
	str      temp_state_name;
	qboolean temp_bool;
	int      have_boxes;

	Sentient::Archive( arc );

	if ( arc.Saving() )
		have_boxes = ( boundingboxes != NULL );
	arc.ArchiveInteger( &have_boxes );
	if ( have_boxes )
		arc.ArchiveObjectPointer( (Class **)&boundingboxes );

	arc.ArchiveString( &newanim );
	arc.ArchiveEventPointer( &newanimevent );
	arc.ArchiveInteger( &newanimnum );

	arc.ArchiveInteger( (int *)&lastmove );
	arc.ArchiveFloat( &forwardspeed );

	arc.ArchiveInteger( (int *)&actortype );

	arc.ArchiveString( &animname );

	if ( arc.Saving() ) {
		if ( behavior ) {
			temp_bool = qtrue;
			arc.ArchiveBoolean( &temp_bool );
			arc.ArchiveObject( behavior );
		} else {
			temp_bool = qfalse;
			arc.ArchiveBoolean( &temp_bool );
		}
	} else {
		arc.ArchiveBoolean( &temp_bool );

		if ( temp_bool ) {
			behavior = (Behavior *)arc.ReadObject();
			currentBehavior = behavior->getClassname();
		} else {
			behavior = NULL;
			currentBehavior = "";
		}
	}

	arc.ArchiveSafePointer( &path );

	arc.ArchiveSafePointer( &currentEnemy );

	arc.ArchiveUnsigned( &actor_flags1 );
	arc.ArchiveUnsigned( &actor_flags2 );

	arc.ArchiveVector( &noise_position );
	arc.ArchiveFloat( &noise_time );

	arc.ArchiveFloat( &fov );
	arc.ArchiveFloat( &fovdot );
	arc.ArchiveFloat( &vision_distance );

	arc.ArchiveVector( &startpos );

	arc.ArchiveVector( &move );
	arc.ArchiveVector( &movedir );
	arc.ArchiveFloat( &movespeed );
	arc.ArchiveVector( &movevelocity );
	arc.ArchiveFloat( &totallen );
	arc.ArchiveFloat( &turnspeed );
	arc.ArchiveVector( &animdir );

	arc.ArchiveFloat( &chattime );
	arc.ArchiveFloat( &nextsoundtime );

	arc.ArchiveSafePointer( &scriptthread );
	arc.ArchiveSafePointer( &actorthread );

	arc.ArchiveFloat( &pain_threshold );

	arc.ArchiveFloat( &next_drown_time );
	arc.ArchiveFloat( &air_finished );
	arc.ArchiveFloat( &deathfade_delay );

	arc.ArchiveString( &kill_thread );
	arc.ArchiveVector( &eyeoffset );
	arc.ArchiveFloat( &last_jump_time );

	if ( arc.Saving() ) {
		arc.ArchiveString( &statemap_name );

		if ( currentState )
			temp_state_name = currentState->getName();

		arc.ArchiveString( &temp_state_name );
	} else {
		arc.ArchiveString( &statemap_name );

		if ( statemap_name.length() ) {
			Event *event;

			event = new Event( EV_Actor_Statemap );
			event->AddString( statemap_name.c_str() );
			event->AddString( "" );
			event->AddInteger( 1 );
			ProcessEvent( event );
		}

		arc.ArchiveString( &temp_state_name );

		if ( statemap )
			currentState = statemap->FindState( temp_state_name.c_str() );
	}

	arc.ArchiveFloat( &state_time );
	arc.ArchiveInteger( &times_done );
	arc.ArchiveFloat( &state_done_time );
	arc.ArchiveInteger( &stimuli );
	arc.ArchiveInteger( &permanent_stimuli );
	arc.ArchiveString( &idle_thread );
	arc.ArchiveFloat( &last_enemy_sight_time );
	arc.ArchiveFloat( &next_enemy_try_sight_time );
	arc.ArchiveFloat( &next_try_sleep_time );
	arc.ArchiveFloat( &last_time_active );

	arc.ArchiveFloat( &max_inactive_time );

	arc.ArchiveString( &name );
	arc.ArchiveString( &part_name );

	{
		part_t  part;
		int     current_part;
		int     number_of_parts;
		part_t *part_ptr;

		if ( arc.Saving() ) {
			number_of_parts = parts.NumObjects();
		} else {
			parts.ClearObjectList();
		}

		arc.ArchiveInteger( &number_of_parts );

		if ( arc.Loading() )
			parts.Resize( number_of_parts );

		for ( current_part = 1; current_part <= number_of_parts; current_part++ ) {
			if ( arc.Saving() ) {
				part = parts.ObjectAt( current_part );
				part_ptr = &part;
			} else {
				parts.AddObject( part );
				part_ptr = parts.AddressOfObjectAt( current_part );
			}

			arc.ArchiveSafePointer( &part_ptr->ent );
			arc.ArchiveUnsigned( &part_ptr->state_flags );
		}
	}

	arc.ArchiveSafePointer( &trigger );
	arc.ArchiveSafePointer( &leader );

	arc.ArchiveString( &enemytype );

	arc.ArchiveUnsigned( &state_flags );
	arc.ArchiveString( &command );

	arc.ArchiveFloat( &proj_accuracy );
	arc.ArchiveFloat( &proj_leading_accuracy );

	arc.ArchiveSafePointer( &incoming_proj );
	arc.ArchiveFloat( &incoming_time );

	arc.ArchiveFloat( &actorrange_time );
	arc.ArchiveFloat( &last_height );
	arc.ArchiveSafePointer( &last_ent );

	arc.ArchiveFloat( &canseeenemy_time );

	arc.ArchiveInteger( &stage );

	arc.ArchiveInteger( &num_of_spawns );

	arc.ArchiveSafePointer( &spawnparent );

	arc.ArchiveBoolean( &ready_to_die );

	// Save dialog stuff

	if ( arc.Saving() ) {
		DialogNode_t *dialog_node;
		byte          more;
		str           alias_name;
		str           parm;
		int           current_parm;

		dialog_node = dialog_list;

		while ( dialog_node ) {
			more = true;
			arc.ArchiveByte( &more );

			alias_name = dialog_node->alias_name;

			arc.ArchiveString( &alias_name );
			arc.ArchiveInteger( &dialog_node->random_flag );
			arc.ArchiveFloat( &dialog_node->random_percent );
			arc.ArchiveInteger( &dialog_node->number_of_parms );

			for ( current_parm = 0; current_parm < dialog_node->number_of_parms; current_parm++ ) {
				arc.ArchiveByte( &dialog_node->parms[current_parm].type );

				parm = dialog_node->parms[current_parm].parm;

				arc.ArchiveString( &parm );
			}

			dialog_node = dialog_node->next;
		}

		more = false;
		arc.ArchiveByte( &more );
	} else {
		byte          more;
		DialogNode_t *new_dialog_node;
		DialogNode_t *current_dialog_node = NULL;
		str           alias_name;
		str           parm;
		int           current_parm;

		arc.ArchiveByte( &more );

		while ( more ) {
			new_dialog_node = NewDialogNode();

			if ( current_dialog_node )
				current_dialog_node->next = new_dialog_node;
			else
				dialog_list = new_dialog_node;

			current_dialog_node = new_dialog_node;
			new_dialog_node->next = NULL;

			arc.ArchiveString( &alias_name );
			Q_strncpyz( new_dialog_node->alias_name, alias_name.c_str(), sizeof( new_dialog_node->alias_name ) );

			arc.ArchiveInteger( &new_dialog_node->random_flag );
			arc.ArchiveFloat( &new_dialog_node->random_percent );
			arc.ArchiveInteger( &new_dialog_node->number_of_parms );
			if ( ( new_dialog_node->number_of_parms < 0 ) || ( new_dialog_node->number_of_parms > MAX_DIALOG_PARMS ) ) {
				arc.FileError( "Invalid dialog parameter count %d.", new_dialog_node->number_of_parms );
				return;
			}

			for ( current_parm = 0; current_parm < new_dialog_node->number_of_parms; current_parm++ ) {
				arc.ArchiveByte( &new_dialog_node->parms[current_parm].type );

				arc.ArchiveString( &parm );
				Q_strncpyz( new_dialog_node->parms[current_parm].parm, parm.c_str(), sizeof( new_dialog_node->parms[0].parm ) );
			}

			arc.ArchiveByte( &more );
		}
	}

	arc.ArchiveFloat( &dialog_done_time );
	arc.ArchiveString( &dialog_state_name );
	arc.ArchiveString( &dialog_old_state_name );
	arc.ArchiveFloat( &max_mouth_angle );

	arc.ArchiveVector( &watch_offset );

	arc.ArchiveInteger( &mode );
	arc.ArchiveString( &idle_state_name );
	arc.ArchiveFloat( &next_player_near );

	arc.ArchiveInteger( &saved_mode );

	if ( arc.Saving() ) {
		if ( saved_behavior ) {
			temp_bool = qtrue;
			arc.ArchiveBoolean( &temp_bool );
			arc.ArchiveObject( saved_behavior );
		} else {
			temp_bool = qfalse;
			arc.ArchiveBoolean( &temp_bool );
		}
	} else {
		arc.ArchiveBoolean( &temp_bool );

		if ( temp_bool )
			saved_behavior = (Behavior *)arc.ReadObject();
		else
			saved_behavior = NULL;
	}

	arc.ArchiveSafePointer( &saved_scriptthread );
	arc.ArchiveSafePointer( &saved_actorthread );
	arc.ArchiveString( &saved_anim_name );
	arc.ArchiveString( &saved_state_name );
	arc.ArchiveString( &saved_anim_event_name );

	arc.ArchiveString( &last_anim_event_name );

	arc.ArchiveSafePointer( &pickup_ent );

	arc.ArchiveInteger( &pain_type );
	arc.ArchiveVector( &pain_angles );
	arc.ArchiveInteger( &bullet_hits );
	arc.ArchiveInteger( &gib_limit );

	arc.ArchiveFloat( &stunned_end_time );

	spawn_items.Archive( arc );

	arc.ArchiveFloat( &spawn_chance );

	arc.ArchiveString( &bounce_off_effect );

	arc.ArchiveVector( &last_attack_pos );
	arc.ArchiveVector( &last_attack_enemy_pos );
	arc.ArchiveSafePointer( &last_attack_entity_hit );
	arc.ArchiveVector( &last_attack_entity_hit_pos );

	arc.ArchiveObjectPointer( (Class **)&eyebeam );

	arc.ArchiveVector( &last_known_enemy_pos );
	arc.ArchiveFloat( &last_seen_enemy_time );

	can_be_finsihed_by_mods.Archive( arc );

	arc.ArchiveFloat( &feet_width );

	arc.ArchiveVector( &last_origin );

	arc.ArchiveFloat( &next_find_enemy_time );

	arc.ArchiveFloat( &minimum_melee_height );
	arc.ArchiveFloat( &damage_angles );

	arc.ArchiveFloat( &real_head_pitch );

	arc.ArchiveFloat( &next_pain_sound_time );

	arc.ArchiveFloat( &last_ground_z );

	arc.ArchiveFloat( &water_level );

	arc.ArchiveFloat( &max_boss_health );

	if ( flags & FL_THINK )
		Wakeup();
	else if ( GetActorFlag( ACTOR_FLAG_STARTED ) )
		Sleep();

	if ( arc.Loading() ) {
		last_origin = origin + "1 1 1";
		stunned_end_time = level.time;
	}
}

Actor::~Actor() {
	while ( boundingboxes ) {
		delete boundingboxes;
	}

	if ( actorthread ) {
		actorthread = NULL;
	}

	if ( SleepList.ObjectInList( this ) ) {
		SleepList.RemoveObject( this );
	}

	if ( ActiveList.ObjectInList( this ) ) {
		ActiveList.RemoveObject( this );
	}

	if ( behavior ) {
		delete behavior;
		behavior = NULL;
	}

	if ( path ) {
		delete path;
		path = NULL;
	}

	if ( eyebeam ) {
		eyebeam->ProcessEvent( EV_Eyebeam_Stop );
		eyebeam = NULL;
	}

	FreeDialogList();
}

void Actor::AddBoundingBox( Event *ev ) {
	BoundingBox *bbox;

	bbox = new BoundingBox;
	if ( !bbox->AddToActor( this, ev->GetString( 1 ), ev->GetVector( 2 ), ev->GetVector( 3 ), ev->GetString( 4 ) ) ) {
		delete bbox;
		return;
	}

	flags |= FL_POSTTHINK;
}

void Actor::LadybugCheckReload( Event *ev ) {
	Event *event;

	if ( !GetActorFlag( ACTOR_FLAG_HAS_THING1 ) ) {
		if ( CanSee( g_entities[0].entity ) )
			return;

		event = new Event( EV_AttachModel );
		event->AddString( "w_acorn.tik" );
		event->AddString( "tag_weapon" );
		event->AddFloat( 1 );
		ProcessEvent( event );

		SetActorFlag( ACTOR_FLAG_HAS_THING1, qtrue );
		SetActorFlag( ACTOR_FLAG_AI_ON, qtrue );
	} else {
		if ( GetActorFlag( ACTOR_FLAG_AI_ON ) )
			return;

		SetActorFlag( ACTOR_FLAG_AI_ON, qtrue );
	}

	stimuli = STIMULI_ALL;
}

void Actor::Sleep( void ) {
	// inanimate actors don't target enemies
	if ( actortype == IS_INANIMATE ) {
		return;
	}

	if ( !SleepList.ObjectInList( this ) )
		SleepList.AddObject( this );

	if ( ActiveList.ObjectInList( (Actor *)this ) )
		ActiveList.RemoveObject( (Actor *)this );

	currentEnemy = NULL;
	flags &= ~FL_THINK;
}

void Actor::Sleep( Event *ev ) {
	Sleep();
}

void Actor::Wakeup( void ) {
	// See if already awake

	if ( flags & FL_THINK && !LoadingSavegame )
		return;

	// inanimate actors don't target enemies
	if ( actortype == IS_INANIMATE ) {
		return;
	}

	if ( SleepList.ObjectInList( (Actor *)this ) )
		SleepList.RemoveObject( (Actor *)this );

	if ( !ActiveList.ObjectInList( (Actor *)this ) )
		ActiveList.AddObject( (Actor *)this );

	flags |= FL_THINK;
}

void Actor::Wakeup( Event *ev ) {
	Wakeup();
}

void Actor::Start( Event *ev ) {
	trace_t  trace;
	Vector   end;
	Vector   start;
	qboolean stuck;
	str      monster_name;

	// Register with other parts of self if there are any

	if ( target.length() > 0 )
		PostEvent( EV_ActorRegisterSelf, FRAMETIME );

	// add them to the active list (they will be removed by sleep).
	if ( !ActiveList.ObjectInList( (Actor *)this ) )
		ActiveList.AddObject( (Actor *)this );

	if ( target.length() ) {
		MonsterStart *spot;

		spot = MonsterStart::GetRandomSpot( target );
		if ( spot ) {
			setOrigin( spot->origin );
			setAngles( spot->angles );
			target = "";
		}
	}

	// Drop actor to the ground

	stuck = qfalse;

	start = origin + Vector( "0 0 1" );
	end = origin;
	end[2] -= 32;

	trace = G_Trace( start, mins, maxs, end, this, MASK_SOLID, qfalse, "Actor::start" );

	if ( trace.startsolid || trace.allsolid ) {
		stuck = qtrue;
	} else if ( !( flags & FL_FLY ) ) {
		setOrigin( trace.endpos );
		groundentity = trace.ent;
		lastgroundentity = trace.ent;
	}

	if ( name.length() )
		monster_name = name;
	else
		monster_name = getClassID();

	if ( stuck && !GetActorFlag( ACTOR_FLAG_IGNORE_STUCK_WARNING ) ) {
		groundentity = world->edict;
		lastgroundentity = world->edict;

		gi.DPrintf( "%s (%d) stuck in world at '%5.1f %5.1f %5.1f'\n", monster_name.c_str(), entnum, origin.x, origin.y, origin.z );
	}

	last_origin = origin;

	SetActorFlag( ACTOR_FLAG_HAVE_MOVED, qfalse );

	last_ground_z = origin.z;

	if ( !currentEnemy )
		Sleep();
	else
		flags |= FL_THINK;

	SetControllerTag( ACTOR_HEAD_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Head" ) );
	SetControllerTag( ACTOR_TORSO_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Spine1" ) );
	SetControllerTag( ACTOR_RIGHT_ARM_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 R UpperArm" ) );
	SetControllerTag( ACTOR_LEFT_ARM_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 L UpperArm" ) );
	SetControllerTag( ACTOR_MOUTH_TAG, gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" ) );

	SetActorFlag( ACTOR_FLAG_STARTED, qtrue );
}

//***********************************************************************************************
//
// Vision functions
//
//***********************************************************************************************

qboolean Actor::WithinVisionDistance( Entity *ent ) {
	float distance;

	// Use whichever is less : the actor's vision distance or the distance of the farplane (fog)

	if ( ( world->farplane_distance != 0 ) && ( world->farplane_distance < vision_distance ) )
		distance = world->farplane_distance;
	else
		distance = vision_distance;

	return WithinDistance( ent, distance );
}

inline qboolean Actor::InFOV( Vector pos, float check_fov, float check_fovdot ) {
	Vector delta;
	float  dot;

	if ( check_fov == 360 )
		return qtrue;

	delta = pos - EyePosition();

	if ( !delta.x && !delta.y ) {
		// special case for straight up and down
		return qtrue;
	}

	// give better vertical vision
	delta.z = 0;

	delta.normalize();
	dot = DotProduct( orientation[0], delta );

	return (qboolean)( dot > check_fovdot );
}

inline qboolean Actor::InFOV( Vector pos ) {
	return InFOV( pos, fov, fovdot );
}

inline qboolean Actor::InFOV( Entity *ent ) {
	return InFOV( ent->centroid );
}

inline qboolean Actor::CanSeeFOV( Entity *ent ) {
	return (qboolean)( InFOV( ent ) && CanSeeFrom( origin, ent ) );
}

inline qboolean Actor::CanSeeFrom( Vector pos, Entity *ent ) {
	trace_t trace;
	Vector  p;

	if ( ent && ent->stealthy )
		return qfalse;

	p = ent->centroid;

	// Check if he's visible
	trace = G_Trace( pos + eyeposition, vec_zero, vec_zero, p, this, MASK_OPAQUE, qfalse, "Actor::CanSeeFrom 1" );
	if ( trace.fraction == 1.0 || trace.ent == ent->edict ) {
		return qtrue;
	}

	// Check if his head is visible
	p.z = ent->absmax.z;
	trace = G_Trace( pos + eyeposition, vec_zero, vec_zero, p, this, MASK_OPAQUE, qfalse, "Actor::CanSeeFrom 2" );
	if ( trace.fraction == 1.0 || trace.ent == ent->edict ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Actor::CanSee( Entity *ent ) {
	return CanSeeFrom( origin, ent );
}

qboolean Actor::EnemyCanSeeMeFrom( Vector pos ) {
	Vector d;
	Vector p1;
	Vector p2;

	if ( !IsEntityAlive( currentEnemy ) ) {
		return qfalse;
	}

	if ( WithinVisionDistance( currentEnemy ) ) {
		// To check if we're visible, I create a plane that intersects the actor
		// and is perpendicular to the delta vector between the actor and his enemy.
		// I place four points on this plane that "frame" the actor and check if
		// the enemy can see any of those points.
		d = currentEnemy->centroid - pos;
		d.z = 0;
		d.normalize();
		p1.x = -d.y;
		p1.y = d.x;
		p1 *= max( size.x, size.y ) * 1.44 * 0.5;
		p2 = p1;

		p1.z = mins.z;
		p2.z = maxs.z;
		if ( CanSeeFrom( pos + p1, currentEnemy ) ) {
			return qtrue;
		}
		if ( CanSeeFrom( pos + p2, currentEnemy ) ) {
			return qtrue;
		}

		p1.z = -p1.z;
		p2.z = -p2.z;
		if ( CanSeeFrom( pos - p1, currentEnemy ) ) {
			return qtrue;
		}
		if ( CanSeeFrom( pos - p2, currentEnemy ) ) {
			return qtrue;
		}
	}

	return qfalse;
}

qboolean Actor::CanSeeEnemyFrom( Vector pos ) {
	if ( !IsEntityAlive( currentEnemy ) ) {
		return qfalse;
	}

	if ( WithinVisionDistance( currentEnemy ) && CanSeeFrom( pos, currentEnemy ) ) {
		return qtrue;
	}

	return qfalse;
}

qboolean Actor::CanReallySee( Entity *ent ) {
	if ( !IsEntityAlive( ent ) )
		return qfalse;

	if ( WithinVisionDistance( ent ) && CanSeeFOV( ent ) )
		return qtrue;

	return qfalse;
}

//***********************************************************************************************
//
// Combat functions
//
//***********************************************************************************************

void Actor::IncomingProjectile( Event *ev ) {
	incoming_proj = ev->GetEntity( 1 );
	incoming_time = level.time + .1; //+ G_Random( .1 );
}

void Actor::Freeze( Event *ev ) {
	if ( ev->GetInteger( 1 ) ) {
		Sound( "sound\\character\\shared\\freeze_death.wav" );
		edict->s.renderfx2 |= RF2_FROZEN;
		PostEvent( EV_Actor_Dead, deathfade_delay );
	} else {
		edict->s.renderfx2 &= ~RF2_FROZEN;
		Sound( "sound\\character\\shared\\unfreeze.wav" );
	}
}

void Actor::FireProjectile( Event *ev ) {
	Vector   orig;
	Vector   dir;
	Vector   target;
	str      tag_name;
	str      projectile_name;
	int      number_of_tags = 1;
	qboolean arc = qfalse;
	float    speed = 0;
	vec3_t   right;
	int      side;

	if ( !currentEnemy )
		return;

	tag_name = ev->GetString( 1 );
	projectile_name = ev->GetString( 2 );

	if ( ev->NumArgs() > 2 )
		number_of_tags = ev->GetInteger( 3 );

	if ( ev->NumArgs() > 3 )
		arc = (qboolean)ev->GetBoolean( 4 );

	if ( ev->NumArgs() > 4 )
		speed = ev->GetFloat( 5 );

	// Find the closest tag

	if ( !GetClosestTag( tag_name, number_of_tags, currentEnemy->centroid, &orig ) ) {
		// Could not find the tag so just use the centroid of the actor
		orig[0] = edict->centroid[0];
		orig[1] = edict->centroid[1];
		orig[2] = edict->centroid[2];
	}

	if ( CanReallySee( currentEnemy ) ) {
		target = currentEnemy->centroid;

		if ( speed && ( proj_leading_accuracy > 0 ) ) {
			float   dist;
			float   time;
			trace_t trace;

			dist = VectorLength( target - orig );
			time = dist / speed;
			time *= proj_leading_accuracy;

			VectorMA( currentEnemy->centroid, time, currentEnemy->velocity, target );

			trace = G_Trace( orig, vec_zero, vec_zero, target, this, MASK_SHOT, qfalse, "FireProjectile" );

			if ( trace.fraction < 0.6f ) {
				time *= 0.5;
				VectorMA( currentEnemy->centroid, time, currentEnemy->velocity, target );
			}
		}
	} else {
		target = last_known_enemy_pos;
		speed = 0;
	}

	if ( proj_accuracy < 1 ) {
		float  spread;
		Vector offset;

		spread = ( 1 - proj_accuracy ) * 64.0;
		offset.x = G_CRandom( spread );
		offset.y = G_CRandom( spread );
		offset.z = G_CRandom( spread * 2 );
		target += offset;
	}

	if ( ev->NumArgs() < 6 ) {
		dir = target - orig;
	} else {
		side = ev->GetInteger( 6 );
		AngleVectors( angles, NULL, right, NULL );
		VectorScale( right, side, right );
		dir = target + Vector( right ) - orig;
	}

	if ( arc ) {
		Vector xydir;
		float  traveltime;
		float  len;
		float  vertical_speed;
		Vector proj_velocity;

		xydir = dir;
		xydir.z = 0;

		if ( speed == 0 )
			speed = 500;

		len = xydir.x * xydir.x + ( xydir.y * xydir.y ) + xydir.z * xydir.z;
		traveltime = (float)sqrt( len ) / speed;

		vertical_speed = ( dir.z / traveltime ) + ( 0.5 * gravity * sv_gravity->value * traveltime );

		xydir.normalize();

		proj_velocity = speed * xydir;
		proj_velocity.z = vertical_speed;

		speed = proj_velocity.length();
		proj_velocity.normalize();
		dir = proj_velocity;
	}

	dir.normalize();

	ProjectileAttack( orig, dir, this, projectile_name.c_str(), 1.0f, speed );

	SaveAttack( orig, dir );
}

void Actor::Q2FireProjectile( Event *ev ) {
	Vector   orig;
	Vector   dir;
	Vector   target;
	str      tag_name;
	str      projectile_name;
	int      number_of_tags = 1;
	qboolean arc = qfalse;
	float    speed = 0;
	vec3_t   right;
	int      side;

	if ( !currentEnemy )
		return;

	tag_name = ev->GetString( 1 );
	projectile_name = ev->GetString( 2 );

	if ( ev->NumArgs() > 2 )
		number_of_tags = ev->GetInteger( 3 );

	if ( ev->NumArgs() > 3 )
		arc = (qboolean)ev->GetBoolean( 4 );

	if ( ev->NumArgs() > 4 )
		speed = ev->GetFloat( 5 );

	if ( edict->s.parent != ENTITYNUM_NONE ) {
		Entity       *parent;
		orientation_t orient;

		parent = G_GetEntity( edict->s.parent );
		parent->GetTag( edict->s.tag_num, &orient );
		setOrigin( orient.origin );
		VectorCopy( orient.axis[0], orientation[0] );
		VectorCopy( orient.axis[1], orientation[1] );
		VectorCopy( orient.axis[2], orientation[2] );
	}

	// Find the closest tag

	if ( !GetClosestTag( tag_name, number_of_tags, currentEnemy->centroid, &orig ) ) {
		// Could not find the tag so just use the centroid of the actor
		orig[0] = edict->centroid[0];
		orig[1] = edict->centroid[1];
		orig[2] = edict->centroid[2];
	}

	if ( CanReallySee( currentEnemy ) ) {
		target = currentEnemy->centroid;

		if ( speed && ( proj_leading_accuracy > 0 ) ) {
			float   dist;
			float   time;
			trace_t trace;

			dist = VectorLength( target - orig );
			time = dist / speed;
			time *= proj_leading_accuracy;

			VectorMA( currentEnemy->centroid, time, currentEnemy->velocity, target );

			trace = G_Trace( orig, vec_zero, vec_zero, target, this, MASK_SHOT, qfalse, "FireProjectile" );

			if ( trace.fraction < 0.6f ) {
				time *= 0.5;
				VectorMA( currentEnemy->centroid, time, currentEnemy->velocity, target );
			}
		}
	} else {
		target = last_known_enemy_pos;
		speed = 0;
	}

	if ( proj_accuracy < 1 ) {
		float  spread;
		Vector offset;

		spread = ( 1 - proj_accuracy ) * 64.0;
		offset.x = G_CRandom( spread );
		offset.y = G_CRandom( spread );
		offset.z = G_CRandom( spread * 2 );
		target += offset;
	}

	if ( ev->NumArgs() < 6 ) {
		dir = target - orig;
	} else {
		side = ev->GetInteger( 6 );
		AngleVectors( angles, NULL, right, NULL );
		VectorScale( right, side, right );
		dir = target + Vector( right ) - orig;
	}

	if ( arc ) {
		Vector xydir;
		float  traveltime;
		float  len;
		float  vertical_speed;
		Vector proj_velocity;

		xydir = dir;
		xydir.z = 0;

		if ( speed == 0 )
			speed = 500;

		len = xydir.x * xydir.x + ( xydir.y * xydir.y ) + xydir.z * xydir.z;
		traveltime = (float)sqrt( len ) / speed;

		vertical_speed = ( dir.z / traveltime ) + ( 0.5 * gravity * sv_gravity->value * traveltime );

		xydir.normalize();

		proj_velocity = speed * xydir;
		proj_velocity.z = vertical_speed;

		speed = proj_velocity.length();
		proj_velocity.normalize();
		dir = proj_velocity;
	}

	dir.normalize();

	ProjectileAttack( orig, dir, this, projectile_name.c_str(), 1.0f, speed );

	SaveAttack( orig, dir );
}

void Actor::FireBullet( Event *ev ) {
	str      tag_name;
	qboolean use_current_pitch;
	float    range = 1000;
	float    damage;
	float    knockback;
	str      means_of_death_string;
	int      means_of_death;
	Vector   spread;
	Vector   pos;
	Vector   forward;
	Vector   left;
	Vector   right;
	Vector   up;
	Vector   attack_angles;
	Vector   dir;
	Vector   enemy_angles;

	tag_name = ev->GetString( 1 );
	use_current_pitch = (qboolean)ev->GetBoolean( 2 );
	damage = ev->GetFloat( 3 );
	knockback = ev->GetFloat( 4 );
	means_of_death_string = ev->GetString( 5 );
	spread = ev->GetVector( 6 );

	if ( ev->NumArgs() > 6 )
		range = ev->GetFloat( 7 );

	// Get the position where the bullet starts

	GetTag( tag_name, &pos, &forward, &left, &up );

	right = left * -1;

	// Get the real pitch of the bullet attack

	if ( !use_current_pitch && currentEnemy ) {
		attack_angles = forward.toAngles();

		dir = currentEnemy->centroid - pos;
		enemy_angles = dir.toAngles();

		attack_angles[PITCH] = enemy_angles[PITCH];

		attack_angles.AngleVectors( &forward, &left, &up );

		right = left * -1;
	}

	means_of_death = MOD_string_to_int( means_of_death_string );

	BulletAttack( pos, forward, right, up, range, damage, knockback, 0, means_of_death, spread, 1, this );

	SaveAttack( pos, forward );
}

void Actor::FireBeam( Event *ev ) {
	str      tag_name;
	Vector   pos;
	Vector   forward;
	Vector   left;
	Vector   up;
	Vector   dir;
	Vector   end;
	str      shader;
	float    damage;
	float    life;
	int      tracking;
	float    range;
	int      meansofdeath;
	float    beamlife = 0.1f;
	float    scale = 1.0f;
	int      numsegments = 0;
	str      interceptmodel;
	str      beamshader;
	qboolean extended = qfalse;

	tag_name = ev->GetString( 1 );
	damage = ev->GetFloat( 2 );
	life = ev->GetFloat( 3 );
	tracking = ev->GetInteger( 4 );
	range = ev->GetFloat( 5 );

	meansofdeath = MOD_ELECTRIC;

	if ( ev->NumArgs() > 8 ) {
		extended = qtrue;
		beamshader = ev->GetString( 6 );
		numsegments = ev->GetInteger( 7 );
		beamlife = ev->GetFloat( 8 );
		scale = ev->GetFloat( 9 );
		interceptmodel = "none";
		meansofdeath = MOD_string_to_int( "none" );
	}

	if ( ev->NumArgs() > 10 ) {
		interceptmodel = ev->GetString( 10 );
		meansofdeath = MOD_string_to_int( ev->GetString( 11 ) );
	}

	if ( !currentEnemy )
		return;

	if ( !GetTag( tag_name.c_str(), &pos, &forward ) )
		warning( "FireBeam", "could not locate tag %s\n", tag_name.c_str() );

	dir = currentEnemy->centroid - pos;

	if ( tracking ) {
		range = dir.length();

		if ( extended )
			QualifiedBeamAttack( pos, dir, range, life, damage, meansofdeath, this, beamshader.c_str(), numsegments, beamlife, scale, interceptmodel.c_str() );
		else
			BeamAttack( pos, dir, range, life, damage, meansofdeath, this, "emap1" );
	} else {
		angles.AngleVectors( &forward, &left, &up );

		end = forward * dir.length();
		end.z = dir.z;
		end.normalize();

		if ( skill->integer > 1 ) {
			left = crandom() * left * 0.01f;
			end += left;
			up = crandom() * up * 0.01f;
			end += up;
		} else if ( skill->flags < 2 ) {
			left = crandom() * left * 0.05f;
			end += left;
			up = crandom() * up * 0.05f;
			end += up;
		}

		if ( extended )
			QualifiedBeamAttack( pos, end, range, life, damage, meansofdeath, this, beamshader.c_str(), numsegments, beamlife, scale, interceptmodel.c_str() );
		else
			BeamAttack( pos, end, range, life, damage, meansofdeath, this, "emap1" );
	}

	SaveAttack( pos, forward );
}

void Actor::SaveAttack( Vector orig, Vector dir ) {
	Vector   attack_mins;
	Vector   attack_maxs;
	Vector   end;
	trace_t  trace;
	qboolean hit;
	Entity  *ent;

	if ( !currentEnemy ) {
		SetActorFlag( ACTOR_FLAG_LAST_ATTACK_HIT, qtrue );
		return;
	}

	// Do trace

	attack_mins = Vector( -1, -1, -1 );
	attack_maxs = Vector( 1, 1, 1 );

	end = orig + dir * 8192;

	trace = G_Trace( orig, attack_mins, attack_maxs, end, this, MASK_SHOT, qfalse, "Actor::SaveAttack" );

	// See what we hit

	last_attack_entity_hit = NULL;

	if ( trace.ent ) {
		ent = trace.ent->entity;

		if ( ent == (Entity *)currentEnemy ) {
			hit = qtrue;
		} else if ( ent->isSubclassOf( Entity ) && ent != world ) {
			last_attack_entity_hit = ent;
			last_attack_entity_hit_pos = ent->origin;
			hit = qfalse;
		} else {
			hit = qfalse;
		}
	} else {
		hit = qfalse;
	}

	// Do an extra check because of NOCLIP

	if ( currentEnemy->movetype == MOVETYPE_NOCLIP )
		hit = qtrue;

	// Save last attack info

	last_attack_pos = origin;

	if ( currentEnemy )
		last_attack_enemy_pos = currentEnemy->origin;

	SetActorFlag( ACTOR_FLAG_LAST_ATTACK_HIT, hit );
}

qboolean Actor::TestAttack( str tag_name ) {
	qboolean hit;
	trace_t  trace;
	Vector   attack_mins;
	Vector   attack_maxs;
	Vector   start;

	// Make sure we still have an enemy and he is hitable

	if ( !currentEnemy )
		return qfalse;

	if ( currentEnemy->movetype == MOVETYPE_NOCLIP )
		return qfalse;

	if ( currentEnemy->stealthy )
		return qfalse;

	// Make sure we won't hit any friends

	attack_mins = Vector( -8, -8, -8 );
	attack_maxs = Vector( 8, 8, 8 );

	if ( tag_name.length() ) {
		GetTag( tag_name.c_str(), &start );
	} else {
		start = centroid;
	}

	trace = G_Trace( start, attack_mins, attack_maxs, currentEnemy->centroid, this, MASK_SHOT, qfalse, "Actor::TestAttack" );

	if ( trace.ent && trace.ent->entity != (Entity *)currentEnemy && trace.ent->entity->isSubclassOf( Sentient ) && !IsEnemy( trace.ent->entity ) )
		return qfalse;

	// See if we hit last time

	hit = GetActorFlag( ACTOR_FLAG_LAST_ATTACK_HIT );

	if ( hit )
		return qtrue;

	// Didn't hit last time so see if anything has changed

	// See if actor has moved

	if ( last_attack_pos != origin )
		return qtrue;

	// See if enemy has moved

	if ( last_attack_enemy_pos != currentEnemy->origin )
		return qtrue;

	// See if entity in the way has moved

	if ( last_attack_entity_hit && last_attack_entity_hit_pos != last_attack_entity_hit->origin )
		return qtrue;

	// See if entity in the way was a door and has opened

	if ( last_attack_entity_hit && last_attack_entity_hit->isSubclassOf( Door ) ) {
		Door *door;

		door = (Door *)(Entity *)last_attack_entity_hit;

		if ( door->isOpen() )
			return qtrue;
	}

	// See if entity in the way has become non-solid

	if ( last_attack_entity_hit && last_attack_entity_hit->edict->solid == SOLID_NOT )
		return qtrue;

	// Nothing has changed so this attack should fail too

	return qfalse;
}

void Actor::MeleeEvent( Event *ev ) {
	Vector         pos;
	Vector         end;
	Vector         dir;
	float          damage = 20;
	qboolean       success;
	str            tag_name;
	Vector         attack_vector;
	float          attack_width = 0;
	float          attack_max_height = 0;
	float          attack_min_height = 0;
	float          attack_length = 100;
	str            means_of_death_string;
	meansOfDeath_t means_of_death;
	float          knockback;
	qboolean       use_pitch_to_enemy = qfalse;
	float          attack_final_height;

	// See if we should really attack

	if ( GetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_ON ) && GetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_DAMAGED ) )
		return;

	if ( !GetActorFlag( ACTOR_FLAG_DAMAGE_ALLOWED ) )
		return;

	// Get all of the parameters

	if ( ev->NumArgs() > 0 )
		damage = ev->GetFloat( 1 );

	if ( ev->NumArgs() > 1 )
		tag_name = ev->GetString( 2 );

	if ( ev->NumArgs() > 2 )
		means_of_death_string = ev->GetString( 3 );

	if ( ev->NumArgs() > 3 ) {
		attack_vector = ev->GetVector( 4 );

		attack_width = attack_vector[0];
		attack_length = attack_vector[1];
		attack_max_height = attack_vector[2];
	}

	if ( ev->NumArgs() > 4 ) {
		knockback = ev->GetFloat( 5 );
	} else {
		knockback = damage * 8;
	}

	if ( ev->NumArgs() > 5 ) {
		use_pitch_to_enemy = (qboolean)ev->GetInteger( 6 );
	}

	if ( ev->NumArgs() > 6 )
		attack_min_height = ev->GetFloat( 7 );
	else
		attack_min_height = -attack_max_height;

	if ( ev->NumArgs() > 7 )
		attack_final_height = ev->GetFloat( 8 );
	else
		attack_final_height = 50;

	if ( tag_name.length() && GetTag( tag_name.c_str(), &pos, &dir ) ) {
		end = pos + dir * attack_length;
	} else {
		pos = edict->centroid;
		dir = orientation[0];
		dir.normalize();
		end = pos + dir * attack_length;

		if ( attack_length )
			end[2] += attack_final_height;
	}

	if ( use_pitch_to_enemy ) {
		if ( currentEnemy ) {
			Vector enemy_dir;
			Vector angles;
			Vector enemy_angles;
			float  length;

			dir = end - pos;
			length = dir.length();
			angles = dir.toAngles();

			enemy_dir = currentEnemy->centroid - pos;
			enemy_angles = enemy_dir.toAngles();

			angles[PITCH] = enemy_angles[PITCH];
			angles.AngleVectors( &dir );
			end = pos + dir * length;
		}
	}

	if ( means_of_death_string.length() > 0 )
		means_of_death = (meansOfDeath_t)MOD_string_to_int( means_of_death_string );
	else
		means_of_death = MOD_CRUSH;

	// Do the actual attack

	success = MeleeAttack( pos, end, damage, this, means_of_death, attack_width, attack_min_height, attack_max_height, knockback );

	if ( success ) {
		AddStateFlag( STATE_FLAG_MELEE_HIT );

		if ( GetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_ON ) )
			SetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_DAMAGED, qtrue );
	}
}

void Actor::ChargeWater( Event *ev ) {
	int     cont;
	float   damage;
	float   radius;
	Entity *ent;
	int     brushnum;
	int     entity_brushnum;
	float   real_damage;
	Vector  dir;
	float   dist;

	// See if we are standing in water

	cont = gi.pointcontents( origin, 0 );

	if ( !( cont & MASK_WATER ) )
		return;

	// Get parms

	damage = ev->GetFloat( 1 );
	radius = ev->GetFloat( 2 );

	if ( !damage || !radius )
		return;

	// Determine what brush we are in

	brushnum = gi.pointbrushnum( origin, 0 );

	// Find everything in radius

	ent = NULL;

	for ( ent = findradius( ent, origin, radius ); ent; ent = findradius( ent, origin, radius ) ) {
		if ( ent->takedamage ) {
			entity_brushnum = gi.pointbrushnum( origin, 0 );

			if ( brushnum == entity_brushnum ) {
				dir = ent->origin - origin;
				dist = dir.length();

				if ( dist < radius ) {
					real_damage = damage - damage * ( dist / radius );
					ent->Damage( this, this, real_damage, origin, dir, vec_zero, 0, 0, MOD_ELECTRICWATER );
				}
			}
		}
	}
}

void Actor::DamageOnceStart( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_ON, qtrue );
	SetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_DAMAGED, qfalse );
}

void Actor::DamageOnceStop( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DAMAGE_ONCE_ON, qfalse );
}

void Actor::DamageAllowed( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DAMAGE_ALLOWED, (qboolean)ev->GetBoolean( 1 ) );
}

qboolean Actor::CanShootFrom( Vector pos, Entity *ent, qboolean usecurrentangles ) {
	int     mask;
	Vector  delta;
	Vector  start;
	Vector  end;
	float   len;
	trace_t trace;
	Entity *t;
	Vector  ang;

	if ( usecurrentangles ) {
		Vector dir;

		// Fixme ?
		//start = pos + GunPosition() - origin;
		start = pos + centroid - origin;
		end = ent->centroid;
		end.z += ( ent->absmax.z - ent->centroid.z ) * 0.75f;
		delta = end - start;
		ang = delta.toAngles();
		ang.x = ang.x;
		ang.y = angles.y;
		len = delta.length();
		ang.AngleVectors( &dir, NULL, NULL );
		dir *= len;
		end = start + dir;
	} else {
		// Fixme ?
		//start = pos + GunPosition() - origin;
		start = pos + centroid - origin;
		end = ent->centroid;
		end.z += ( ent->absmax.z - ent->centroid.z ) * 0.75f;
		delta = end - start;
		len = delta.length();
	}

	// shoot past the guy we're shooting at
	end += delta * 4;

	// Check if he's visible
	mask = MASK_SHOT;
	trace = G_Trace( start, vec_zero, vec_zero, end, this, mask, qfalse, "Actor::CanShootFrom" );
	if ( trace.startsolid ) {
		return qfalse;
	}

	// see if we hit anything at all
	if ( !trace.ent ) {
		return qfalse;
	}

	// If we hit the guy we wanted, then shoot
	if ( trace.ent == ent->edict ) {
		return qtrue;
	}

	// If we hit someone else we don't like, then shoot
	t = trace.ent->entity;
	if ( IsEnemy( t ) ) {
		return qtrue;
	}

	// if we hit something breakable, check if shooting it will
	// let us shoot someone.
	if ( t->isSubclassOf( Object ) ||
		t->isSubclassOf( ScriptModel ) ) {
		trace = G_Trace( Vector( trace.endpos ), vec_zero, vec_zero, end, t, mask, qfalse, "Actor::CanShootFrom 2" );
		if ( trace.startsolid ) {
			return qfalse;
		}
		// see if we hit anything at all
		if ( !trace.ent ) {
			return qfalse;
		}

		// If we hit the guy we wanted, then shoot
		if ( trace.ent == ent->edict ) {
			return qtrue;
		}

		// If we hit someone else we don't like, then shoot
		if ( IsEnemy( trace.ent->entity ) ) {
			return qtrue;
		}

		// Forget it then
		return qfalse;
	}

	return qfalse;
}

qboolean Actor::CanShoot( Entity *ent, qboolean usecurrentangles ) {
	return CanShootFrom( origin, ent, usecurrentangles );
}

qboolean Actor::EntityHasFireType( Entity *ent, firetype_t fire_type ) {
	Player    *player;
	Weapon    *weapon;
	firetype_t weapon_fire_type;

	if ( !ent )
		return qfalse;

	if ( !ent->isSubclassOf( Player ) )
		return qtrue;

	player = (Player *)(Entity *)ent;

	// Try right hand

	weapon = player->GetActiveWeapon( WEAPON_RIGHT );

	if ( weapon ) {
		weapon_fire_type = weapon->GetFireType( FIRE_PRIMARY );

		if ( weapon_fire_type == fire_type )
			return qtrue;
	}

	return qfalse;
}

void Actor::DamageEnemy( Event *ev ) {
	float  damage = 0;
	str    tag_name;
	Vector pos;

	if ( ev->NumArgs() > 0 )
		damage = ev->GetFloat( 1 );

	if ( ev->NumArgs() > 1 )
		tag_name = ev->GetString( 2 );

	GetTag( tag_name.c_str(), &pos );

	if ( ( damage > 0 ) && currentEnemy )
		currentEnemy->Damage( this, this, damage, pos, vec_zero, vec_zero, 0, 0, MOD_CRUSH );
}

void Actor::TurnTowardsEnemy( Event *ev ) {
	Vector dir;
	Vector new_angles;

	if ( currentEnemy && !( currentEnemy->flags & FL_NOTARGET ) ) {
		dir = currentEnemy->centroid - origin;
		new_angles = dir.toAngles();

		angles[YAW] = new_angles[YAW];
		angles[ROLL] = 0;
		setAngles( angles );
	}
}

void Actor::AttackModeEvent( Event *ev ) {
	qboolean attack_bool;

	attack_bool = (qboolean)ev->GetBoolean( 1 );

	if ( attack_bool ) {
		ProcessEvent( EV_Actor_AttackPlayer );
	}
}

qboolean Actor::ShouldAttackEntity( Entity *ent ) {
	if ( !ent || !ent->isSubclassOf( Sentient ) || Likes( ent ) )
		return qfalse;

	if ( ent->isSubclassOf( Actor ) ) {
		Actor *act = (Actor *)ent;

		if ( GetActorFlag( ACTOR_FLAG_IGNORE_PAIN_FROM_ACTORS ) )
			return qfalse;

		if ( !act->GetActorFlag( ACTOR_FLAG_ATTACKABLE_BY_ACTORS ) )
			return qfalse;
	}

	return qtrue;
}

void Actor::SetAttackableByActors( Event *ev ) {
	qboolean bool_value;

	bool_value = (qboolean)ev->GetBoolean( 1 );

	SetActorFlag( ACTOR_FLAG_ATTACKABLE_BY_ACTORS, bool_value );
}

void Actor::SetAttackActors( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_ATTACK_ACTORS, qtrue );
}

void Actor::MinimumMeleeHeight( Event *ev ) {
	minimum_melee_height = ev->GetFloat( 1 );
}

void Actor::SetDamageAngles( Event *ev ) {
	damage_angles = ev->GetFloat( 1 );
}

void Actor::SetImmortal( Event *ev ) {
	qboolean bool_value;

	if ( ev->NumArgs() > 0 )
		bool_value = (qboolean)ev->GetBoolean( 1 );
	else
		bool_value = qtrue;

	SetActorFlag( ACTOR_FLAG_IMMORTAL, bool_value );
}

qboolean Actor::IsImmortal( void ) {
	return GetActorFlag( ACTOR_FLAG_IMMORTAL );
}

void Actor::RadiusAttackEvent( Event *ev ) {
	float radius;
	float damage;

	radius = ev->GetFloat( 1 );
	damage = ev->GetFloat( 2 );

	RadiusDamage( this, this, damage, this, MOD_CRUSH, radius, 50, qfalse );
}

//***********************************************************************************************
//
// Actor type script commands
//
//***********************************************************************************************

void Actor::FriendEvent( Event *ev ) {
	actortype = IS_FRIEND;
}

void Actor::CivilianEvent( Event *ev ) {
	actortype = IS_CIVILIAN;
}

void Actor::EnemyEvent( Event *ev ) {
	actortype = IS_ENEMY;
}

void Actor::InanimateEvent( Event *ev ) {
	actortype = IS_INANIMATE;
	//
	// clear the monster flag so triggers are not triggered
	//
	edict->svflags &= ~SVF_MONSTER;
	//
	// don't make them move
	//
	setMoveType( MOVETYPE_STATIONARY );
	//
	// don't make it bleed
	//
	flags &= ~FL_BLOOD;
	//
	// don't make it gib
	//
	flags &= ~FL_DIE_GIBS;
}

void Actor::MonsterEvent( Event *ev ) {
	actortype = IS_MONSTER;
}

void Actor::AnimalEvent( Event *ev ) {
	actortype = IS_ANIMAL;
}

void Actor::SetEnemyType( Event *ev ) {
	enemytype = ev->GetString( 1 );
}

//***********************************************************************************************
//
// Enemy management
//
//***********************************************************************************************

void Actor::FindEnemy( void ) {
	Entity *player;

	// don't target while player is not in the game or he's in notarget
	player = g_entities[0].entity;
	if ( !player || ( player->flags & FL_NOTARGET ) ) {
		return;
	}

	if ( !GetActorFlag( ACTOR_FLAG_ATTACK_ACTORS ) ) {
		if ( Hates( player ) && ( ( last_enemy_sight_time && ( last_enemy_sight_time + 3 > level.time ) && CanSee( player ) ) || CanReallySee( player ) ) )
			Stimuli( STIMULI_SIGHT, player, qtrue );
	} else {
		Entity *entity_to_attack;

		entity_to_attack = FindNearestEnemy();

		if ( entity_to_attack )
			Stimuli( STIMULI_SIGHT, entity_to_attack, qtrue );
	}
}

Entity *Actor::FindNearestEnemy( void ) {
	Entity    *ent_in_range;
	int        i;
	Vector     delta;
	gentity_t *ed;
	float      best_dist = -1;
	float      dist;
	Entity    *nearest_enemy = NULL;

	// Go through clients

	for ( i = 0; i < game.maxclients; i++ ) {
		ed = &g_entities[i];

		if ( !ed->inuse || !ed->entity )
			continue;

		ent_in_range = ed->entity;

		if ( IsEntityAlive( ent_in_range ) ) {
			delta = origin - ent_in_range->centroid;

			dist = delta * delta;

			if ( dist < best_dist || best_dist == -1 ) {
				if ( Hates( ent_in_range ) && CanSee( ent_in_range ) ) {
					nearest_enemy = ent_in_range;
					best_dist = dist;
				}
			}
		}
	}

	// Go through actors now

	for ( i = 1; i <= ActiveList.NumObjects(); i++ ) {
		ent_in_range = ActiveList.ObjectAt( i );

		if (
			( ent_in_range->movetype != MOVETYPE_STATIONARY ) &&
			( ent_in_range->movetype != MOVETYPE_NONE ) &&
			( this != ent_in_range ) &&
			( ent_in_range->health > 0 ) &&
			!( ent_in_range->flags & FL_NOTARGET ) &&
			ent_in_range->isSubclassOf( Actor ) &&
			( (Actor *)ent_in_range )->CanTarget() ) {
			delta = origin - ent_in_range->centroid;

			dist = delta * delta;

			if ( dist < best_dist || best_dist == -1 ) {
				if ( !Likes( ent_in_range ) && CanSee( ent_in_range ) ) {
					nearest_enemy = ent_in_range;
					best_dist = dist;
				}
			}
		}
	}

	return nearest_enemy;
}

void Actor::GetNearestEnemy( Event *ev ) {
	currentEnemy = FindNearestEnemy();
}

#define MAX_RANDOM_ENTS  10

void Actor::GetRandomEnemy( Event *ev ) {
	float      max_distance;
	float      max_distance2;
	Entity    *ent_in_range;
	int        i;
	Vector     delta;
	gentity_t *ed;
	float      dist;
	Entity    *ents_found[MAX_RANDOM_ENTS];
	int        number_of_ents_found = 0;

	// Get the maximum distance that we will look for enemies

	max_distance = ev->GetFloat( 1 );
	max_distance2 = max_distance * max_distance;

	// Go through clients

	for ( i = 0; i < game.maxclients; i++ ) {
		if ( number_of_ents_found >= MAX_RANDOM_ENTS )
			break;

		ed = &g_entities[i];

		if ( !ed->inuse || !ed->entity )
			continue;

		ent_in_range = ed->entity;

		if ( IsEntityAlive( ent_in_range ) ) {
			delta = origin - ent_in_range->centroid;

			dist = delta * delta;

			if ( dist < max_distance2 ) {
				if ( CanSee( ent_in_range ) ) {
					ents_found[number_of_ents_found] = ent_in_range;
					number_of_ents_found++;
				}
			}
		}
	}

	// Go through actors now

	for ( i = 1; i <= ActiveList.NumObjects(); i++ ) {
		if ( number_of_ents_found >= MAX_RANDOM_ENTS )
			break;

		ent_in_range = ActiveList.ObjectAt( i );

		if (
			( ent_in_range->movetype != MOVETYPE_STATIONARY ) &&
			( ent_in_range->movetype != MOVETYPE_NONE ) &&
			( this != ent_in_range ) &&
			( ent_in_range->health > 0 ) &&
			!( ent_in_range->flags & FL_NOTARGET ) &&
			ent_in_range->isSubclassOf( Actor ) &&
			( (Actor *)ent_in_range )->CanTarget() ) {
			Actor *act = (Actor *)ent_in_range;

			if ( act->actortype == IS_FRIEND && act->dialog_list ) {
				delta = origin - ent_in_range->centroid;

				dist = delta * delta;

				if ( dist < max_distance2 ) {
					if ( CanSee( ent_in_range ) ) {
						ents_found[number_of_ents_found] = ent_in_range;
						number_of_ents_found++;
					}
				}
			}
		}
	}

	if ( number_of_ents_found )
		currentEnemy = ents_found[(int)G_Random( number_of_ents_found )];
	else
		currentEnemy = NULL;
}

qboolean Actor::HasEnemies( void ) {
	return (qboolean)( currentEnemy != NULL );
}

qboolean Actor::IsEnemy( Entity *ent ) {
	return (qboolean)( ( ent != NULL ) && ( currentEnemy == ent ) );
}

void Actor::MakeEnemy( Entity *ent, qboolean force ) {
	// Don't get mad at things that can't be hurt or the world

	if ( !ent || ( ent == world ) || ( ent == this ) || ( ent->flags & FL_NOTARGET ) || ( ent->takedamage == DAMAGE_NO ) )
		return;

	if ( !currentEnemy || ( force && ( currentEnemy->edict->s.parent != entnum ) ) ) {
		currentEnemy = ent;
		last_enemy_sight_time = level.time;
	}

	Wakeup();
}

void Actor::ClearEnemies( void ) {
	currentEnemy = NULL;
	Sleep();
}

qboolean Actor::Likes( Entity *ent ) {
	Actor *act;

	if ( ent->isClient() ) {
		return (qboolean)( actortype == IS_FRIEND );
	}

	if ( actortype == IS_MONSTER ) {
		// Monsters don't like anyone
		return qfalse;
	}

	if ( ent->isSubclassOf( Actor ) ) {
		act = (Actor *)ent;

		if ( act->enemytype == enemytype )
			return qtrue;

		if ( act->actortype != actortype )
			return qfalse;
		else if ( actortype == IS_FRIEND )
			return qtrue;
	}

	return qfalse;
}

qboolean Actor::Hates( Entity *ent ) {
	Actor *act;

	assert( ent );
	if ( !ent ) {
		return qfalse;
	}

	if ( ent->isClient() ) {
		return (qboolean)( ( actortype != IS_CIVILIAN ) && ( actortype != IS_FRIEND ) );
	} else if ( ent->isSubclassOf( Actor ) && ( actortype != IS_INANIMATE ) ) {
		act = (Actor *)ent;
		if ( ( act->actortype <= IS_ENEMY ) && ( actortype <= IS_ENEMY ) ) {
			return qfalse;
		}
		if ( ( act->actortype == IS_FRIEND ) && ( actortype <= IS_ENEMY ) ) {
			return qtrue;
		}
		if ( ( act->actortype <= IS_ENEMY ) && ( actortype == IS_FRIEND ) ) {
			return qtrue;
		}
	}

	return qfalse;
}

//***********************************************************************************************
//
// Targeting functions
//
//***********************************************************************************************

qboolean Actor::CloseToEnemy( Vector pos, float howclose ) {
	if ( !IsEntityAlive( currentEnemy ) ) {
		return qfalse;
	}

	if ( WithinDistance( currentEnemy, howclose ) ) {
		return qtrue;
	}

	return qfalse;
}

void Actor::EyeOffset( Event *ev ) {
	eyeposition -= eyeoffset;
	eyeoffset = ev->GetVector( 1 );
	eyeposition += eyeoffset;
}

qboolean Actor::EntityInRange( Entity *ent, float range, float min_height, float max_height ) {
	float  r;
	Vector delta;
	float  height_diff;

	// Make sure the entity is alive

	if ( !IsEntityAlive( ent ) ) {
		return qfalse;
	}

	// See if the entity is in range

	delta = ent->centroid - centroid;

	if ( max_height != 0 || min_height != 0 ) {
		height_diff = delta[2];

		if ( ( height_diff < min_height ) || ( height_diff > max_height ) ) {
			return qfalse;
		}

		delta[2] = 0;
	}

	r = delta * delta;

	return (qboolean)( r < range * range );
}

//***********************************************************************************************
//
// Thread management
//
//***********************************************************************************************

void Actor::SetupThread( str filename, str label ) {
}

void Actor::ProcessScript( CThread *thread, Event *ev ) {
}

//***********************************************************************************************
//
// State machine functions
//
//***********************************************************************************************

void Actor::SetIdleStateName( Event *ev ) {
	idle_state_name = ev->GetString( 1 );
}

void Actor::SetState( const char *state_name ) {
	ClassDef *cls;
	int       i;
	Event    *e;

	if ( !statemap )
		return;

	if ( deadflag )
		return;

	if ( currentState )
		currentState->ProcessExitCommands( this );

	currentState = statemap->FindState( state_name );
	state_time = level.time;

	// Set the behavior

	if ( currentState ) {
		cls = getClass( currentState->getBehaviorName() );

		if ( cls ) {
			if ( currentState->numBehaviorParms() ) {
				e = new Event( EV_Behavior_Args );

				for ( i = 1; i <= currentState->numBehaviorParms(); i++ )
					e->AddString( currentState->getBehaviorParm( i ) );

				SetBehavior( (Behavior *)cls->newInstance(), e );
			} else {
				SetBehavior( (Behavior *)cls->newInstance() );
			}
		}

		InitState();
		currentState->ProcessEntryCommands( this );
	} else {
		gi.DPrintf( "State %s not found\n", state_name );
	}
}

void Actor::InitState( void ) {
	float min_time;
	float max_time;

	min_time = currentState->getMinTime();
	max_time = currentState->getMaxTime();

	if ( ( min_time != -1 ) && ( max_time != -1 ) ) {
		SetActorFlag( ACTOR_FLAG_STATE_DONE_TIME_VALID, qtrue );

		state_done_time = level.time + min_time + G_Random( max_time - min_time );
	} else {
		SetActorFlag( ACTOR_FLAG_STATE_DONE_TIME_VALID, qfalse );
	}

	state_time = level.time;
	times_done = 0;

	ClearStateFlags();
	command = "";

	SetActorFlag( ACTOR_FLAG_ANIM_DONE, qfalse );
	SetActorFlag( ACTOR_FLAG_NOISE_HEARD, qfalse );
}

void Actor::LoadStateMap( Event *ev ) {
	str      anim_name;
	qboolean loading;

	// Load the new state map

	statemap_name = ev->GetString( 1 );

	conditionals.FreeObjectList();
	statemap = GetStatemap( statemap_name, (Condition<Class> *)Conditions, &conditionals, qfalse );

	// Set the first state

	if ( ev->NumArgs() > 1 )
		idle_state_name = ev->GetString( 2 );
	else
		idle_state_name = "IDLE";

	if ( ev->NumArgs() > 2 )
		loading = (qboolean)ev->GetBoolean( 3 );
	else
		loading = qfalse;

	// Initialize the actors first animation

	if ( !loading ) {
		SetState( idle_state_name.c_str() );

		if ( currentState )
			anim_name = currentState->getLegAnim( *this, &conditionals );

		if ( anim_name == "" && !newanim.length() )
			anim_name = "idle";

		SetAnim( anim_name.c_str(), EV_Anim_Done );
		ChangeAnim();

		flags &= ~FL_THINK;
	}
}

void Actor::ProcessActorStateMachine( void ) {
	int         count;
	ClassDef   *cls = NULL;
	const char *currentanim;
	State      *laststate;

	count = 0;

	if ( deadflag || !currentState )
		return;

	if ( mode != ACTOR_MODE_AI && mode != ACTOR_MODE_IDLE )
		return;

	do {
		// Since we could get into an infinite loop here, do a check to make sure we don't.

		count++;
		if ( count > 10 ) {
			gi.DPrintf( "Possible infinite loop in state '%s'\n", currentState->getName() );
			if ( count > 20 ) {
				gi.Error( ERR_DROP, "Stopping due to possible infinite state loop\n" );
				break;
			}
		}

		// Determine the next state to go to

		laststate = currentState;
		currentState = currentState->Evaluate( *this, &conditionals );

		// Change the behavior if the state has changed

		if ( laststate != currentState ) {
			// Process exit commands of the last state

			laststate->ProcessExitCommands( this );

			// Process entry commands of the new state

			currentState->ProcessEntryCommands( this );

			// Setup the new behavior

			const char *behavior_name = currentState->getBehaviorName();

			if ( behavior_name[0] )
				cls = getClass( behavior_name );

			if ( cls ) {
				if ( currentState->numBehaviorParms() ) {
					int    i;
					Event *e = new Event( EV_Behavior_Args );

					for ( i = 1; i <= currentState->numBehaviorParms(); i++ )
						e->AddString( currentState->getBehaviorParm( i ) );

					SetBehavior( (Behavior *)cls->newInstance(), e );
				} else {
					SetBehavior( (Behavior *)cls->newInstance() );
				}
			} else if ( behavior_name[0] ) {
				gi.DPrintf( "Invalid behavior name %s\n", behavior_name );
			}

			// Initialize some stuff for changing states

			InitState();

			// Change the animation if it has changed

			currentanim = currentState->getLegAnim( *this, &conditionals );

			if ( currentanim[0] != 0 && strcmp( animname, currentanim ) != 0 )
				SetAnim( currentanim, EV_Anim_Done );
		}
	} while ( laststate != currentState );
}

void Actor::SetThread( Event *ev ) {
	str label;

	if ( mode == ACTOR_MODE_AI )
		return;

	label = ev->GetString( 1 );

	if ( mode != ACTOR_MODE_TALK )
		StartMode( ACTOR_MODE_SCRIPT );

	if ( mode == ACTOR_MODE_TALK ) {
		saved_mode = ACTOR_MODE_SCRIPT;
		saved_actorthread = actorthread;
		actorthread = NULL;
		return;
	}
}

void Actor::SetThread( str filename, str label ) {
	str start;

	if ( filename.length() == 0 || label.length() == 0 )
		return;

	if ( !actorthread ) {
		SetupThread( filename, label );
	} else {
		start = filename + "::" + label;

		if ( !actorthread->Goto( start.c_str() ) )
			gi.DPrintf( "Label '%s' not found.  Couldn't change thread.", start.c_str() );
	}
}

void Actor::EndThread( Event *ev ) {
	if ( actorthread ) {
		actorthread = NULL;

		if ( mode == ACTOR_MODE_SCRIPT ) {
			if ( behavior )
				EndBehavior();
		}
	}
}

void Actor::FollowSplineEvent( Event *ev ) {
	str    anim_name;
	Event *e;
	int    i;
	int    n;

	if ( ( deadflag ) && ( actortype != IS_INANIMATE ) ) {
		return;
	}

	if ( !ModeAllowed( ACTOR_MODE_IDLE ) ) {
		if ( mode == ACTOR_MODE_TALK )
			PostEvent( *ev, FRAMETIME );
		return;
	}

	StartMode( ACTOR_MODE_IDLE );

	SetState( "FOLLOWSPLINE" );

	if ( !currentState ) {
		ev->Error( "Actor cannot follow splines." );
		return;
	}

	anim_name = currentState->getLegAnim( *this, &conditionals );

	if ( anim_name == "" && !newanim.length() )
		anim_name = "idle";

	SetAnim( anim_name.c_str(), EV_Anim_Done );
	ChangeAnim();

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	n = ev->NumArgs();

	for ( i = 1; i <= n; i++ ) {
		e->AddToken( ev->GetToken( i ) );
	}

	SetBehavior( new FollowSpline, e, ev->GetThread() );
}

void Actor::SendMoveDone( CThread *script_thread ) {
	Event *event;

	if ( script_thread ) {
		event = new Event( EV_MoveDone );
		event->AddEntity( this );
		script_thread->PostEvent( event, FRAMETIME );
	}
}

void Actor::EndBehavior( void ) {
	CThread *t;
	Event   *event;

	if ( behavior ) {
		behavior->End( *this );
		delete behavior;
		behavior = NULL;

		if ( scriptthread ) {
			t = scriptthread;
			scriptthread = NULL;

			if ( actorthread ) {
				event = new Event( EV_MoveDone );
				event->AddEntity( this );
				ProcessScript( actorthread, event );
			}

			if ( t != actorthread ) {
				event = new Event( EV_MoveDone );
				event->AddEntity( this );
				t->ProcessEvent( event );
			}
		}
	}

	// Prevent previous behaviors from stopping the next behavior
	CancelEventsOfType( EV_Actor_FinishedBehavior );
}

void Actor::SetBehavior( Behavior *newbehavior, Event *startevent, CThread *newthread ) {
	if ( ( deadflag ) && ( actortype != IS_INANIMATE ) ) {
		// Delete the unused stuff

		if ( newbehavior )
			delete newbehavior;
		if ( startevent )
			delete startevent;

		return;
	}

	// End any previous behavior, but don't call EV_MoveDone if we're using the same thread,
	// or we'll end THIS behavior
	if ( scriptthread == newthread ) {
		scriptthread = NULL;
	}
	EndBehavior();

	behavior = newbehavior;
	if ( behavior ) {
		//flags |= FL_THINK;
		Wakeup();

		if ( startevent ) {
			behavior->ProcessEvent( startevent );
		}
		currentBehavior = behavior->getClassname();
		behavior->Begin( *this );
		scriptthread = newthread;
	}
}

void Actor::FinishedBehavior( Event *ev ) {
	EndBehavior();
}

void Actor::NotifyBehavior( Event *ev ) {
	if ( behavior ) {
		behavior->ProcessEvent( EV_Behavior_AnimDone );
		SetActorFlag( ACTOR_FLAG_ANIM_DONE, qtrue );
	}
}

//***********************************************************************************************
//
// Path and node management
//
//***********************************************************************************************

PathNode *Actor::NearestNodeInPVS( Vector pos ) {
	Vector    delta;
	PathNode *node;
	PathNode *bestnode;
	float     bestdist;
	float     dist;
	int       number_nodes;
	int       i;
	MapCell  *cell;

	cell = PathManager.GetNodesInCell( pos );

	if ( !cell )
		return NULL;

	number_nodes = cell->NumNodes();

	bestnode = NULL;
	bestdist = 999999999; // greater than ( 8192 * sqr(2) ) ^ 2 -- maximum squared distance

	for ( i = 0; i < number_nodes; i++ ) {
		node = (PathNode *)cell->GetNode( i );

		if ( !node )
			continue;

		delta = node->origin - pos;

		// get the distance squared (faster than getting real distance)
		dist = delta * delta;

		if ( ( dist < bestdist ) && gi.inPVS( node->origin, pos ) ) {
			bestnode = node;
			bestdist = dist;

			// if we're close enough, early exit
			if ( dist < 16 )
				break;
		}
	}

	return bestnode;
}

void Actor::SetPath( Path *newpath ) {
	if ( path && ( path != newpath ) ) {
		delete path;
	}
	path = newpath;
}

void Actor::ReserveNodeEvent( Event *ev ) {
	PathNode *node;
	Vector    pos;

	pos = ev->GetVector( 1 );
	node = PathManager.NearestNode( pos, this );

	if ( node && ( !node->entnum || ( node->entnum == entnum ) || ( node->occupiedTime < level.time ) ) ) {
		// Mark node as occupied for a short time
		node->occupiedTime = level.time + ev->GetFloat( 2 );
		node->entnum = entnum;
	}
}

void Actor::ReleaseNodeEvent( Event *ev ) {
	PathNode *node;
	Vector    pos;

	pos = ev->GetVector( 1 );
	node = PathManager.NearestNode( pos, this );

	if ( node && ( node->entnum == entnum ) ) {
		node->occupiedTime = 0;
		node->entnum = 0;
	}
}

//***********************************************************************************************
//
// Animation control functions
//
//***********************************************************************************************

void Actor::RemoveAnimDoneEvent( void ) {
	SetAnimDoneEvent( NULL );

	if ( newanimevent ) {
		delete newanimevent;
		newanimevent = NULL;
	}

	last_anim_event_name = "";
}

void Actor::ChangeAnim( void ) {
	float  time;
	Vector totalmove;

	if ( newanimnum == -1 ) {
		return;
	}

	// If we're changing to the same anim, don't restart the animation
	if ( newanimnum == CurrentAnim() && animname == newanim ) {
		SetAnimDoneEvent( newanimevent );
	} else {
		animname = newanim;

		time = gi.Anim_Time( edict->s.modelindex, newanimnum );
		gi.Anim_Delta( edict->s.modelindex, newanimnum, totalmove );

		totalmove *= edict->s.scale;
		totallen = totalmove.length();

		// always have a valid move direction
		if ( totallen > 0.01 ) {
			movespeed = totallen / time;
			animdir = totalmove * ( 1 / totallen );
		} else {
			if ( forwardspeed ) {
				movespeed = forwardspeed;
			} else {
				movespeed = 1;
			}
			animdir = Vector( 1, 0, 0 );
		}

		MatrixTransformVector( animdir, orientation, movedir );
		movevelocity = movedir * movespeed;

		NewAnim( newanimnum, newanimevent );
	}

	// clear the new anim variables
	newanimnum = -1;
	newanim = "";
	newanimevent = NULL;
}

void Actor::AnimDone( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_ANIM_DONE, qtrue );
}

qboolean Actor::SetAnim( str anim, Event *ev ) {
	int num;

	num = gi.Anim_Random( edict->s.modelindex, anim.c_str() );
	if ( num != -1 ) {
		newanim = anim;
		newanimnum = num;

		if ( newanimevent )
			delete newanimevent;

		newanimevent = ev;

		if ( newanimevent )
			last_anim_event_name = newanimevent->getName();
		else
			last_anim_event_name = "";

		if ( actortype == IS_INANIMATE ) {
			// inanimate objects change anims immediately
			ChangeAnim();
		}

		return qtrue;
	}

	warning( "SetAnim", "could not find anim %s for %s", anim.c_str(), edict->entity->model.c_str() );

	// kill the event
	if ( ev ) {
		delete ev;
	}

	return qfalse;
}

qboolean Actor::SetAnim( str anim, Event &ev ) {
	Event *event;

	//last_anim_event = &ev;

	event = new Event( ev );
	return SetAnim( anim, event );
}

void Actor::Anim( Event *ev ) {
	Event *e;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			PostEvent( *ev, FRAMETIME );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	if ( ( health < 0 ) && ( actortype != IS_INANIMATE ) ) {
		return;
	}

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		StartMode( ACTOR_MODE_SCRIPT );

		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	e->AddToken( ev->GetToken( 1 ) );

	SetBehavior( new PlayAnim, e, ev->GetThread() );
}

void Actor::GivePlayerItem( Event *ev ) {
	Entity *player;
	Event  *event;

	if ( client )
		return;

	player = G_FindTarget( NULL, "player" );

	event = new Event( EV_Sentient_GiveItem );
	event->AddString( ev->GetString( 1 ) );
	event->AddInteger( 1 );
	player->ProcessEvent( event );

	if ( !Q_stricmp( ev->GetString( 1 ), "GrasshopperTea" ) )
		ExecuteThread( "GTeaPickup" );
}

//***********************************************************************************************
//
// Script commands
//
//***********************************************************************************************

void Actor::IdleEvent( Event *ev ) {
	const char *state_name;

	if ( !ModeAllowed( ACTOR_MODE_IDLE ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_Idle );
		return;
	}

	if ( ev->NumArgs() > 0 )
		state_name = ev->GetString( 1 );
	else
		state_name = idle_state_name;

	SetState( state_name );

	StartMode( ACTOR_MODE_IDLE );
}

void Actor::LookAt( Event *ev ) {
	Entity *ent;
	TurnTo *turnTo;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_LookAt );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	ent = ev->GetEntity( 1 );
	if ( ent && ent != world ) {
		turnTo = new TurnTo;
		turnTo->SetTarget( ent );
		SetBehavior( turnTo, NULL, ev->GetThread() );
	}
}

void Actor::TurnToEvent( Event *ev ) {
	TurnTo *turnTo;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_TurnTo );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	turnTo = new TurnTo;
	turnTo->SetDirection( ev->GetFloat( 1 ) );

	SetBehavior( turnTo, NULL, ev->GetThread() );
}

void Actor::HeadWatchEvent( Event *ev ) {
	Event *event;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_HeadWatch );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	event = new Event( EV_Behavior_Args );
	event->AddEntity( ev->GetEntity( 1 ) );

	if ( ev->NumArgs() > 1 )
		event->AddFloat( ev->GetFloat( 2 ) );

	SetBehavior( new HeadWatch, event, ev->GetThread() );
}

void Actor::ResetHeadEvent( Event *ev ) {
	Event *event;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_ResetHead );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	event = new Event( EV_Behavior_Args );
	event->AddEntity( NULL );

	if ( ev->NumArgs() > 0 )
		event->AddFloat( ev->GetFloat( 1 ) );

	SetBehavior( new HeadWatch, event, ev->GetThread() );
}

void Actor::WalkTo( Event *ev ) {
	Event *e;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_WalkToPathnode );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	if ( ev->NumArgs() > 1 )
		e->AddString( ev->GetString( 2 ) );
	else
		e->AddString( "walk" );

	if ( ev->NumArgs() > 0 )
		e->AddToken( ev->GetToken( 1 ) );

	SetBehavior( new GotoPathNode, e, ev->GetThread() );
}

void Actor::WalkWatch( Event *ev ) {
	Event *e;
	int    n;

	n = ev->NumArgs();

	if ( n < 1 )
		return;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_WalkToPathnode );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	// Get animation name

	if ( n > 2 )
		e->AddString( ev->GetString( 3 ) );
	else
		e->AddString( "walk" );

	// Get the node to walk to

	e->AddToken( ev->GetToken( 1 ) );

	// Get the entity to watch

	if ( n > 1 )
		e->AddEntity( ev->GetEntity( 2 ) );

	SetBehavior( new GotoPathNode, e, ev->GetThread() );
}

void Actor::RunTo( Event *ev ) {
	Event *e;
	int    n;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_RunToPathnode );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	n = ev->NumArgs();

	if ( n > 2 )
		e->AddString( ev->GetString( 3 ) );
	else
		e->AddString( "run" );

	e->AddToken( ev->GetToken( 1 ) );

	if ( n > 1 )
		e->AddToken( ev->GetToken( 2 ) );

	SetBehavior( new GotoPathNode, e, ev->GetThread() );
}

void Actor::WarpTo( Event *ev ) {
	PathNode *goal_node;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_WarpTo );
		return;
	}

	if ( ev->NumArgs() > 0 ) {
		goal_node = AI_FindNode( ev->GetString( 1 ) );

		if ( goal_node ) {
			origin = goal_node->origin;
			setOrigin( origin );

			angles = goal_node->angles;
			setAngles( angles );

			NoLerpThisFrame();
		}
	}
}

void Actor::PickupEnt( Event *ev ) {
	Event *e;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_PickupEnt );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	e->AddEntity( ev->GetEntity( 1 ) );
	e->AddString( ev->GetString( 2 ) );

	SetBehavior( new PickupEntity, e, ev->GetThread() );
}

void Actor::ThrowEnt( Event *ev ) {
	Event *e;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			RepostEvent( ev, EV_Actor_ThrowEnt );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	e->AddString( ev->GetString( 1 ) );

	SetBehavior( new ThrowEntity, e, ev->GetThread() );
}

void Actor::AttackEntity( Event *ev ) {
	Entity *ent;

	if ( ( deadflag ) && ( actortype != IS_INANIMATE ) ) {
		return;
	}

	ent = ev->GetEntity( 1 );

	// don't get mad at things that can't be hurt or the world
	if (
		ent &&
		( ent != world ) &&
		( ent->takedamage != DAMAGE_NO ) ) {
		ClearEnemies();
		Stimuli( STIMULI_SCRIPT, ent, qtrue );
	}
}

void Actor::AttackPlayer( Event *ev ) {
	int        i;
	gentity_t *ent;

	if ( !GetActorFlag( ACTOR_FLAG_STARTED ) ) {
		PostEvent( *ev, FRAMETIME );
		return;
	}

	if ( ( deadflag ) && ( actortype != IS_INANIMATE ) ) {
		return;
	}

	ClearEnemies();

	// make enemies of all the players
	for ( i = 0; i < maxclients->integer; i++ ) {
		ent = &g_entities[i];
		if ( !ent->inuse || !ent->client || !ent->entity ) {
			continue;
		}

		Stimuli( STIMULI_SCRIPT, ent->entity, qtrue );
	}
}

void Actor::JumpToEvent( Event *ev ) {
	Event *e;
	int    i;
	int    n;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			PostEvent( *ev, FRAMETIME );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	//e->AddString( "jump" );

	n = ev->NumArgs();

	for ( i = 1; i <= n; i++ ) {
		e->AddToken( ev->GetToken( i ) );
	}

	SetBehavior( new JumpToPathNode, e, ev->GetThread() );
}

void Actor::GotoEvent( Event *ev ) {
	// This command was added because it was a common mistake when writing actor scripts
	// to say "local.self goto label".  Since we're such nice guys, we'll print a warning
	// and send it on the the calling thread. :)
	CThread *thread;

	thread = ev->GetThread();
	if ( thread ) {
		gi.DPrintf( "Actor recieved 'goto' command.  Passing to thread.\n" );
		thread->ProcessEvent( ev );
	} else {
		// should never happen, but say something anyways.
		gi.DPrintf( "Actor recieved 'goto' command.  Thread is NULL.\n" );
	}
}

void Actor::RepostEvent( Event *ev, Event &event_type ) {
	Event *event;
	int    i;
	str    token;

	event = new Event( event_type );

	for ( i = 1; i <= ev->NumArgs(); i++ ) {
		token = ev->GetString( i );
		event->AddString( token.c_str() );
	}

	event->SetThread( ev->GetThread() );

	PostEvent( event, FRAMETIME );
}

//***********************************************************************************************
//
// Script conditionals
//
//***********************************************************************************************

void Actor::IfEnemyVisibleEvent( Event *ev ) {
	ev->ReturnInteger( CanSeeEnemyFrom( origin ) );
}

void Actor::IfNearEvent( Event *ev ) {
	CThread    *thread;
	Entity     *ent;
	Entity     *bestent;
	float       bestdist;
	float       dist;
	str         name;
	Vector      delta;
	float       distance;
	TargetList *tlist;
	int         n;
	int         i;

	thread = ev->GetThread();
	assert( thread );
	if ( !thread ) {
		return;
	}

	name = ev->GetString( 1 );
	distance = ev->GetFloat( 2 );

	if ( name[0] == '*' ) {
		ent = ev->GetEntity( 1 );
		ev->ReturnInteger( WithinDistance( ent, distance ) );
	} else if ( name[0] == '$' ) {
		bestent = NULL;
		bestdist = distance * distance;

		tlist = world->GetTargetList( str( &name[1] ) );
		n = tlist->list.NumObjects();
		for ( i = 1; i <= n; i++ ) {
			ent = tlist->list.ObjectAt( i );
			delta = centroid - ent->centroid;
			dist = delta * delta;
			if ( dist <= bestdist ) {
				bestent = ent;
				bestdist = dist;
			}
		}

		ev->ReturnInteger( bestent != NULL );
	} else {
		bestent = NULL;
		bestdist = distance * distance;

		ent = NULL;

		for ( ent = findradius( ent, origin, distance ); ent; ent = findradius( ent, origin, distance ) ) {
			if ( ent->inheritsFrom( name.c_str() ) ) {
				delta = centroid - ent->centroid;
				dist = delta * delta;
				if ( dist <= bestdist ) {
					bestent = ent;
					bestdist = dist;
				}
			}
		}

		ev->ReturnInteger( bestent != NULL );
	}
}

void Actor::IfCanHideAtEvent( Event *ev ) {
	PathNode *node;
	Vector    pos;
	CThread  *thread;
	bool      can_hide;

	thread = ev->GetThread();
	assert( thread );
	if ( !thread ) {
		return;
	}

	pos = ev->GetVector( 1 );
	node = PathManager.NearestNode( pos, this );

	can_hide = false;

	if ( node && ( node->nodeflags & ( AI_DUCK | AI_COVER ) ) && !CanSeeEnemyFrom( pos ) ) {
		if ( !node->entnum || ( node->entnum == entnum ) || ( node->occupiedTime < level.time ) ) {
			can_hide = true;
		}
	}

	ev->ReturnInteger( can_hide );
}

void Actor::IfEnemyWithinEvent( Event *ev ) {
	if ( !currentEnemy ) {
		ev->ReturnInteger( qfalse );
		return;
	}

	ev->ReturnInteger( WithinDistance( currentEnemy, ev->GetFloat( 1 ) ) );
}

//***********************************************************************************************
//
// Sound reaction functions
//
//***********************************************************************************************

void Actor::NoPainSounds( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_NO_PAIN_SOUNDS, qtrue );
}

void Actor::HeardSound( Event *ev ) {
	Vector location;

	location = ev->GetVector( 2 );

	Stimuli( STIMULI_SOUND, location );
}

qboolean Actor::IgnoreSounds( void ) {
	if ( GetActorFlag( ACTOR_FLAG_NEVER_IGNORE_SOUNDS ) )
		return qfalse;

	if ( currentEnemy && flags & FL_THINK )
		return qtrue;

	if ( !( stimuli & STIMULI_SOUND ) )
		return qtrue;

	return qfalse;
}

void Actor::NeverIgnoreSounds( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_NEVER_IGNORE_SOUNDS, qtrue );
}

//***********************************************************************************************
//
// Pain and death related functions
//
//***********************************************************************************************

void Actor::Pain( Event *ev ) {
	float   damage;
	Entity *ent;
	int     mod;
	Vector  direction;
	Vector  position;
	Vector  dir;
	int     i;

	damage = ev->GetFloat( 1 );
	ent = ev->GetEntity( 2 );
	mod = ev->GetInteger( 3 );
	position = ev->GetVector( 4 );
	direction = ev->GetVector( 5 );

	// Add to the players action level

	if ( damage && !deadflag && ent && ent->isSubclassOf( Player ) ) {
		Player *player = (Player *)ent;

		player->IncreaseActionLevel( damage / 4 );
	}

	if ( deadflag )
		return;

	if ( damage > 0 && next_pain_sound_time <= level.time && !GetActorFlag( ACTOR_FLAG_NO_PAIN_SOUNDS ) ) {
		next_pain_sound_time = level.time + 0.4 + G_Random( 0.2 );
		BroadcastSound();
	}

	if ( !GetActorFlag( ACTOR_FLAG_ALLOWED_TO_KILL ) && ent && ent->isSubclassOf( Player ) ) {
		if ( damage >= pain_threshold )
			G_MissionFailed();
	} else {
		if ( ShouldAttackEntity( ent ) )
			Stimuli( STIMULI_PAIN, ent, qtrue );
		else
			StimuliNoAttack( STIMULI_PAIN );
	}

	if ( mod == MOD_BULLET && behavior && currentBehavior == "Pain" ) {
		bullet_hits++;
	}

	// Determine which pain flags to set

	AddStateFlag( STATE_FLAG_SMALL_PAIN );

	if ( damage < pain_threshold ) {
		if ( G_Random( 1 ) < damage / pain_threshold ) {
			if ( means_of_death == MOD_SWORD || means_of_death == MOD_AXE || means_of_death == MOD_FIRESWORD ||
				means_of_death == MOD_ELECTRICSWORD )
				pain_type = PAIN_BIG;
			else
				pain_type = PAIN_SMALL;
			AddStateFlag( STATE_FLAG_IN_PAIN );
		}
	} else {
		pain_type = PAIN_BIG;
		AddStateFlag( STATE_FLAG_IN_PAIN );
	}

	for ( i = 0; i < numchildren; i++ ) {
		Entity *child;

		child = G_GetEntity( children[i] );

		if ( child && child->isSubclassOf( Actor ) )
			child->Damage( ent, ent, damage * 0.25f, vec_zero, vec_zero, vec_zero, 0, 0, MOD_IMPALE );
	}

	// Determine pain angles

	if ( Vector( position - centroid ).length() > 1 )
		dir = centroid - position;
	else
		dir = direction;

	dir = dir * -1;

	pain_angles = dir.toAngles();

	pain_angles[YAW] = AngleNormalize180( angles[YAW] - pain_angles[YAW] );
	pain_angles[PITCH] = AngleNormalize180( angles[PITCH] - pain_angles[PITCH] );
}

void Actor::StunEvent( Event *ev ) {
	float time;

	time = ev->GetFloat( 1 );

	SetActorFlag( ACTOR_FLAG_STUNNED, qtrue );

	stunned_end_time = level.time + time;
}

void Actor::CheckStun( void ) {
	if ( GetActorFlag( ACTOR_FLAG_STUNNED ) && stunned_end_time <= level.time )
		SetActorFlag( ACTOR_FLAG_STUNNED, qfalse );
}

void Actor::Dead( Event *ev ) {
	str    new_anim_name;
	str    anim_name;
	State *new_state;

	if ( statemap ) {
		new_state = statemap->FindState( "DEATH2" );

		if ( new_state && ( ( new_state = new_state->Evaluate( *this, &conditionals ) ) != NULL ) ) {
			new_anim_name = new_state->getLegAnim( *this, &conditionals );

			if ( new_anim_name.length() > 0 )
				anim_name = new_anim_name;

			if ( anim_name.length() > 0 ) {
				SetAnim( anim_name );
				ChangeAnim();
			}
		} else if ( !( edict->s.renderfx2 & RF2_FROZEN ) || ( means_of_death != MOD_ICEWAND ) ) {
			// stop animating
			StopAnimatingAtEnd();
		}
	}

	edict->s.eFlags |= EF_DONT_PROCESS_COMMANDS;

	if ( !groundentity && ( velocity != vec_zero ) && ( movetype != MOVETYPE_STATIONARY ) ) {
		// wait until we hit the ground
		PostEvent( EV_Actor_Dead, FRAMETIME );
		return;
	}

	// don't allow them to fly, think, or swim anymore
	flags &= ~( FL_THINK | FL_SWIM | FL_FLY );

	deadflag = DEAD_DEAD;
	setMoveType( MOVETYPE_NONE );
	setOrigin( origin );

	if ( trigger ) {
		trigger->ProcessEvent( EV_Remove );
	}

	if ( mana_model.length() ) {
		Vector    end;
		Mana     *mana;
		trace_t   trace;
		PathNode *node;

		mana = new Mana( qtrue );
		mana->setModel( mana_model );
		mana->setMoveType( MOVETYPE_TOSS );
		mana->CancelEventsOfType( EV_ProcessInitCommands );
		mana->ProcessInitCommands( mana->edict->s.modelindex );
		mana->CancelEventsOfType( EV_Item_DropToFloor );
		mana->setAngles( Vector( 0, 0, 0 ) );
		mana->setSolidType( SOLID_BBOX );
		mana->edict->clipmask = MASK_SHOT;
		mana->setSize( mana->mins, mana->maxs );
		mana->origin = origin + Vector( 0, 0, maxs.z + 1 );

		end = mana->origin;
		end.z -= 128;
		trace = G_Trace( mana->origin, mana->mins, mana->maxs, end, NULL, MASK_DEADSOLID, qfalse, "monster mana" );

		if ( trace.fraction == 1 ) {
			node = PathManager.NearestNode( mana->origin );

			if ( node && ( ( node->origin - mana->origin ).length() < 512 ) ) {
				mana->origin = node->origin;
			}
		}

		mana->droptofloor( 64 );
		mana->setOrigin( origin );
		mana->origin.copyTo( mana->edict->s.origin2 );
		mana->RandomAnimate( "grow" );
	}

	if ( ( GetActorFlag( ACTOR_FLAG_DEATHFADE ) || GetActorFlag( ACTOR_FLAG_DEATHSHRINK ) || GetActorFlag( ACTOR_FLAG_DEATHSINK ) ) &&
		( NumInventoryItems() <= 1 ) ) {
		PostEvent( EV_Actor_Fade, deathfade_delay );
	}
}

void Actor::KilledEffects( Entity *attacker ) {
	Entity *ent;
	Event  *event;
	str     target_name;

	//
	// kill the killtargets
	//
	target_name = KillTarget();
	if ( target_name && strcmp( target_name, "" ) ) {
		ent = NULL;
		do {
			ent = G_FindTarget( ent, target_name );
			if ( !ent ) {
				break;
			}
			ent->PostEvent( EV_Remove, 0 );
		} while ( 1 );
	}

	//
	// fire targets
	//
	target_name = Target();
	if ( target_name && strcmp( target_name, "" ) ) {
		ent = NULL;
		do {
			ent = G_FindTarget( ent, target_name );
			if ( !ent ) {
				break;
			}

			event = new Event( EV_Activate );
			event->AddEntity( attacker );
			ent->PostEvent( event, 0 );
		} while ( 1 );
	}
	//
	// see if we have a kill_thread
	//
	if ( kill_thread.length() > 1 ) {
		CThread *thread;

		thread = ExecuteThread( kill_thread );
		if ( !thread ) {
			warning( "Killed", "could not process kill_thread" );
		}
	}
}

void Actor::Killed( Event *ev ) {
	ClassDef *cls;
	str       deathanim;
	str       newdeathanim;
	Entity   *attacker;

	attacker = ev->GetEntity( 1 );

	if ( !GetActorFlag( ACTOR_FLAG_ALLOWED_TO_KILL ) && attacker && attacker->isSubclassOf( Player ) )
		G_MissionFailed();

	// Update boss health if necessary

	if ( GetActorFlag( ACTOR_FLAG_UPDATE_BOSS_HEALTH ) && max_boss_health ) {
		char bosshealth_string[20];
		sprintf( bosshealth_string, "%.5f", health / max_boss_health );
		gi.cvar_set( "bosshealth", bosshealth_string );
	}

	if ( next_pain_sound_time <= level.time && !GetActorFlag( ACTOR_FLAG_NO_PAIN_SOUNDS ) ) {
		next_pain_sound_time = level.time + 0.4 + G_Random( 0.2 );
		BroadcastSound();
	}

	if ( !GetActorFlag( ACTOR_FLAG_DIE_COMPLETELY ) ) {
		KilledEffects( attacker );
		return;
	}

	// See if means of death should be bumped up from MOD_BULLET to MOD_FAST_BULLET

	if ( means_of_death == MOD_BULLET ) {
		if ( bullet_hits < 5 )
			bullet_hits = 0;

		if ( G_Random( 100 ) < bullet_hits * 10 )
			means_of_death = MOD_FAST_BULLET;
	}

	// Make sure all bones are put back in their normal positions

	if ( edict->s.bonemod[ACTOR_MOUTH_TAG].tag != -1 )
		SetControllerAngles( ACTOR_MOUTH_TAG, vec_zero );

	if ( edict->s.bonemod[ACTOR_HEAD_TAG].tag != -1 )
		SetControllerAngles( ACTOR_HEAD_TAG, vec_zero );

	if ( edict->s.bonemod[ACTOR_TORSO_TAG].tag != -1 )
		SetControllerAngles( ACTOR_TORSO_TAG, vec_zero );

	// Stop behavior

	cls = getClass( "idle" );
	SetBehavior( (Behavior *)cls->newInstance() );

	KilledEffects( attacker );

	// don't allow them to fly or swim anymore
	flags &= ~( FL_SWIM | FL_FLY );

	deadflag = DEAD_DYING;

	groundentity = NULL;
	lastgroundentity = NULL;

	edict->svflags |= SVF_DEADMONSTER;

	if ( !GetActorFlag( ACTOR_FLAG_STAYSOLID ) ) {
		edict->clipmask = MASK_DEADSOLID;

		if ( edict->solid != SOLID_NOT )
			setContents( 0 );
	}

	// Stop the actor from talking

	if ( GetActorFlag( ACTOR_FLAG_DIALOG_PLAYING ) ) {
		CancelEventsOfType( EV_SetControllerAngles );
		StopSound( CHAN_DIALOG );
	}

	// Setup the default death animation

	deathanim = "death";

	// See if this actor has a death state in its state machine

	if ( statemap ) {
		int    count = 0;
		State *temp_state;
		State *last_temp_state = NULL;
		str    temp_anim;

		temp_state = statemap->FindState( "DEATH" );

		if ( temp_state ) {
			do {
				count++;
				if ( count > 10 ) {
					gi.Error( ERR_DROP, "Stopping due to possible infinite state loop in death state\n" );
					break;
				}

				// Process the current state

				if ( last_temp_state != temp_state ) {
					// Get the new animation name

					temp_anim = temp_state->getLegAnim( *this, &conditionals );

					if ( temp_anim.length() )
						newdeathanim = temp_anim;

					// Process exit commands of the last state

					if ( last_temp_state )
						last_temp_state->ProcessExitCommands( this );

					// Process the entry commands of the new state

					temp_state->ProcessEntryCommands( this );
				}

				// Determine the next state to go to

				last_temp_state = temp_state;
				temp_state = temp_state->Evaluate( *this, &conditionals );
			} while ( last_temp_state != temp_state );
		}

		if ( newdeathanim.length() > 0 && HasAnim( newdeathanim.c_str() ) )
			deathanim = newdeathanim;
	}

	// Play the death animation

	SetAnim( deathanim, EV_Actor_Dead );
	ChangeAnim();

	// See if we were spawned by another actor

	if ( spawnparent ) {
		spawnparent->num_of_spawns--;
	}

	// See if we should notify others

	if ( GetActorFlag( ACTOR_FLAG_NOTIFY_OTHERS_AT_DEATH ) )
		NotifyOthersOfDeath();

	SpawnItems();
}

void Actor::SetDieCompletely( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DIE_COMPLETELY, (qboolean)ev->GetBoolean( 1 ) );
}

void Actor::SetBleedAfterDeath( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_BLEED_AFTER_DEATH, (qboolean)ev->GetBoolean( 1 ) );
}

void Actor::SpawnGib( Event *ev ) {
	RealSpawnGib( qfalse, ev );
}

void Actor::SpawnGibAtTag( Event *ev ) {
	RealSpawnGib( qtrue, ev );
}

void Actor::RealSpawnGib( qboolean use_tag, Event *ev ) {
	str           tag_name;
	Gib          *gib;
	Mover        *ent = NULL;
	Vector        final_gib_offset;
	Vector        orig;
	Vector        dir;
	int           current_arg;
	float         final_pitch;
	float         vel;
	trace_t       trace;
	float         time;
	float         pitch_change;
	float         pitch_vel;
	str           attach_tag_name;
	Vector        offset;
	str           cap_name;
	str           anim_name;
	float         width;
	const char   *current_arg_str;
	int           current_surface;
	const char   *current_surface_name;
	qboolean      use_blood;
	str           blood_name;
	str           blood_splat_name;
	str           blood_model_name;
	float         blood_splat_size;
	Vector        gib_mins;
	Vector        gib_maxs;
	float         m;
	qboolean      at_least_one_visible_surface = qfalse;
	int           surface_length;
	int           tagnum;
	orientation_t orient;
	float         raw_offset;
	Vector        raw_offset_dir;
	Vector        real_tag_pos;
	Vector        real_tag_dir;
	Vector        real_tag_angles;
	str           seed;

	SetActorFlag( ACTOR_FLAG_SPAWN_FAILED, qtrue );

	if ( !com_blood->integer )
		return;

	if ( GetActorFlag( ACTOR_FLAG_FADING_OUT ) )
		return;

	if ( ev->NumArgs() < 5 )
		return;

	if ( use_tag ) {
		attach_tag_name = ev->GetString( 1 );
		raw_offset = ev->GetFloat( 2 );
		width = ev->GetFloat( 3 );

		// Get all the tag information

		tagnum = gi.Tag_NumForName( edict->s.modelindex, attach_tag_name.c_str() );

		if ( tagnum == -1 )
			return;

		GetRawTag( tagnum, &orient );
		GetTag( tagnum, &real_tag_pos, &real_tag_dir );

		real_tag_angles = real_tag_dir.toAngles();

		// Determine the final pitch of the gib

		final_pitch = AngleNormalize180( angles[PITCH] - real_tag_angles[PITCH] );

		// Determine the offset of the gib

		raw_offset_dir = orient.axis[0];

		offset = orient.origin;
		offset += raw_offset * raw_offset_dir;
		MatrixTransformVector( offset, orientation, orig );
		orig += origin;
	} else {
		offset = ev->GetVector( 1 );
		final_pitch = ev->GetFloat( 2 );
		width = ev->GetFloat( 3 );

		MatrixTransformVector( offset, orientation, orig );
		orig += origin;
	}

	// Determine the mass

	m = mass;

	if ( m < 50 )
		m = 50;
	else if ( m > 250 )
		m = 250;

	// Determine which blood spurt & splat to use for the gib

	blood_name = GetBloodSpurtName();
	blood_splat_name = GetBloodSplatName();
	blood_splat_size = GetBloodSplatSize();

	if ( blood_name.length() && blood_splat_name.length() )
		use_blood = qtrue;
	else
		use_blood = qfalse;

	if ( GetActorFlag( ACTOR_FLAG_BLEED_AFTER_DEATH ) )
		blood_model_name = blood_model;

	// Get the mins and maxs for this gib

	gib_mins = Vector( -width, -width, -width );
	gib_maxs = Vector( width, width, width );

	// Make sure we can spawn in a gib here

	trace = G_Trace( orig, gib_mins, gib_maxs, orig, NULL, MASK_DEADSOLID, qfalse, "spawngib" );

	if ( trace.allsolid || trace.startsolid )
		return;

	// Make sure at least one of the surfaces is not hidden

	for ( current_arg = 5; current_arg <= ev->NumArgs(); current_arg++ ) {
		current_arg_str = ev->GetString( current_arg );

		for ( current_surface = 0; current_surface < numsurfaces; current_surface++ ) {
			current_surface_name = gi.Surface_NumToName( edict->s.modelindex, current_surface );

			if ( current_arg_str[strlen( current_arg_str ) - 1] == '*' )
				surface_length = strlen( current_arg_str ) - 1;
			else
				surface_length = strlen( current_arg_str );

			if ( Q_stricmpn( current_surface_name, current_arg_str, surface_length ) == 0 ) {
				if ( !( edict->s.surfaces[current_surface] & MDL_SURFACE_NODRAW ) )
					at_least_one_visible_surface = qtrue;
			}
		}
	}

	if ( !at_least_one_visible_surface )
		return;

	seed = GetRandomAlias( "gibseed" );

	if ( seed.length() )
		srand( atoi( seed.c_str() ) );

	// Determine time till it hits the ground

	vel = 100 + G_Random( 200 * ( 2 - ( ( m - 50 ) / 200 ) ) );

	time = SpawnGetTime( vel, orig, gib_mins, gib_maxs );

	// Calculate the pitch change and velocity

	pitch_change = AngleNormalize180( final_pitch - angles[PITCH] );
	pitch_vel = pitch_change / time;

	// Spawn in the hidden gib

	gib = new Gib( "", use_blood, blood_name, blood_model_name, blood_splat_name, blood_splat_size, final_pitch );

	gib->setOrigin( orig );

	gib->angles[PITCH] = angles[PITCH];
	gib->angles[ROLL] = 0;

	if ( use_tag )
		gib->angles[YAW] = real_tag_angles[YAW];
	else
		gib->angles[YAW] = angles[YAW];

	gib->setAngles( gib->angles );

	gib->velocity = Vector( G_CRandom( 150 * ( 2 - ( ( m - 50 ) / 200 ) ) ), G_CRandom( 150 * ( 2 - ( ( m - 50 ) / 200 ) ) ), vel );
	gib->avelocity = Vector( pitch_vel, G_CRandom( 300 ), 0 );

	gib->setSize( gib_mins, gib_maxs );

	gib->edict->svflags |= SVF_DEADMONSTER;
	gib->edict->clipmask = MASK_DEADSOLID;

	gib->setContents( CONTENTS_SHOOTABLE_ONLY );
	gib->setSolidType( SOLID_BBOX );
	gib->link();

	// Spawn in the visible gib

	ent = new Mover;
	ent->setModel( model );

	// Make sure the init stuff in the tiki get processed now

	ent->ProcessPendingEvents();

	anim_name = ev->GetString( 5 );

	if ( anim_name.length() ) {
		ent->RandomAnimate( anim_name.c_str(), EV_StopAnimating );
	} else {
		ent->CancelPendingEvents();

		// Make sure no cleint side commands are processed

		ent->edict->s.eFlags |= EF_DONT_PROCESS_COMMANDS;

		// Set the animation to the current anim & frame of the actor

		ent->RandomAnimate( AnimName() );
		ent->SetFrame( CurrentFrame() );
	}

	ent->setAngles( angles );
	ent->bind( gib, qtrue );
	ent->gravity = 0;

	final_gib_offset = offset * -1;
	ent->setOrigin( final_gib_offset );

	ent->setMoveType( MOVETYPE_BOUNCE );
	ent->setSolidType( SOLID_NOT );
	ent->showModel();

	// Hide all of the surfaces on the gib

	ent->SurfaceCommand( "all", "+nodraw" );

	cap_name = ev->GetString( 4 );

	// Show the cap surface on the gib and the actor

	if ( cap_name.length() ) {
		ent->SurfaceCommand( cap_name.c_str(), "-nodraw" );

		SurfaceCommand( cap_name.c_str(), "-nodraw" );
	}

	// Show and hide all of the rest of the necessary surfaces

	for ( current_arg = 5; current_arg <= ev->NumArgs(); current_arg++ ) {
		current_arg_str = ev->GetString( current_arg );

		if ( current_arg_str[strlen( current_arg_str ) - 1] == '*' )
			surface_length = strlen( current_arg_str ) - 1;
		else
			surface_length = strlen( current_arg_str );

		for ( current_surface = 0; current_surface < numsurfaces; current_surface++ ) {
			current_surface_name = gi.Surface_NumToName( edict->s.modelindex, current_surface );

			if ( Q_stricmpn( current_surface_name, current_arg_str, surface_length ) == 0 ) {
				if ( !( edict->s.surfaces[current_surface] & MDL_SURFACE_NODRAW ) ) {
					// Show this surface on the gib
					ent->SurfaceCommand( current_surface_name, "-nodraw" );

					// Hide this surface on the actor
					SurfaceCommand( current_surface_name, "+nodraw" );
				}
			}
		}
	}

	// Make sure the gibs go away after a while

	if ( GetActorFlag( ACTOR_FLAG_DEATHFADE ) ) {
		ent->PostEvent( EV_Fade, 10 );
		gib->PostEvent( EV_Fade, 10.5 );
	} else if ( GetActorFlag( ACTOR_FLAG_DEATHSHRINK ) ) {
		ent->PostEvent( EV_FadeOut, 10 );
		gib->PostEvent( EV_FadeOut, 10.5 );
	} else {
		ent->PostEvent( EV_Unbind, 10 );
		ent->PostEvent( EV_DeathSinkStart, 12 );
		gib->PostEvent( EV_Remove, 10.5 );
	}

	// Mark the spawn as being successful

	SetActorFlag( ACTOR_FLAG_SPAWN_FAILED, qfalse );

	// Play the severed sound

	ent->Sound( "impact_sever", CHAN_BODY );
}

void Actor::SpawnNamedGib( Event *ev ) {
	str     gib_name;
	str     tag_name;
	Gib    *gib;
	Vector  orig;
	float   final_pitch;
	float   vel;
	trace_t trace;
	float   time;
	float   pitch_change;
	float   pitch_vel;
	float   width;
	Vector  gib_mins;
	Vector  gib_maxs;

	SetActorFlag( ACTOR_FLAG_SPAWN_FAILED, qtrue );

	if ( !com_blood->integer )
		return;

	if ( GetActorFlag( ACTOR_FLAG_FADING_OUT ) )
		return;

	// Get all of the parameters

	gib_name = ev->GetString( 1 );
	tag_name = ev->GetString( 2 );
	final_pitch = ev->GetFloat( 3 );
	width = ev->GetFloat( 4 );

	// Get the tag position

	GetTag( tag_name, &orig );

	// Get the mins and maxs for this gib

	gib_mins = Vector( -width, -width, -width );
	gib_maxs = Vector( width, width, width );

	// Make sure we can spawn in a gib here

	trace = G_Trace( orig, gib_mins, gib_maxs, orig, NULL, MASK_DEADSOLID, qfalse, "spawnnamedgib1" );

	if ( trace.allsolid || trace.startsolid )
		SetActorFlag( ACTOR_FLAG_SPAWN_FAILED, qtrue );

	// Determine time till it hits the ground

	vel = 200 + G_Random( 200 );

	time = SpawnGetTime( vel, orig, gib_mins, gib_maxs );

	pitch_change = AngleNormalize180( final_pitch - angles[PITCH] );
	pitch_vel = pitch_change / time;

	// Spawn the gib

	gib = new Gib( gib_name, qfalse, "", "", "", final_pitch );

	gib->setOrigin( orig );
	gib->setAngles( angles );

	gib->velocity = Vector( G_CRandom( 100 ), G_CRandom( 100 ), vel );
	gib->avelocity = Vector( pitch_vel, G_CRandom( 300 ), 0 );

	gib->edict->svflags |= SVF_DEADMONSTER;
	gib->edict->clipmask = MASK_DEADSOLID;

	gib->setSolidType( SOLID_BBOX );
	gib->setContents( CONTENTS_CORPSE );

	// Make sure the gib goes away after a while

	if ( GetActorFlag( ACTOR_FLAG_DEATHFADE ) )
		gib->PostEvent( EV_Fade, 10 );
	else if ( GetActorFlag( ACTOR_FLAG_DEATHSHRINK ) )
		gib->PostEvent( EV_FadeOut, 10 );
	else
		gib->PostEvent( EV_DeathSinkStart, 10 );

	// Mark the spawn as being successful

	SetActorFlag( ACTOR_FLAG_SPAWN_FAILED, qfalse );
}

void Actor::SetMaxGibs( Event *ev ) {
	gib_limit = ev->GetInteger( 1 );
}

float Actor::SpawnGetTime( float vel, Vector orig, Vector gib_mins, Vector gib_maxs ) {
	float   grav;
	Vector  end_pos;
	Vector  dir;
	float   time;
	float   other;
	trace_t trace;
	float   dist;

	grav = -sv_gravity->value;

	end_pos = orig;
	end_pos[2] = -10000;

	trace = G_Trace( orig, gib_mins, gib_maxs, end_pos, NULL, MASK_DEADSOLID, qfalse, "SpawnGetTime" );

	end_pos = trace.endpos;

	dir = end_pos - orig;
	dist = dir.length();

	time = ( ( grav / -20 ) - vel ) / grav;

	other = sqrt( ( grav / 20 + vel ) * ( grav / 20 + vel ) - ( 2 * grav * dist ) );

	time = time - other / grav;

	return time;
}

void Actor::SpawnBlood( Event *ev ) {
	str      blood_name;
	str      tag_name;
	qboolean use_last_result = qfalse;
	Event   *attach_event;

	if ( !com_blood->integer )
		return;

	blood_name = ev->GetString( 1 );
	tag_name = ev->GetString( 2 );

	// See if we care about the last spawn working or not

	if ( ev->NumArgs() > 2 )
		use_last_result = (qboolean)ev->GetBoolean( 3 );

	if ( use_last_result && GetActorFlag( ACTOR_FLAG_SPAWN_FAILED ) )
		return;

	// Spawn the blood

	attach_event = (Event *)new Event( EV_AttachModel );

	attach_event->AddString( blood_name );
	attach_event->AddString( tag_name );
	attach_event->AddInteger( 1 );
	attach_event->AddString( "" );
	attach_event->AddInteger( 0 );
	attach_event->AddInteger( 5 );
	PostEvent( attach_event, 0 );
}

void Actor::RemoveUselessBody( Event *ev ) {
	/* if ( trig )
   	{
      trig->PostEvent( EV_Remove, 0 );
		trig = NULL;
      } */

	CancelEventsOfType( EV_Sentient_UselessCheck );
	PostEvent( EV_FadeOut, 5 );
}

void Actor::SetPainThresholdEvent( Event *ev ) {
	pain_threshold = ev->GetFloat( 1 );
}

void Actor::SetKillThreadEvent( Event *ev ) {
	kill_thread = ev->GetString( 1 );
}

void Actor::DeathFadeEvent( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DEATHFADE, qtrue );

	if ( ev->NumArgs() > 0 )
		deathfade_delay = ev->GetFloat( 1 );
}

void Actor::DeathShrinkEvent( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DEATHSHRINK, qtrue );
}

void Actor::DeathSinkEvent( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DEATHSINK, qtrue );

	if ( ev->NumArgs() > 0 )
		deathfade_delay = ev->GetFloat( 1 );
}

void Actor::StaySolidEvent( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_STAYSOLID, qtrue );
}

void Actor::Suicide( Event *ev ) {
	Event   *event;
	qboolean use_last_mod;

	health = 0;

	if ( ev->NumArgs() > 0 )
		use_last_mod = (qboolean)ev->GetBoolean( 1 );
	else
		use_last_mod = qfalse;

	if ( !use_last_mod )
		means_of_death = MOD_SUICIDE;

	event = new Event( EV_Killed );
	event->AddEntity( this );
	event->AddInteger( 0 );
	event->AddEntity( this );
	event->AddInteger( MOD_SUICIDE );
	ProcessEvent( event );
}

void Actor::SetDeathSize( Event *ev ) {
	Vector  death_min;
	Vector  death_max;
	trace_t trace;

	death_min = ev->GetVector( 1 );
	death_max = ev->GetVector( 2 );

	// Make sure actor will not be stuck if we change the bounding box

	trace = G_Trace( origin, death_min, death_max, origin, this, edict->clipmask, qfalse, "Actor::SetDeathSize" );

	if ( !trace.startsolid ) {
		setSize( death_min, death_max );
		return;
	}

	// Try again, calculate a smaller death bounding box

	death_min = ( death_min + mins ) * .5;
	death_max = ( death_max + maxs ) * .5;

	trace = G_Trace( origin, death_min, death_max, origin, this, edict->clipmask, qfalse, "Actor::SetDeathSize2" );

	if ( !trace.startsolid )
		setSize( death_min, death_max );
}

void Actor::FadeEvent( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_FADING_OUT, qtrue );

	if ( GetActorFlag( ACTOR_FLAG_DEATHFADE ) )
		ProcessEvent( EV_Fade );
	else if ( GetActorFlag( ACTOR_FLAG_DEATHSHRINK ) )
		ProcessEvent( EV_FadeOut );
	else if ( GetActorFlag( ACTOR_FLAG_DEATHSINK ) )
		ProcessEvent( EV_DeathSinkStart );
	else
		SetActorFlag( ACTOR_FLAG_FADING_OUT, qfalse );
}

//***********************************************************************************************
//
// Movement functions
//
//***********************************************************************************************

void Actor::SimplePathfinding( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_SIMPLE_PATHFINDING, qtrue );
}

void Actor::SetCanWalkOnOthers( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_CAN_WALK_ON_OTHERS, qtrue );
}

void Actor::SetFeetWidth( Event *ev ) {
	feet_width = ev->GetFloat( 1 );
}

void Actor::ForwardSpeedEvent( Event *ev ) {
	forwardspeed = ev->GetFloat( 1 );
}

void Actor::SwimEvent( Event *ev ) {
	flags &= ~( FL_FLY | FL_SWIM );
	flags |= FL_SWIM;
}

void Actor::FlyEvent( Event *ev ) {
	if ( ev->NumArgs() == 0 ) {
		// Turn flying on
		flags &= ~FL_SWIM;
		flags |= FL_FLY;
	} else {
		if ( ev->GetBoolean( 1 ) ) {
			// Turn flying on
			flags &= ~FL_SWIM;
			flags |= FL_FLY;
		} else {
			// Turn flying off
			flags &= ~FL_FLY;
			angles[ROLL] = 0;
			angles[PITCH] = 0;
			setAngles( angles );
		}
	}
}

void Actor::NotLandEvent( Event *ev ) {
	flags &= FL_SWIM | FL_FLY;
}

qboolean Actor::CanMoveTo( Vector pos ) {
	Vector  min;
	trace_t trace;
	Vector  start;
	Vector  end;
	Vector  s;

	s = Vector( 0, 0, STEPSIZE );
	start = origin + s;
	end = pos + s;
	trace = G_Trace( start, mins, maxs, end, this, edict->clipmask, qfalse, "Actor::CanMoveTo" );
	if ( trace.fraction == 1 ) {
		return qtrue;
	}
	return qfalse;
}

int Actor::CheckWaterAtPos( Vector pos, int mask ) {
	Vector top;
	Vector mid;
	int    level;

	top = pos + eyeoffset;
	mid = ( pos + top ) * 0.5f;

	level = 0;
	if ( gi.pointcontents( pos, 0 ) & mask ) {
		level = 1;
		if ( gi.pointcontents( top, 0 ) & mask ) {
			level = 3;
		} else if ( gi.pointcontents( mid, 0 ) & mask ) {
			level = 2;
		}
	}

	return level;
}

qboolean Actor::CanWalkTo( Vector pos, int entnum ) {
	trace_t trace;
	Vector  dir;
	float   length;
	float   i;
	float   j;
	Vector  bottom;
	Vector  current_loc;
	Vector  last_loc;
	float   trace_step;
	float   small_trace_step;
	float   last_height;
	Vector  real_pos;

	// Calculate the real position we have to get to

	if ( entnum != ENTITYNUM_NONE ) {
		if ( g_entities[entnum].entity->stealthy )
			return qfalse;

		Vector temp_dir;
		float  temp_length;

		temp_dir = pos - origin;
		temp_length = temp_dir.length();

		temp_length -= sqrt( maxs.x * maxs.x * 2 ) + 5;

		if ( temp_length < 0 )
			temp_length = 0;

		temp_dir.normalize();
		temp_dir *= temp_length;

		real_pos = origin + temp_dir;
	} else {
		real_pos = pos;
	}

	// Do simple CanWalkTo if specified

	if ( GetActorFlag( ACTOR_FLAG_SIMPLE_PATHFINDING ) ) {
		current_loc = origin;
		current_loc[2] += STEPSIZE;
		last_loc = real_pos;
		last_loc[2] += STEPSIZE;
		trace = G_Trace( current_loc, mins, maxs, last_loc, this, MASK_PATHSOLID, qfalse, "Actor::CanWalkTo_Simple" );

		if ( trace.fraction != 1 )
			return qfalse;

		current_loc = ( real_pos + origin ) * 0.5f;
		current_loc[2] += STEPSIZE;
		last_loc = current_loc;
		last_loc[2] -= STEPSIZE * 2;
		trace = G_Trace( current_loc, mins, maxs, last_loc, this, MASK_PATHSOLID, qfalse, "Actor::CanWalkTo_Simple2" );

		if ( !( trace.fraction < 1 ) )
			return qfalse;

		return qtrue;
	}

	// Find the vector to walk

	dir = real_pos - origin;
	length = dir.length();
	dir.normalize();

	// Find the step amount

	trace_step = maxs[0] * 2;

	// Make sure trace_step is divisible by 8

	trace_step = ( (int)( trace_step / 8 ) ) * 8;

	if ( trace_step < 8 )
		trace_step = 8;

	small_trace_step = 8;

	// Test each step to see if the ground is not too far below

	last_height = origin[2];

	for ( i = 0; i < length; i += trace_step ) {
		last_loc = current_loc;

		current_loc = origin + dir * i;
		current_loc[2] = last_height + STEPSIZE;

		bottom = current_loc;

		if ( !GetActorFlag( ACTOR_FLAG_ALLOW_FALL ) )
			bottom[2] = last_height - STEPSIZE;
		else
			bottom[2] = last_height - 1000;

		trace = G_Trace( current_loc, mins, maxs, bottom, this, MASK_PATHSOLID, qfalse, "Actor::CanWalkTo1" );

		if ( !( trace.fraction == 1 || trace.startsolid || trace.allsolid ) && feet_width ) {
			Vector temp_mins;
			Vector temp_maxs;
			Vector saved_endpos;

			saved_endpos = trace.endpos;

			temp_mins[0] = -feet_width;
			temp_mins[1] = -feet_width;
			temp_mins[2] = mins[2];

			temp_maxs[0] = feet_width;
			temp_maxs[1] = feet_width;
			temp_maxs[2] = maxs[2];

			trace = G_Trace( current_loc, temp_mins, temp_maxs, bottom, this, MASK_PATHSOLID, qfalse, "Actor::CanWalkTo2" );

			saved_endpos.copyTo( trace.endpos );
		}

		if ( trace.fraction == 1 || trace.startsolid || trace.allsolid ) {
			// The wide one failed, do the small traces for this segment

			if ( i == 0 || trace_step == small_trace_step )
				return qfalse;

			for ( j = small_trace_step; j <= trace_step; j += small_trace_step ) {
				current_loc = last_loc + dir * j;
				current_loc[2] = last_height + STEPSIZE;

				bottom = current_loc;
				bottom[2] = last_height - STEPSIZE;

				trace = G_Trace( current_loc, mins, maxs, bottom, this, MASK_PATHSOLID, qfalse, "Actor::CanWalkTo3" );

				if ( trace.fraction == 1 || trace.startsolid || trace.allsolid ||
					( trace.ent && trace.ent->entity->isSubclassOf( Sentient ) && !GetActorFlag( ACTOR_FLAG_CAN_WALK_ON_OTHERS ) ) )
					return qfalse;

				if ( feet_width ) {
					Vector temp_mins;
					Vector temp_maxs;
					Vector saved_endpos;

					saved_endpos = trace.endpos;

					temp_mins[0] = -feet_width;
					temp_mins[1] = -feet_width;
					temp_mins[2] = mins[2];

					temp_maxs[0] = feet_width;
					temp_maxs[1] = feet_width;
					temp_maxs[2] = maxs[2];

					trace = G_Trace( current_loc, temp_mins, temp_maxs, bottom, this, MASK_PATHSOLID, qfalse, "Actor::CanWalkTo4" );

					saved_endpos.copyTo( trace.endpos );
				}

				last_height = trace.endpos[2];
			}
		}

		last_height = trace.endpos[2];
	}

	if ( last_height > pos.z + STEPSIZE * 2 || last_height < pos.z - STEPSIZE * 2 )
		return qfalse;

	return qtrue;
}

void Actor::CheckWater( void ) {
	Vector sample[3];
	int    cont;

	//
	// get waterlevel and type
	//
	waterlevel = 0;
	watertype = 0;

	sample[0] = origin;
	sample[2] = EyePosition();
	sample[1] = ( sample[0] + sample[2] ) * 0.5f;

	cont = gi.pointcontents( sample[0], 0 );

	if ( cont & MASK_WATER ) {
		watertype = cont;
		waterlevel = 1;
		cont = gi.pointcontents( sample[2], 0 );
		if ( cont & MASK_WATER ) {
			waterlevel = 3;
		} else {
			cont = gi.pointcontents( sample[1], 0 );
			if ( cont & MASK_WATER ) {
				waterlevel = 2;
			}
		}
	}
}

#define MAX_PITCH 75

void Actor::Accelerate( Vector steering ) {
	// limit the actor's turnrate
	if ( steering.y > turnspeed )
		steering.y = turnspeed;
	else if ( steering.y < -turnspeed )
		steering.y = -turnspeed;

	angles.y += steering.y;

	if ( frame_delta.x > 4 ) {
		// make him lean into the turn a bit
		angles.z = movespeed * ( 0.4f / 320.0f ) * steering.y;

		if ( ( flags & FL_FLY ) || ( ( flags & FL_SWIM ) && waterlevel > 0 ) ) {
			angles.z = bound( angles.z, -2, 2 );
		} else {
			angles.z = bound( angles.z, -5, 5 );
		}
	} else {
		angles.z = 0;
	}

#if 0
	if ( ( flags & FL_FLY ) || ( ( flags & FL_SWIM ) && waterlevel > 0 ) ) {
		//angles.x = bound( angles.x, -MAX_PITCH, MAX_PITCH );
	}
#endif

	setAngles( angles );
}

void Actor::CalcMove( void ) {
	if ( total_delta != vec_zero ) {
		MatrixTransformVector( total_delta, orientation, move );
		total_delta = vec_zero;
	} else {
		move = vec_zero;
	}

	// force movement if forwardspeed is set
	if ( forwardspeed ) {
		if ( move == vec_zero ) {
			move = orientation[0];
		} else {
			move.normalize();
		}

		animdir = move;
		movedir = move;
		movespeed = forwardspeed;
		move *= movespeed * FRAMETIME;
		totallen = forwardspeed;
		movevelocity = movedir * movespeed;
	}
}

void Actor::setAngles( Vector ang ) {
	Sentient::setAngles( ang );
	MatrixTransformVector( animdir, orientation, movedir );
	movevelocity = movedir * movespeed;
}

stepmoveresult_t Actor::WaterMove( void ) {
	Vector  oldorg;
	Vector  neworg;
	trace_t trace;
	int     oldwater;

	if ( ( totallen <= 0.01f ) || ( move == vec_zero ) ) {
		return STEPMOVE_OK;
	}

	// try the move
	oldorg = origin;
	neworg = origin + move;

	trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::WaterMove 1" );
	if ( trace.fraction == 0 ) {
		return STEPMOVE_STUCK;
	}

	oldwater = waterlevel;

	if ( !deadflag && trace.ent ) {
		if ( trace.ent->entity->movetype && IsEntityAlive( trace.ent->entity ) )
			AddStateFlag( STATE_FLAG_TOUCHED );

		if ( trace.ent->entity->client )
			AddStateFlag( STATE_FLAG_PLAYER_TOUCHED );
	}

	setOrigin( trace.endpos );

	CheckWater();

	// swim monsters don't exit water voluntarily
	if ( ( oldwater > 1 ) && ( waterlevel < 2 ) ) {
		waterlevel = oldwater;
		setOrigin( oldorg );
		return STEPMOVE_STUCK;
	}

	return STEPMOVE_OK;
}

stepmoveresult_t Actor::AirMove( void ) {
	Vector  oldorg;
	Vector  neworg;
	trace_t trace;
	int     oldwater;

	if ( ( totallen <= 0.01f ) || ( move == vec_zero ) ) {
		return STEPMOVE_OK;
	}

	// try the move
	oldorg = origin;
	neworg = origin + move;

	trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::AirMove 1" );
	if ( trace.fraction < 0.0001 ) {
		return STEPMOVE_BLOCKED_BY_WATER;
	}

	oldwater = waterlevel;

	if ( !deadflag && trace.ent ) {
		if ( trace.ent->entity->movetype && IsEntityAlive( trace.ent->entity ) )
			AddStateFlag( STATE_FLAG_TOUCHED );

		if ( trace.ent->entity->client )
			AddStateFlag( STATE_FLAG_PLAYER_TOUCHED );
	}

	setOrigin( trace.endpos );

	if ( !GetActorFlag( ACTOR_FLAG_IGNORE_WATER ) ) {
		CheckWater();

		// fly monsters don't enter water voluntarily
		if ( !oldwater && waterlevel ) {
			waterlevel = oldwater;
			setOrigin( oldorg );
			return STEPMOVE_STUCK;
		}
	}

	return STEPMOVE_OK;
}

stepmoveresult_t Actor::TryMove( void ) {
	Vector        oldorg;
	Vector        neworg;
	Vector        end;
	trace_t       trace;
	Door         *door;
	static Vector step( 0, 0, STEPSIZE );
	qboolean      allow_fall;
	int           contents;
	vec3_t        pos;

	// See if we should bother doing any movement

	if ( velocity != vec_zero && !deadflag ) {
		// We have a velocity so movement of the actor is done in physics
		return STEPMOVE_OK;
	}

	if ( move == vec_zero ) {
		return STEPMOVE_OK;
	}

	// Try to make the move

	oldorg = origin + step;
	neworg = oldorg + move;
	trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::TryMove 1" );

	if ( trace.startsolid ) {
		oldorg = origin;
		neworg = oldorg + move;
		trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::TryMove 1.5" );
	}

	if ( trace.startsolid || ( trace.fraction < 0.0001f ) ) {
		return STEPMOVE_STUCK;
	}

	// If we hit an entity, check what it is

	if ( !deadflag && trace.ent ) {
		// Check if we hit a door

		if ( trace.ent->entity->isSubclassOf( Door ) ) {
			door = (Door *)trace.ent->entity;
			if ( !door->locked && !door->isOpen() ) {
				return STEPMOVE_BLOCKED_BY_DOOR;
			}
		}

		if ( trace.ent->entity->movetype && IsEntityAlive( trace.ent->entity ) )
			AddStateFlag( STATE_FLAG_TOUCHED );

		if ( trace.ent->entity->client )
			AddStateFlag( STATE_FLAG_PLAYER_TOUCHED );
	}

	// Don't step down an extra step if gravity is turned off for this actor right now or the actor is dead

	if ( !GetActorFlag( ACTOR_FLAG_USE_GRAVITY ) || deadflag ) {
		// try stepping down
		oldorg = trace.endpos;
		neworg = oldorg - step;
		trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::TryMove 2" );

		if ( trace.startsolid ) {
			return STEPMOVE_STUCK;
		}

		setOrigin( trace.endpos );

		return STEPMOVE_OK;
	}

	// Step down to a step height below our original height to account for gravity

	oldorg = trace.endpos;
	neworg = oldorg - step * 2;
	trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::TryMove 3" );

	// Determine if we should allow the actor to fall

	if ( ( flags & FL_PARTIALGROUND ) ||
		( groundentity && groundentity->entity && ( groundentity->entity->isSubclassOf( Sentient ) ) ) ||
		( GetActorFlag( ACTOR_FLAG_ALLOW_FALL ) ) )
		allow_fall = qtrue;
	else
		allow_fall = qfalse;

	// Don't voluntarily step on flying monsters

	if ( trace.ent && trace.ent->entity->flags & FL_FLY && !allow_fall )
		return STEPMOVE_BLOCKED_BY_FALL;

	// Don't voluntarilty step on sentients

	if ( trace.ent && trace.ent->entity->isSubclassOf( Sentient ) &&
		!allow_fall && !GetActorFlag( ACTOR_FLAG_CAN_WALK_ON_OTHERS ) )
		return STEPMOVE_BLOCKED_BY_FALL;

	// Check if the move places us on solid ground

	if ( trace.fraction == 1 ) {
		if ( allow_fall ) {
			// don't let guys get stuck standing on other guys
			// if monster had the ground pulled out, go ahead and fall
			groundentity = NULL;
			lastgroundentity = NULL;
		} else {
			// walked off an edge
			return STEPMOVE_BLOCKED_BY_FALL;
		}
	}

	// Make sure ground is not too slopped or we will just slide off

	if ( trace.plane.normal[2] <= 0.7 && !allow_fall )
		return STEPMOVE_BLOCKED_BY_FALL;

	// If the feet width is set make sure the actor's feet are really on the ground

	if ( feet_width ) {
		Vector temp_mins;
		Vector temp_maxs;
		Vector saved_endpos;

		saved_endpos = trace.endpos;

		temp_mins[0] = -feet_width;
		temp_mins[1] = -feet_width;
		temp_mins[2] = mins[2];

		temp_maxs[0] = feet_width;
		temp_maxs[1] = feet_width;
		temp_maxs[2] = maxs[2];

		oldorg = trace.endpos;
		neworg = oldorg - step * 3;
		trace = G_Trace( oldorg, temp_mins, temp_maxs, neworg, this, edict->clipmask, qfalse, "Actor::TryMove 4" );

		// Don't voluntarilty step on sentients

		if ( trace.ent && trace.ent->entity->isSubclassOf( Sentient ) &&
			!allow_fall && !GetActorFlag( ACTOR_FLAG_CAN_WALK_ON_OTHERS ) )
			return STEPMOVE_BLOCKED_BY_FALL;

		if ( trace.fraction == 1 && !allow_fall )
			return STEPMOVE_BLOCKED_BY_FALL;

		saved_endpos.copyTo( trace.endpos );
	}

	pos[0] = trace.endpos[0];
	pos[1] = trace.endpos[1];
	pos[2] = trace.endpos[2] + mins[2] + 1;

	contents = gi.pointcontents( pos, 0 );

	if ( ( contents & CONTENTS_LAVA ) && !Immune( MOD_LAVA ) )
		return STEPMOVE_BLOCKED_BY_LAVA;

	if ( ( contents & CONTENTS_SLIME ) && !Immune( MOD_SLIME ) )
		return STEPMOVE_BLOCKED_BY_SLIME;

	if ( !( flags & FL_SWIM ) && !waterlevel && ( contents & MASK_WATER ) ) {
		if ( CheckWaterAtPos( trace.endpos, MASK_WATER ) > 2 )
			return STEPMOVE_BLOCKED_BY_WATER;
	}

	if ( ( flags & FL_SWIM ) && ( waterlevel < 2 ) && !( contents & MASK_WATER ) )
		return STEPMOVE_BLOCKED_BY_NOWATER;

	if ( !M_CheckBottomAtPos( this, trace.endpos ) )
		return STEPMOVE_BLOCKED_BY_FALL;

	// The move is ok

	setOrigin( trace.endpos );

	// Save the ground information now so we don't have to do it later

	if ( trace.fraction < 1 ) {
		groundentity = trace.ent;
		lastgroundentity = trace.ent;
		groundplane = trace.plane;
		groundcontents = trace.contents;
		last_origin = origin;
		SetActorFlag( ACTOR_FLAG_HAVE_MOVED, qtrue );
	}

	flags &= ~FL_PARTIALGROUND; // set in Actor::Think

	CheckWater();

	return STEPMOVE_OK;
}

void Actor::Push( Event *ev ) {
	Push( ev->GetVector( 1 ) );
}

qboolean Actor::Push( Vector dir ) {
	Vector        oldorg;
	Vector        neworg;
	static Vector step( 0, 0, STEPSIZE );
	trace_t       trace;
	int           i;

	if ( !GetActorFlag( ACTOR_FLAG_PUSHABLE ) )
		return qfalse;

	for ( i = 0; i < 5; i++ ) {
		oldorg = origin + step;
		neworg = oldorg + dir;

		trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::Push 1" );

		if ( trace.startsolid ) {
			oldorg = origin;
			neworg = oldorg + dir;

			trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::Push 2" );

			if ( trace.startsolid )
				return qfalse;
		}

		if ( trace.ent && trace.ent->entity->isSubclassOf( Actor ) ) {
			Actor *act = (Actor *)trace.ent->entity;
			act->Push( dir );
			continue;
		} else
			break;
	}

	if ( Vector( trace.endpos ) == oldorg )
		return qfalse;

	// Step down to a step height below our original height to account for gravity

	oldorg = trace.endpos;

	if ( flags & FL_FLY )
		neworg = oldorg - step;
	else
		neworg = oldorg - step * 2;

	trace = G_Trace( oldorg, mins, maxs, neworg, this, edict->clipmask, qfalse, "Actor::Push 3" );

	setOrigin( trace.endpos );

	return qtrue;
}

void Actor::Pushable( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_PUSHABLE, qtrue );
}

float Actor::JumpTo( Vector targ, float speed ) {
	float  traveltime;
	float  vertical_speed;
	Vector target;
	Vector dir;
	Vector xydir;

	CheckWater();
	//
	// if we got a jump, go into that mode
	//
	traveltime = 0;
	if ( speed <= 0 ) {
		speed = movespeed * 1.5f;
		if ( speed < ( 400 * gravity ) )
			speed = ( 400 * gravity );
	}

	target = targ;
	dir = target - origin;
	xydir = dir;
	xydir.z = 0;
	setAngles( xydir.toAngles() );
	traveltime = xydir.length() / speed;
	//
	// we add 16 to allow for a little bit higher
	//
	if ( waterlevel > 2 ) {
		vertical_speed = ( ( dir.z + 16 ) / traveltime ) + ( 0.5f * gravity * 60 * traveltime );
	} else {
		vertical_speed = ( ( dir.z + 16 ) / traveltime ) + ( 0.5f * gravity * sv_gravity->value * traveltime );
	}

	if ( vertical_speed < 200 )
		vertical_speed = 200;

	xydir.normalize();

	velocity = speed * xydir;
	velocity.z = vertical_speed;

	groundentity = NULL;
	lastgroundentity = NULL;

	return traveltime;
}

float Actor::JumpTo( PathNode *goal, float speed ) {
	if ( goal )
		return JumpTo( goal->origin, speed );
	else
		return 0;
}

float Actor::JumpTo( Entity *goal, float speed ) {
	if ( goal )
		return JumpTo( goal->origin, speed );
	else
		return 0;
}

//***********************************************************************************************
//
// Debug functions
//
//***********************************************************************************************

void Actor::ShowInfo( void ) {
	gi.Printf( "\nEntity #   : %d\n", entnum );
	gi.Printf( "Class ID   : %s\n", getClassID() );
	gi.Printf( "Classname  : %s\n", getClassname() );
	gi.Printf( "Name       : %s\n", name.c_str() );

	if ( part_name.length() > 0 )
		gi.Printf( "Part name  : %s\n", part_name.c_str() );

	gi.Printf( "\n" );

	gi.Printf( "Targetname : %s\n", TargetName() );
	gi.Printf( "Origin     : ( %f, %f, %f )\n", origin.x, origin.y, origin.z );
	gi.Printf( "Bounds     : Mins( %.2f, %.2f, %.2f ) Maxs( %.2f, %.2f, %.2f )\n", mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z );

	gi.Printf( "\n" );

	if ( behavior )
		gi.Printf( "Behavior   : %s\n", behavior->getClassname() );
	else
		gi.Printf( "Behavior   : NULL -- was '%s'\n", currentBehavior.c_str() );

	if ( currentState )
		gi.Printf( "State   : %s\n", currentState->getName() );
	else
		gi.Printf( "State   : NONE\n" );

	if ( GetActorFlag( ACTOR_FLAG_AI_ON ) )
		gi.Printf( "AI is ON\n" );
	else
		gi.Printf( "AI is OFF\n" );

	if ( !( permanent_stimuli & STIMULI_SIGHT ) || !( stimuli & STIMULI_SIGHT ) )
		gi.Printf( "Actor is BLIND\n" );

	if ( !( permanent_stimuli & STIMULI_SOUND ) || !( stimuli & STIMULI_SOUND ) )
		gi.Printf( "Actor is DEAF\n" );

	if ( flags & FL_THINK )
		gi.Printf( "Think is ON\n" );
	else
		gi.Printf( "Think is OFF\n" );

	if ( mode == ACTOR_MODE_IDLE )
		gi.Printf( "Mode : IDLE\n" );
	else if ( mode == ACTOR_MODE_AI )
		gi.Printf( "Mode : AI\n" );
	else if ( mode == ACTOR_MODE_SCRIPT )
		gi.Printf( "Mode : SCRIPT\n" );
	else if ( mode == ACTOR_MODE_TALK )
		gi.Printf( "Mode : TALK\n" );

	gi.Printf( "\n" );

	gi.Printf( "Actortype  : %d\n", actortype );

	gi.Printf( "Model      : %s\n", model.c_str() );
	gi.Printf( "Anim       : %s\n", animname.c_str() );
	gi.Printf( "Movespeed  : %.2f\n", movespeed );
	gi.Printf( "Health     : %f\n", health );

	gi.Printf( "\ncurrentEnemy: " );
	if ( currentEnemy ) {
		gi.Printf( "%d : '%s'\n", currentEnemy->entnum, currentEnemy->targetname.c_str() );
	} else {
		gi.Printf( "None\n" );
	}

	gi.Printf( "actortype: %d\n", actortype );

	switch ( deadflag ) {
	case DEAD_NO:
		gi.Printf( "deadflag: NO\n" );
		break;
	case DEAD_DYING:
		gi.Printf( "deadflag: DYING\n" );
		break;
	case DEAD_DEAD:
		gi.Printf( "deadflag: DEAD\n" );
		break;
	case DEAD_RESPAWNABLE:
		gi.Printf( "deadflag: RESPAWNABLE\n" );
		break;
	}

	gi.Printf( "\n" );
	if ( behavior ) {
		gi.Printf( "Behavior Info:\n" );
		gi.Printf( "Game time: %f\n", level.time );
		behavior->ShowInfo( *this );
		gi.Printf( "\n" );
	}
}

//***********************************************************************************************
//
// Stimuli functions
//
//***********************************************************************************************

void Actor::TurnAIOn( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_AI_ON, qtrue );
	stimuli = STIMULI_ALL;
}

void Actor::TurnAIOff( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_AI_ON, qfalse );
	stimuli = STIMULI_NONE;

	if ( mode == ACTOR_MODE_AI ) {
		// Ai is currently on, get out of AI mode
		gi.DPrintf( "Forcing an actor (#%d, %s) out of AI mode, this can be dangerous.\n", entnum, name.c_str() );
		EndMode();
	}
}

void Actor::Deaf( Event *ev ) {
	stimuli &= ~STIMULI_SOUND;
}

void Actor::PermanentDeaf( Event *ev ) {
	permanent_stimuli &= ~STIMULI_SOUND;
}

void Actor::PermanentBlind( Event *ev ) {
	permanent_stimuli &= ~STIMULI_SIGHT;
}

qboolean Actor::IsBlind( void ) {
	return (qboolean)( !( permanent_stimuli & STIMULI_SIGHT ) || !( stimuli & STIMULI_SIGHT ) );
}

void Actor::Dumb( Event *ev ) {
	stimuli &= ~STIMULI_SOUND;
	stimuli &= ~STIMULI_SIGHT;
}

bool Actor::RespondToStimuli( int new_stimuli ) {
	return ( ( ( new_stimuli & stimuli ) && ( new_stimuli & permanent_stimuli ) ) || ( new_stimuli == STIMULI_SCRIPT ) );
}

void Actor::Stimuli( int new_stimuli, Entity *ent, qboolean force ) {
	if ( RespondToStimuli( new_stimuli ) ) {
		MakeEnemy( ent, force );
		Wakeup();
		ActivateAI();
	}
}

void Actor::Stimuli( int new_stimuli, Vector pos ) {
	if ( RespondToStimuli( new_stimuli ) ) {
		// Investigate the position

		if ( !GetActorFlag( ACTOR_FLAG_NOISE_HEARD ) ) {
			noise_position = pos;
			SetActorFlag( ACTOR_FLAG_NOISE_HEARD, qtrue );
			noise_time = level.time;
		}

		Wakeup();
		ActivateAI();
	}
}

void Actor::StimuliNoAttack( int new_stimuli ) {
	if ( RespondToStimuli( new_stimuli ) ) {
		Wakeup();
		ActivateAI();
	}
}

void Actor::ActivateAI( void ) {
	if ( !statemap )
		return;

	StartMode( ACTOR_MODE_AI );

	stimuli = STIMULI_ALL;

	last_time_active = level.time;

	if ( actorthread ) {
		actorthread = NULL;
	}
}

void Actor::SetIdleThread( Event *ev ) {
	idle_thread = ev->GetString( 1 );
}

//***********************************************************************************************
//
// Targeting functions
//
//***********************************************************************************************

void AI_TargetPlayer( void ) {
	int     i;
	int     n;
	Entity *player;
	Actor  *ent;

	// don't target while player is not in the game or he's in notarget
	player = g_entities[0].entity;
	if ( !player || ( player->flags & FL_NOTARGET ) ) {
		return;
	}

	// process the list in reverse order in case SleepList is changed
	n = SleepList.NumObjects();
	for ( i = n; i > 0; i-- ) {
		ent = SleepList.ObjectAt( i );

		if ( gi.inPVS( player->centroid, ent->centroid ) ) {
			if ( !ent->currentEnemy && ent->Hates( player ) && !ent->IsBlind() && ent->CanReallySee( player ) ) {
				ent->Stimuli( STIMULI_SIGHT, player );
			} else {
				if ( world->farplane_distance == 0 || Distance( player->centroid, ent->centroid ) < world->farplane_distance )
					ent->Wakeup();
			}
		}
	}
}

//***********************************************************************************************
//
// Actor checks
//
//***********************************************************************************************

qboolean Actor::checkanimname( Conditional &condition ) {
	str anim_name_test;
	int use_length;
	int result;

	anim_name_test = condition.getParm( 1 );

	if ( condition.numParms() > 1 )
		use_length = atoi( condition.getParm( 2 ) );
	else
		use_length = 0;

	if ( use_length )
		result = strncmp( animname.c_str(), anim_name_test.c_str(), anim_name_test.length() );
	else
		result = strcmp( animname.c_str(), anim_name_test.c_str() );

	return (qboolean)( result == 0 );
}

qboolean Actor::checkinactive( Conditional &condition ) {
	return GetActorFlag( ACTOR_FLAG_INACTIVE );
}

qboolean Actor::checkanimdone( Conditional &condition ) {
	return GetActorFlag( ACTOR_FLAG_ANIM_DONE );
}

qboolean Actor::checkdead( Conditional &condition ) {
	return (qboolean)( deadflag != 0 );
}

qboolean Actor::checkreadytodie( Conditional &condition ) {
	return ready_to_die;
}

qboolean Actor::checkhaveenemy( Conditional &condition ) {
	return (qboolean)IsEntityAlive( currentEnemy );
}

qboolean Actor::checkenemydead( Conditional &condition ) {
	if ( currentEnemy && ( currentEnemy->deadflag || currentEnemy->health <= 0 ) )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkenemynoclip( Conditional &condition ) {
	if ( currentEnemy && currentEnemy->movetype == MOVETYPE_NOCLIP )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkcanseeenemy( Conditional &condition ) {
	qboolean use_fov = qtrue;
	qboolean can_see;
	qboolean in_fov;

	if ( condition.numParms() > 0 )
		use_fov = (qboolean)atoi( condition.getParm( 1 ) );

	// See if we should check again

	if ( !( canseeenemy_time > level.time ) ) {
		can_see = qtrue;
		in_fov = qtrue;

		// Check to see if we can see enemy

		if ( !IsEntityAlive( currentEnemy ) ) {
			can_see = qfalse;
			in_fov = qfalse;
		}

		if ( can_see && currentEnemy->stealthy )
			can_see = qfalse;

		if ( can_see && !WithinVisionDistance( currentEnemy ) )
			can_see = qfalse;

		if ( can_see && !CanSeeFrom( origin, currentEnemy ) )
			can_see = qfalse;

		if ( in_fov && !InFOV( currentEnemy ) )
			in_fov = qfalse;

		// Save can see info

		SetActorFlag( ACTOR_FLAG_LAST_CANSEEENEMY, (qboolean)( can_see && in_fov ) );
		SetActorFlag( ACTOR_FLAG_LAST_CANSEEENEMY_NOFOV, can_see );

		// Save the last known position of our enemy

		if ( can_see && in_fov ) {
			last_known_enemy_pos = currentEnemy->centroid;
			last_seen_enemy_time = level.time;
		}

		canseeenemy_time = level.time + 0.2f + G_Random( 0.1f );
	}

	if ( use_fov )
		return GetActorFlag( ACTOR_FLAG_LAST_CANSEEENEMY );
	else
		return GetActorFlag( ACTOR_FLAG_LAST_CANSEEENEMY_NOFOV );
}

qboolean Actor::checkenemycanseeme( Conditional &condition ) {
	return EnemyCanSeeMeFrom( origin );
}

qboolean Actor::checkcanblindfire( Conditional &condition ) {
	trace_t trace;

	if ( !currentEnemy )
		return qfalse;

	trace = G_Trace( centroid, mins, maxs, last_known_enemy_pos, this, CONTENTS_SOLID, qfalse, "Actor::checkcanblindfire" );

	return (qboolean)( !trace.startsolid && !trace.allsolid && !( trace.fraction < 1 ) );
}

qboolean Actor::checkenemylastseentime( Conditional &condition ) {
	if ( !last_seen_enemy_time || ( last_seen_enemy_time > level.time ) )
		return qfalse;

	if ( !IsEntityAlive( currentEnemy ) )
		return qfalse;

	if ( condition.numParms() > 0 ) {
		float time;

		time = atof( condition.getParm( 1 ) );

		if ( level.time - last_seen_enemy_time <= time )
			return qtrue;
	} else {
		warning( "checkenemylastseentime", "expecting a time value, got none\n" );
	}

	return qfalse;
}

qboolean Actor::checkcanshootenemy( Conditional &condition ) {
	str tag_name;

	if ( !currentEnemy )
		return qfalse;

	if ( currentEnemy->stealthy )
		return qfalse;

	if ( condition.numParms() > 0 )
		tag_name = condition.getParm( 1 );
	else
		tag_name = "tag_barrel";

	return (qboolean)( checkcanseeenemy( condition ) && TestAttack( tag_name ) );
}

qboolean Actor::checkenemyinfov( Conditional &condition ) {
	float check_fov;
	float check_fovdot;

	if ( !currentEnemy )
		return qfalse;

	if ( condition.numParms() > 0 ) {
		check_fov = atof( condition.getParm( 1 ) );
		check_fovdot = cos( check_fov * 0.5 * M_PI / 180.0 );

		return InFOV( currentEnemy->centroid, check_fov, check_fovdot );
	} else {
		return InFOV( currentEnemy );
	}
}

qboolean Actor::checkenemyonground( Conditional &condition ) {
	if ( !currentEnemy )
		return qfalse;

	if ( currentEnemy->groundentity )
		return qtrue;
	else
		return qfalse;
}

qboolean Actor::checkenemyrelativeyaw( Conditional &condition ) {
	Vector dir;
	Vector dir_angles;
	float  relative_yaw;
	float  check_yaw;
	Vector temp_angles;

	if ( !currentEnemy )
		return qfalse;

	check_yaw = atof( condition.getParm( 1 ) );

	dir = origin - currentEnemy->origin;

	dir_angles = dir.toAngles();

	temp_angles = currentEnemy->angles;

	relative_yaw = AngleNormalize180( currentEnemy->angles[YAW] - dir_angles[YAW] );

	if ( relative_yaw < check_yaw )
		return qtrue;
	else
		return qfalse;
}

qboolean Actor::checkcanjumptoenemy( Conditional &condition ) {
	return (qboolean)( currentEnemy && CanWalkTo( currentEnemy->origin, currentEnemy->entnum ) );
}

qboolean Actor::checkcanflytoenemy( Conditional &condition ) {
	trace_t trace;

	if ( !currentEnemy )
		return qfalse;

	trace = G_Trace( origin, mins, maxs, currentEnemy->centroid, this, edict->clipmask, qfalse, "Actor::checkcanflytoenemy" );

	if ( trace.startsolid || trace.allsolid )
		return qfalse;

	if ( trace.entityNum == currentEnemy->entnum )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkenemywater( Conditional &condition ) {
	int level;

	level = 0;
	if ( condition.numParms() > 0 )
		level = atof( condition.getParm( 1 ) );

	if ( currentEnemy && ( currentEnemy->waterlevel > level ) )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkinpain( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_IN_PAIN );
}

qboolean Actor::checksmallpain( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_SMALL_PAIN );
}

qboolean Actor::checkpainyaw( Conditional &condition ) {
	float check_yaw;

	check_yaw = atof( condition.getParm( 1 ) );

	if ( pain_angles[YAW] <= check_yaw )
		return qtrue;
	else
		return qfalse;
}

qboolean Actor::checkpainpitch( Conditional &condition ) {
	float check_pitch;

	check_pitch = atof( condition.getParm( 1 ) );

	if ( pain_angles[PITCH] <= check_pitch )
		return qtrue;
	else
		return qfalse;
}

qboolean Actor::checkstunned( Conditional &condition ) {
	return GetActorFlag( ACTOR_FLAG_STUNNED );
}

qboolean Actor::checkfinished( Conditional &condition ) {
	return GetActorFlag( ACTOR_FLAG_FINISHED );
}

qboolean Actor::checkmeleehit( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_MELEE_HIT );
}

qboolean Actor::checkblockedhit( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_BLOCKED_HIT );
}

qboolean Actor::checkblocked( Conditional &condition ) {
	if ( attack_blocked && attack_blocked_time + .75 > level.time )
		return qtrue;
	else
		return qfalse;
}

qboolean Actor::checkonfire( Conditional &condition ) {
	return on_fire;
}

qboolean Actor::checkotherdied( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_OTHER_DIED );
}

qboolean Actor::checkstuck( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_STUCK );
}

qboolean Actor::checknopath( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_NO_PATH );
}

qboolean Actor::checkbehaviordone( Conditional &condition ) {
	return (qboolean)( behavior == NULL );
}

qboolean Actor::checktimedone( Conditional &condition ) {
	return (qboolean)( GetActorFlag( ACTOR_FLAG_STATE_DONE_TIME_VALID ) && ( state_done_time < level.time ) );
}

qboolean Actor::checkdone( Conditional &condition ) {
	return (qboolean)( checkbehaviordone( condition ) || checktimedone( condition ) );
}

qboolean Actor::checkaltitude( Conditional &condition ) {
	float   altitude;
	trace_t trace;
	Vector  end;

	altitude = atof( condition.getParm( 1 ) );

	end = origin;
	end.z -= 8092;

	trace = G_Trace( origin, vec_zero, vec_zero, end, this, edict->clipmask, qfalse, "Actor::checkaltitude" );

	if ( !trace.startsolid && !trace.allsolid && ( altitude < origin.z - trace.endpos[2] ) )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkenemyrange( Conditional &condition ) {
	float range;
	float min_height;
	float max_height;

	range = atof( condition.getParm( 1 ) );

	if ( condition.numParms() > 1 )
		max_height = atof( condition.getParm( 2 ) );
	else
		max_height = 0;

	if ( condition.numParms() > 2 )
		min_height = atof( condition.getParm( 3 ) );
	else
		min_height = -max_height;

	return EntityInRange( currentEnemy, range, min_height, max_height );
}

qboolean Actor::checkplayerrange( Conditional &condition ) {
	float   range;
	float   height;
	Entity *player;

	range = atof( condition.getParm( 1 ) );

	if ( condition.numParms() == 2 )
		height = atof( condition.getParm( 2 ) );
	else
		height = 0;

	player = g_entities[0].entity;

	return EntityInRange( player, range, -height, height );
}

qboolean Actor::checkmovingactorrange( Conditional &condition ) {
	float      range;
	float      height = 0;
	float      height_diff;
	Entity    *ent_in_range;
	int        i;
	Vector     delta;
	float      r2;
	gentity_t *ed;
	float      smallest_dist2;
	float      dist2;

	// Get distances
	range = atof( condition.getParm( 1 ) );

	if ( condition.numParms() == 2 ) {
		height = atof( condition.getParm( 2 ) );
	}

	r2 = range * range;

	if ( actorrange_time > level.time && height == last_height ) {
		ent_in_range = last_ent;

		if ( IsEntityAlive( ent_in_range ) ) {
			delta = origin - ent_in_range->centroid;

			if ( height ) {
				height_diff = delta[2];
				delta[2] = 0;

				if ( ( height_diff < -height ) || ( height_diff > height ) )
					return qfalse;
			}

			// dot product returns length squared
			if ( ( ( delta * delta ) <= r2 ) && CanSee( ent_in_range ) )
				return qtrue;
		}

		return qfalse;
	}

	actorrange_time = level.time + 0.2f + G_Random( 0.1f );

	last_height = height;
	last_ent = NULL;

	smallest_dist2 = 99999999;

	// See if any clients are in range
	for ( i = 0; i < game.maxclients; i++ ) {
		ed = &g_entities[i];

		if ( !ed->inuse || !ed->entity ) {
			continue;
		}

		ent_in_range = ed->entity;

		if ( IsEntityAlive( ent_in_range ) ) {
			delta = origin - ent_in_range->centroid;

			if ( height > 0 ) {
				height_diff = delta[2];

				if ( ( height_diff < -height ) || ( height_diff > height ) ) {
					continue;
				}

				delta[2] = 0;
			}

			// dot product returns length squared

			dist2 = delta * delta;

			if ( ( dist2 <= r2 ) && CanSee( ent_in_range ) ) {
				if ( dist2 < smallest_dist2 ) {
					smallest_dist2 = dist2;
					last_ent = ent_in_range;
				}
			}
		}
	}

	// See if any actors are in range
	for ( i = 1; i <= ActiveList.NumObjects(); i++ ) {
		ent_in_range = ActiveList.ObjectAt( i );

		if (
			( ent_in_range->movetype != MOVETYPE_NONE ) &&
			( ent_in_range->movetype != MOVETYPE_STATIONARY ) &&
			( this != ent_in_range ) &&
			( ent_in_range->health > 0 ) &&
			!( ent_in_range->flags & FL_NOTARGET ) ) {
			delta = origin - ent_in_range->centroid;

			if ( height > 0 ) {
				height_diff = delta[2];

				if ( ( height_diff < -height ) || ( height_diff > height ) ) {
					continue;
				}

				delta[2] = 0;
			}

			// dot product returns length squared

			dist2 = delta * delta;

			if ( ( dist2 <= r2 ) && CanSee( ent_in_range ) ) {
				if ( dist2 < smallest_dist2 ) {
					smallest_dist2 = dist2;
					last_ent = ent_in_range;
				}
			}
		}
	}

	if ( last_ent )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkchance( Conditional &condition ) {
	float percent_chance;

	percent_chance = atof( condition.getParm( 1 ) );

	return (qboolean)( G_Random() < percent_chance );
}

qboolean Actor::checkstatetime( Conditional &condition ) {
	float time_to_wait;

	time_to_wait = atof( condition.getParm( 1 ) );

	return (qboolean)( state_time + time_to_wait < level.time );
}

qboolean Actor::checktimesdone( Conditional &condition ) {
	return (qboolean)( times_done == atoi( condition.getParm( 1 ) ) );
}

qboolean Actor::checkmeansofdeath( Conditional &condition ) {
	int mod;

	mod = MOD_string_to_int( condition.getParm( 1 ) );

	return (qboolean)( mod == means_of_death );
}

qboolean Actor::checknoiseheard( Conditional &condition ) {
	return GetActorFlag( ACTOR_FLAG_NOISE_HEARD );
}

qboolean Actor::checkpartstate( Conditional &condition ) {
	str    part_name;
	str    state_name;
	Actor *part;

	part_name = condition.getParm( 1 );
	state_name = condition.getParm( 2 );

	part = FindPartActor( part_name );

	return (qboolean)( part && Q_stricmpn( part->currentState->getName(), state_name.c_str(), strlen( state_name.c_str() ) ) == 0 );
}

qboolean Actor::checkpartflag( Conditional &condition ) {
	str          part_name;
	str          flag_name;
	unsigned int flag;
	int          current_part;
	part_t      *part;
	Entity      *partent;
	Actor       *partact;

	part_name = condition.getParm( 1 );
	flag_name = condition.getParm( 2 );

	if ( Q_stricmp( flag_name, "pain" ) == 0 ) {
		flag = STATE_FLAG_IN_PAIN;
	} else if ( Q_stricmp( flag_name, "small_pain" ) == 0 ) {
		flag = STATE_FLAG_SMALL_PAIN;
	} else if ( Q_stricmp( flag_name, "melee_hit" ) == 0 ) {
		flag = STATE_FLAG_MELEE_HIT;
	} else if ( Q_stricmp( flag_name, "touched" ) == 0 ) {
		flag = STATE_FLAG_TOUCHED;
	} else if ( Q_stricmp( flag_name, "playertouched" ) == 0 ) {
		flag = STATE_FLAG_PLAYER_TOUCHED;
	} else if ( Q_stricmp( flag_name, "activated" ) == 0 ) {
		flag = STATE_FLAG_ACTIVATED;
	} else if ( Q_stricmp( flag_name, "used" ) == 0 ) {
		flag = STATE_FLAG_USED;
	} else if ( Q_stricmp( flag_name, "twitch" ) == 0 ) {
		flag = STATE_FLAG_TWITCH;
	} else {
		gi.DPrintf( "Unknown flag name (%s) in checkpartflag.", flag_name.c_str() );
		flag = 0;
	}

	for ( current_part = 1; current_part <= parts.NumObjects(); current_part++ ) {
		part = &parts.ObjectAt( current_part );

		partent = part->ent;
		partact = (Actor *)partent;

		if ( partact && partact->part_name == part_name ) {
			if ( part->state_flags & flag ) {
				return qtrue;
			}
		}
	}

	return qfalse;
}

qboolean Actor::checkpartdead( Conditional &condition ) {
	str    part_name;
	str    state_name;
	Actor *part;

	part_name = condition.getParm( 1 );

	part = FindPartActor( part_name );

	if ( !part )
		return qfalse;

	return (qboolean)( part->deadflag || part->health <= 0 );
}

qboolean Actor::checknumspawns( Conditional &condition ) {
	int check_num;

	check_num = atoi( condition.getParm( 1 ) );

	return (qboolean)( num_of_spawns < check_num );
}

qboolean Actor::checkcommand( Conditional &condition ) {
	return (qboolean)( command == condition.getParm( 1 ) );
}

qboolean Actor::checksideclear( Conditional &condition ) {
	Vector  right( orientation[1] );
	Vector  pos;
	int     side;
	float   width;
	trace_t trace;

	side = atoi( condition.getParm( 1 ) );

	if ( side >= 0 ) {
		if ( !side )
			right *= -1;

		width = maxs.x - mins.x;
		pos = origin + right * width;
	} else {
		pos = origin;
	}

	trace = G_Trace( pos, mins, maxs, pos, this, MASK_SHOT, qfalse, "Actor::checksideclear" );

	if ( !( trace.fraction < 1 ) && ( trace.entityNum == ENTITYNUM_NONE ) )
		return qtrue;

	return qfalse;
}

qboolean Actor::checkplayerweapon( Conditional &condition ) {
	Player *enemy;
	Weapon *weapon;

	if ( currentEnemy ) {
		if ( currentEnemy->isSubclassOf( Player ) ) {
			enemy = (Player *)(Entity *)currentEnemy;

			weapon = enemy->GetActiveWeapon( WEAPON_RIGHT );

			if ( weapon ) {
				return (qboolean)( !Q_stricmp( weapon->getName().c_str(), condition.getParm( 1 ) ) );
			}
		}
	}

	return qfalse;
}

qboolean Actor::checktouched( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_TOUCHED );
}

qboolean Actor::checkplayertouched( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_PLAYER_TOUCHED );
}

qboolean Actor::checkmoveblocked( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_MOVE_BLOCKED );
}

qboolean Actor::checkmoveblockedfall( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_MOVE_BLOCKED_FALL );
}

qboolean Actor::checkactivated( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_ACTIVATED );
}

qboolean Actor::checkused( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_USED );
}

qboolean Actor::checktwitch( Conditional &condition ) {
	return (qboolean)( state_flags & STATE_FLAG_TWITCH );
}

qboolean Actor::checkhealth( Conditional &condition ) {
	return (qboolean)( health < atof( condition.getParm( 1 ) ) );
}

qboolean Actor::checkonground( Conditional &condition ) {
	return (qboolean)( groundentity != NULL );
}

qboolean Actor::checkinwater( Conditional &condition ) {
	return (qboolean)( waterlevel > 0 );
}

qboolean Actor::checkincomingmeleeattack( Conditional &condition ) {
	Entity   *enemy_ent;
	Sentient *enemy;
	trace_t   trace;
	Vector    forward;
	Vector    end_pos;

	if ( IsEntityAlive( currentEnemy ) ) {
		if ( currentEnemy->isSubclassOf( Sentient ) ) {
			enemy_ent = (Entity *)currentEnemy;
			enemy = (Sentient *)enemy_ent;

			if ( enemy->in_melee_attack ) {
				enemy->angles.AngleVectors( &forward );
				end_pos = forward * 125 + enemy->centroid;
				trace = G_Trace( enemy->centroid, vec_zero, vec_zero, end_pos, enemy, MASK_SHOT, qfalse, "Actor::checkincomingmeleeattack" );

				if ( trace.entityNum == entnum ) {
					return qtrue;
				}
			}
		}
	}

	return qfalse;
}

qboolean Actor::checkincomingmeleeattackstart( Conditional &condition ) {
	static float    last_time_checked = 0;
	static qboolean last_value = qfalse;
	qboolean        result = qfalse;
	qboolean        value;

	value = checkincomingmeleeattack( condition );

	if ( value ) {
		if ( last_time_checked < level.time - level.fixedframetime - 0.001 )
			result = qtrue;
		else if ( ( last_time_checked < level.time ) && !last_value )
			result = qtrue;
	}

	last_time_checked = level.time;
	last_value = value;

	return result;
}

qboolean Actor::checkincomingprojectile( Conditional &condition ) {
	trace_t trace;
	Vector  forward;
	Vector  end_pos;
	float   time = 0;
	float   time_left;
	Vector  dir;
	float   dist;

	if ( condition.numParms() == 1 ) {
		time = atof( condition.getParm( 1 ) );
	}

	if ( incoming_proj && incoming_time <= level.time ) {
		incoming_proj->angles.AngleVectors( &forward );
		end_pos = forward * 1000 + incoming_proj->centroid;
		trace = G_Trace( incoming_proj->centroid, vec_zero, vec_zero, end_pos, incoming_proj, MASK_SHOT, qfalse, "Actor::checkincomingprojectile" );

		if ( trace.entityNum == entnum ) {
			if ( time ) {
				dir = trace.endpos - incoming_proj->centroid;
				dist = dir.length();
				time_left = dist / incoming_proj->velocity.length();

				return (qboolean)( time_left <= time );
			}

			return qtrue;
		}
	}

	return qfalse;
}

qboolean Actor::checkincomingprojectilestart( Conditional &condition ) {
	static float    last_time_checked = 0;
	static qboolean last_value = qfalse;
	qboolean        result = qfalse;
	qboolean        value;

	value = checkincomingprojectile( condition );

	if ( value ) {
		if ( last_time_checked < level.time - level.fixedframetime - 0.001 )
			result = qtrue;
		else if ( ( last_time_checked < level.time ) && !last_value )
			result = qtrue;
	}

	last_time_checked = level.time;
	last_value = value;

	return result;
}

qboolean Actor::checkenemystunned( Conditional &condition ) {
	Sentient *enemy;

	if ( IsEntityAlive( currentEnemy ) ) {
		if ( currentEnemy->isSubclassOf( Sentient ) ) {
			enemy = (Sentient *)(Entity *)currentEnemy;

			if ( enemy->in_stun )
				return qtrue;
		}
	}

	return qfalse;
}

qboolean Actor::checkenemyinpath( Conditional &condition ) {
	trace_t trace;
	Vector  end_pos;

	if ( IsEntityAlive( currentEnemy ) ) {
		Vector forward( orientation[0] );

		forward *= 1000;
		end_pos = origin + forward;

		trace = G_Trace( centroid, vec_zero, vec_zero, end_pos, this, MASK_SHOT, qfalse, "Actor::checkenemyinpath" );

		if ( trace.entityNum == currentEnemy->entnum ) {
			return qtrue;
		}
	}

	return qfalse;
}

qboolean Actor::checkstage( Conditional &condition ) {
	return (qboolean)( stage == atoi( condition.getParm( 1 ) ) );
}

qboolean Actor::checkheld( Conditional &condition ) {
	return (qboolean)( edict->s.parent != ENTITYNUM_NONE );
}

qboolean Actor::checkenemymelee( Conditional &condition ) {
	return ( EntityHasFireType( currentEnemy, FT_MELEE ) );
}

qboolean Actor::checkenemyranged( Conditional &condition ) {
	return (qboolean)( EntityHasFireType( currentEnemy, FT_BULLET ) || EntityHasFireType( currentEnemy, FT_PROJECTILE ) );
}

qboolean Actor::checkenemyshield( Conditional &condition ) {
	if ( !currentEnemy )
		return qfalse;

	if ( currentEnemy->isSubclassOf( Player ) ) {
		qboolean care_about_using_shield;
		Player  *player;

		player = (Player *)(Entity *)currentEnemy;

		// See if we care if the enemy is currently using a shield

		if ( condition.numParms() > 0 )
			care_about_using_shield = (qboolean)atoi( condition.getParm( 1 ) );
		else
			care_about_using_shield = qfalse;

		// See if the enemy is using the shield right now (if we care)

		if ( !care_about_using_shield || player->ShieldActive() )
			return qtrue;
	} else if ( currentEnemy->isSubclassOf( Sentient ) ) {
		Sentient *sent = (Sentient *)(Entity *)currentEnemy;

		// If just a sentient, just return if they are currently blocking

		return sent->in_block;
	}

	return qfalse;
}

qboolean Actor::checkhasthing( Conditional &condition ) {
	int thing_number;
	int i;

	for ( i = 1; i <= condition.numParms(); i++ ) {
		thing_number = atoi( condition.getParm( i ) );

		switch ( thing_number ) {
		case 1:
			if ( GetActorFlag( ACTOR_FLAG_HAS_THING1 ) )
				return qtrue;
			break;
		case 2:
			if ( GetActorFlag( ACTOR_FLAG_HAS_THING2 ) )
				return qtrue;
			break;
		case 3:
			if ( GetActorFlag( ACTOR_FLAG_HAS_THING3 ) )
				return qtrue;
			break;
		case 4:
			if ( GetActorFlag( ACTOR_FLAG_HAS_THING4 ) )
				return qtrue;
			break;
		}
	}

	return qfalse;
}

qboolean Actor::checkallowhangback( Conditional &condition ) {
	return GetActorFlag( ACTOR_FLAG_ALLOW_HANGBACK );
}

qboolean Actor::checkname( Conditional &condition ) {
	return (qboolean)( name == condition.getParm( 1 ) );
}

qboolean Actor::returntrue( Conditional &condition ) {
	return qtrue;
}

CLASS_DECLARATION( Actor, SpinningPlant, NULL ) {
	{ &EV_SpinningPlant_GetClip, &SpinningPlant::GetClip },
	{ NULL, NULL }
};

Event EV_MonsterStart_Setup
	(
	"setup",
	EV_HIDE,
	NULL,
	NULL,
	"Sets up the monster start."
	);

CLASS_DECLARATION( Entity, MonsterStart, "info_monster_spawnspot" ) {
	{ &EV_MonsterStart_Setup, &MonsterStart::Startup },
	{ NULL, NULL }
};

Condition<Actor> Actor::Conditions[] = {
	{ "default", &Actor::returntrue },
	{ "INACTIVE", &Actor::checkinactive },
	{ "ANIM_DONE", &Actor::checkanimdone },
	{ "DEAD", &Actor::checkdead },
	{ "HAVE_ENEMY", &Actor::checkhaveenemy },
	{ "ENEMY_DEAD", &Actor::checkenemydead },
	{ "ENEMY_NOCLIP", &Actor::checkenemynoclip },
	{ "CAN_SEE_ENEMY", &Actor::checkcanseeenemy },
	{ "ENEMY_CAN_SEE_ME", &Actor::checkenemycanseeme },
	{ "CAN_SHOOT_ENEMY", &Actor::checkcanshootenemy },
	{ "ENEMY_IN_FOV", &Actor::checkenemyinfov },
	{ "ENEMY_RELATIVE_YAW", &Actor::checkenemyrelativeyaw },
	{ "ENEMY_ON_GROUND", &Actor::checkenemyonground },
	{ "CAN_JUMP_TO_ENEMY", &Actor::checkcanjumptoenemy },
	{ "CAN_FLY_TO_ENEMY", &Actor::checkcanflytoenemy },
	{ "CAN_BLINDFIRE", &Actor::checkcanblindfire },
	{ "ENEMY_LAST_SEEN_TIME", &Actor::checkenemylastseentime },
	{ "ENEMY_IN_WATER", &Actor::checkenemywater },
	{ "READY_TO_DIE", &Actor::checkreadytodie },
	{ "PAIN", &Actor::checkinpain },
	{ "SMALL_PAIN", &Actor::checksmallpain },
	{ "PAIN_YAW", &Actor::checkpainyaw },
	{ "PAIN_PITCH", &Actor::checkpainpitch },
	{ "STUNNED", &Actor::checkstunned },
	{ "FINISHED", &Actor::checkfinished },
	{ "MELEE_HIT", &Actor::checkmeleehit },
	{ "BLOCKED_HIT", &Actor::checkblockedhit },
	{ "BLOCKED", &Actor::checkblocked },
	{ "OTHER_DIED", &Actor::checkotherdied },
	{ "STUCK", &Actor::checkstuck },
	{ "NO_PATH", &Actor::checknopath },
	{ "ON_FIRE", &Actor::checkonfire },
	{ "BEHAVIOR_DONE", &Actor::checkbehaviordone },
	{ "TIME_DONE", &Actor::checktimedone },
	{ "DONE", &Actor::checkdone },
	{ "ALTITUDE", &Actor::checkaltitude },
	{ "RANGE", &Actor::checkenemyrange },
	{ "PLAYER_RANGE", &Actor::checkplayerrange },
	{ "CHANCE", &Actor::checkchance },
	{ "MOVING_ACTOR_RANGE", &Actor::checkmovingactorrange },
	{ "STATE_TIME", &Actor::checkstatetime },
	{ "TIMES_DONE", &Actor::checktimesdone },
	{ "MOD", &Actor::checkmeansofdeath },
	{ "NOISE_HEARD", &Actor::checknoiseheard },
	{ "PART_STATE", &Actor::checkpartstate },
	{ "PART_DEAD", &Actor::checkpartdead },
	{ "PART_FLAG", &Actor::checkpartflag },
	{ "NUM_SPAWNS", &Actor::checknumspawns },
	{ "COMMAND", &Actor::checkcommand },
	{ "TOUCHED", &Actor::checktouched },
	{ "SIDE_CLEAR", &Actor::checksideclear },
	{ "PLAYER_TOUCHED", &Actor::checkplayertouched },
	{ "PLAYER_WEAPON_IS", &Actor::checkplayerweapon },
	{ "MOVE_BLOCKED", &Actor::checkmoveblocked },
	{ "MOVE_BLOCKED_FALL", &Actor::checkmoveblockedfall },
	{ "ACTIVATED", &Actor::checkactivated },
	{ "USED", &Actor::checkused },
	{ "TWITCH", &Actor::checktwitch },
	{ "HEALTH", &Actor::checkhealth },
	{ "ON_GROUND", &Actor::checkonground },
	{ "IN_WATER", &Actor::checkinwater },
	{ "INCOMING_MELEE_ATTACK", &Actor::checkincomingmeleeattack },
	{ "INCOMING_MELEE_ATTACK_START", &Actor::checkincomingmeleeattackstart },
	{ "INCOMING_PROJECTILE", &Actor::checkincomingprojectile },
	{ "INCOMING_PROJECTILE_START", &Actor::checkincomingprojectilestart },
	{ "ENEMY_STUNNED", &Actor::checkenemystunned },
	{ "ENEMY_IN_PATH", &Actor::checkenemyinpath },
	{ "STAGE", &Actor::checkstage },
	{ "HELD", &Actor::checkheld },
	{ "ENEMY_HAS_MELEE", &Actor::checkenemymelee },
	{ "ENEMY_HAS_RANGED", &Actor::checkenemyranged },
	{ "ENEMY_HAS_SHIELD", &Actor::checkenemyshield },
	{ "HAS_THING", &Actor::checkhasthing },
	{ "ALLOW_HANGBACK", &Actor::checkallowhangback },
	{ "NAME", &Actor::checkname },
	{ "ANIM_NAME", &Actor::checkanimname },
	{ NULL, NULL }
};

CLASS_DECLARATION( Entity, BoundingBox, NULL ) {
	{ &EV_Damage, &BoundingBox::ForwardToOwner },
	{ &EV_DamageType, &BoundingBox::ForwardToOwner },
	{ NULL, NULL }
};

//***********************************************************************************************
//
// Actor subclasses
//
//***********************************************************************************************

SpinningPlant::SpinningPlant() {
	spinner_model = NULL;
	spinner_clip = NULL;

	PostEvent( EV_SpinningPlant_GetClip, 0 );
}

void SpinningPlant::GetClip( Event *ev ) {
	Entity *ent;

	spinner_model = new Mover;
	spinner_model->setModel( model );
	spinner_model->setSolidType( SOLID_NOT );
	spinner_model->setOrigin( origin );

	hideModel();
	setSolidType( SOLID_NOT );

	if ( target.length() > 0 ) {
		ent = G_FindTarget( this, target.c_str() );

		if ( ent ) {
			spinner_clip = (Mover *)ent;
		}
	}

	if ( spinner_clip ) {
		spinner_clip->hideModel();
		spinner_model->bind( spinner_clip );
	}
}

SpinningPlant::~SpinningPlant() {
	if ( spinner_model ) {
		spinner_model->PostEvent( EV_Remove, 0 );
		spinner_model = NULL;
	}
}

//***********************************************************************************************
//
// Code for seperate parts
//
//***********************************************************************************************

void Actor::RegisterParts( Event *ev ) {
	Entity  *targetent;
	qboolean forward;
	int      current_part;
	part_t  *forward_part;
	part_t   new_part;
	Event   *event;

	targetent = ev->GetEntity( 1 );
	forward = (qboolean)ev->GetInteger( 2 );

	if ( !targetent )
		return;

	// See if we should tell other parts about each other

	if ( forward ) {
		// Tell all old parts about this new part and tell the new part about all of the old ones

		for ( current_part = 1; current_part <= parts.NumObjects(); current_part++ ) {
			forward_part = &parts.ObjectAt( current_part );

			if ( forward_part ) {
				// Tell old part about new part

				event = new Event( EV_ActorRegisterParts );
				event->AddEntity( targetent );
				event->AddInteger( false );
				forward_part->ent->PostEvent( event, 0 );

				// Tell new part about old part

				event = new Event( EV_ActorRegisterParts );
				event->AddEntity( forward_part->ent );
				event->AddInteger( false );
				targetent->PostEvent( event, 0 );
			}
		}
	}

	// Add this part to our part list

	new_part.ent = targetent;
	new_part.state_flags = 0;

	parts.AddObject( new_part );
}

void Actor::PartName( Event *ev ) {
	part_name = ev->GetString( 1 );
}

void Actor::RegisterSelf( Event *ev ) {
	Entity *targetent;
	Actor  *targetact;
	Event  *event;
	part_t  new_part;

	if ( target.length() > 0 ) {
		// Get the target entity

		targetent = G_FindTarget( this, target.c_str() );

		if ( !targetent )
			return;

		// See if this target entity is a another part of ourselves

		if ( targetent->isSubclassOf( Actor ) ) {
			targetact = (Actor *)targetent;

			if ( name.length() > 0 && targetact->name == name ) {
				// Tell other part about ourselves

				event = new Event( EV_ActorRegisterParts );
				event->AddEntity( this );
				event->AddInteger( true );
				targetent->PostEvent( event, 0 );

				// Add this part to our part list

				new_part.ent = targetent;
				new_part.state_flags = 0;
				parts.AddObject( new_part );
			}
		}
	}
}

Actor *Actor::FindPartActor( const char *name ) {
	int     current_part;
	part_t *part;
	Entity *partent;
	Actor  *partact;

	for ( current_part = 1; current_part <= parts.NumObjects(); current_part++ ) {
		part = &parts.ObjectAt( current_part );

		partent = part->ent;
		partact = (Actor *)partent;

		if ( partact && partact->part_name == name )
			return partact;
	}

	return NULL;
}

void Actor::SendCommand( Event *ev ) {
	str     command;
	str     part_to_send_to;
	int     i;
	part_t *part;
	Actor  *partact;

	command = ev->GetString( 1 );
	part_to_send_to = ev->GetString( 2 );

	if ( command.length() == 0 || part_to_send_to.length() == 0 )
		return;

	for ( i = 1; i <= parts.NumObjects(); i++ ) {
		part = &parts.ObjectAt( i );

		partact = (Actor *)(Entity *)part->ent;

		if ( partact && partact->part_name == part_to_send_to ) {
			partact->command = command;
		}
	}
}

//***********************************************************************************************
//
// Dialog functions
//
//***********************************************************************************************

void Actor::AddDialog( Event *ev ) {
	DialogNode_t *dialog_node;

	dialog_node = NewDialogNode();

	if ( dialog_node != NULL ) {
		// Add the alias name to the dialog
		Q_strncpyz( dialog_node->alias_name, ev->GetString( 1 ), sizeof( dialog_node->alias_name ) );

		// Add all the other parameters to the dialog
		AddDialogParms( dialog_node, ev );

		// Add the new dialog to this dialog list
		dialog_node->next = dialog_list;
		dialog_list = dialog_node;
	}
}

DialogNode_t *Actor::NewDialogNode( void ) {
	DialogNode_t *dialog_node;

	dialog_node = new DialogNode_t;
	memset( dialog_node, 0, sizeof( DialogNode_t ) );
	dialog_node->random_percent = 1.0;
	dialog_node->valid = 1;
	dialog_node->played = 0;

	return dialog_node;
}

void Actor::AddDialogParms( DialogNode_t *dialog_node, Event *ev ) {
	const char *token;
	int         parm_type;
	float       temp_float;
	int         current_parm;
	int         num_parms;

	if ( dialog_node == NULL )
		return;

	current_parm = 2;
	num_parms = ev->NumArgs();

	// Get all of the parameters

	while ( 1 ) {
		if ( current_parm > num_parms )
			break;

		token = ev->GetString( current_parm );
		current_parm++;

		parm_type = DIALOG_PARM_TYPE_NONE;

		if ( Q_stricmp( token, "randompick" ) == 0 )
			dialog_node->random_flag = qtrue;
		else if ( Q_stricmp( token, "playerhas" ) == 0 )
			parm_type = DIALOG_PARM_TYPE_PLAYERHAS;
		else if ( Q_stricmp( token, "playerhasnot" ) == 0 )
			parm_type = DIALOG_PARM_TYPE_PLAYERHASNOT;
		else if ( Q_stricmp( token, "has" ) == 0 )
			parm_type = DIALOG_PARM_TYPE_HAS;
		else if ( Q_stricmp( token, "has_not" ) == 0 )
			parm_type = DIALOG_PARM_TYPE_HASNOT;
		else if ( Q_stricmp( token, "depends" ) == 0 )
			parm_type = DIALOG_PARM_TYPE_DEPENDS;
		else if ( Q_stricmp( token, "dependsnot" ) == 0 )
			parm_type = DIALOG_PARM_TYPE_DEPENDSNOT;
		else if ( Q_stricmp( token, "random" ) == 0 ) {
			if ( current_parm > num_parms )
				break;

			token = ev->GetString( current_parm );
			current_parm++;

			temp_float = atof( token );

			if ( ( temp_float >= 0.0 ) && ( temp_float <= 1.0 ) )
				dialog_node->random_percent = temp_float;
			else
				gi.DPrintf( "Random percent out of range for dialog (alias %s)\n", dialog_node->alias_name );
		} else
			gi.DPrintf( "Unknown parameter for dialog (alias %s)\n", dialog_node->alias_name );

		if ( parm_type != DIALOG_PARM_TYPE_NONE ) {
			if ( current_parm > num_parms )
				break;

			token = ev->GetString( current_parm );
			current_parm++;

			if ( dialog_node->number_of_parms < MAX_DIALOG_PARMS ) {
				Q_strncpyz( dialog_node->parms[dialog_node->number_of_parms].parm, token, sizeof( dialog_node->parms[0].parm ) );
				dialog_node->parms[dialog_node->number_of_parms].type = parm_type;
				dialog_node->number_of_parms++;
			} else {
				gi.DPrintf( "Too many parms for  dialog (alias %s)\n", dialog_node->alias_name );
			}
		}
	}
}

void Actor::PlayDialog( Event *ev ) {
	Sentient   *user = NULL;
	const char *dialog_name = NULL;
	const char *state_name = NULL;
	float       volume = DEFAULT_VOL;
	float       min_dist = DEFAULT_MIN_DIST;

	if ( ev->NumArgs() > 0 ) {
		dialog_name = ev->GetString( 1 );

		if ( strcmp( dialog_name, "" ) == 0 )
			dialog_name = NULL;
	}

	if ( ev->NumArgs() > 1 )
		volume = ev->GetFloat( 2 );

	if ( ev->NumArgs() > 2 )
		min_dist = ev->GetFloat( 3 );

	if ( ev->NumArgs() > 3 ) {
		state_name = ev->GetString( 4 );

		if ( strcmp( state_name, "" ) == 0 )
			state_name = NULL;
	}

	if ( ev->NumArgs() > 4 )
		user = (Sentient *)ev->GetEntity( 5 );

	// Make sure any playdialog commands from script is full volume

	if ( ev->GetSource() == EV_FROM_SCRIPT )
		min_dist = LEVEL_WIDE_MIN_DIST;

	PlayDialog( user, volume, min_dist, dialog_name, state_name );
}

void Actor::PlayDialog( Sentient *user, float volume, float min_dist, const char *dialog_name, const char *state_name ) {
	DialogNode_t *dialog_node;
	int           good_dialog;
	int           i;

	if ( GetActorFlag( ACTOR_FLAG_DIALOG_PLAYING ) )
		return;

	if ( dialog_name == NULL ) {
		dialog_node = dialog_list;

		while ( dialog_node != NULL ) {
			// See if we should play the current dialog

			good_dialog = qtrue;

			if ( dialog_node->valid ) {
				for ( i = 0; i < dialog_node->number_of_parms; i++ ) {
					// Test to see if this parm passes

					switch ( dialog_node->parms[i].type ) {
					case DIALOG_PARM_TYPE_PLAYERHAS:
						if ( !user || !user->HasItem( dialog_node->parms[i].parm ) )
							good_dialog = qfalse;
						break;
					case DIALOG_PARM_TYPE_PLAYERHASNOT:
						if ( !user || user->HasItem( dialog_node->parms[i].parm ) )
							good_dialog = qfalse;
						break;
					case DIALOG_PARM_TYPE_HAS:
						if ( !HasItem( dialog_node->parms[i].parm ) )
							good_dialog = qfalse;
						break;
					case DIALOG_PARM_TYPE_HASNOT:
						if ( HasItem( dialog_node->parms[i].parm ) )
							good_dialog = qfalse;
						break;
					}

					// If dialog is already not good go to next dialog
					if ( !good_dialog )
						break;
				}

				if ( ( dialog_node->random_percent < 1.0 ) && ( G_Random() > dialog_node->random_percent ) ) {
					good_dialog = qfalse;
				}

				if ( good_dialog ) {
					// Found a good dialog now get the real sound name from the alias

					dialog_name = gi.Alias_FindDialog( edict->s.modelindex, dialog_node->alias_name, dialog_node->random_flag, entnum );

					if ( dialog_name != NULL )
						break;
				}
			}

			// Try the next dialog in the list

			dialog_node = dialog_node->next;
		}
	}

	if ( dialog_name != NULL ) {
		byte  *dialog_amplitudes = NULL;
		int    number_of_amplitudes = 0;
		float  dialog_length;
		int    current_amplitude;
		Event *new_event;
		float  angle;
		Vector mouth_angles;

		Sound( dialog_name, CHAN_DIALOG, volume, 30101.0f );
		SetActorFlag( ACTOR_FLAG_DIALOG_PLAYING, qtrue );

		dialog_amplitudes = gi.SoundAmplitudes( dialog_name, &number_of_amplitudes );
		dialog_length = gi.SoundLength( dialog_name );

		dialogText.PrintDialogText( dialog_name, dialog_length );

		dialog_done_time = level.time + dialog_length;

		if ( dialog_length > 0 ) {
			int tag_num;

			if ( state_name != NULL && currentState ) {
				if ( mode == ACTOR_MODE_SCRIPT || mode == ACTOR_MODE_IDLE ) {
					dialog_old_state_name = currentState->getName();
					dialog_state_name = state_name;

					Event *idle_event = new Event( EV_Actor_Idle );
					idle_event->AddString( state_name );
					ProcessEvent( idle_event );
				}
			}

			tag_num = gi.Tag_NumForName( edict->s.modelindex, "tag_mouth" );

			if ( tag_num != -1 ) {
				SetControllerTag( ACTOR_MOUTH_TAG, tag_num );

				for ( current_amplitude = 0; current_amplitude < number_of_amplitudes; current_amplitude++ ) {
					new_event = new Event( EV_SetControllerAngles );

					new_event->AddInteger( ACTOR_MOUTH_TAG );

					angle = ( dialog_amplitudes[current_amplitude] / 256.0 ) * max_mouth_angle;
					mouth_angles = vec_zero;
					mouth_angles[PITCH] = angle;

					new_event->AddVector( mouth_angles );

					PostEvent( new_event, current_amplitude * ( 1.0 / LIP_SYNC_HZ ), EVENT_DIALOG_ANIM );

					if ( current_amplitude % 10 == 0 )
						PostEvent( EV_Actor_HeadTwitch, current_amplitude * ( 1.0 / LIP_SYNC_HZ ), EVENT_DIALOG_ANIM );
				}
			}

			PostEvent( EV_Actor_DialogDone, dialog_length );

			new_event = new Event( EV_Actor_HeadTwitch );
			new_event->AddInteger( 1 );
			PostEvent( new_event, dialog_length, EVENT_DIALOG_ANIM );
		} else {
			SetActorFlag( ACTOR_FLAG_DIALOG_PLAYING, qfalse );
			gi.DPrintf( "Lip file not found for dialog %s\n", dialog_name );
		}
	}
}

void Actor::StopDialog( Event *ev ) {
	Event *event;

	StopSound( CHAN_DIALOG );

	CancelEventsOfType( EV_SetControllerAngles );
	CancelEventsOfType( EV_Actor_DialogDone );

	if ( edict->s.bonemod[ACTOR_MOUTH_TAG].tag != -1 )
		SetControllerAngles( ACTOR_MOUTH_TAG, vec_zero );

	event = new Event( EV_Actor_HeadTwitch );
	event->AddInteger( 1 );
	ProcessEvent( event );

	ProcessEvent( EV_Actor_DialogDone );
}

void Actor::HeadTwitch( Event *ev ) {
	qboolean end = qfalse;
	Vector   real_head_angles;
	float    pitch_change;
	float    roll_change;
	Event   *event;

	if ( ev->NumArgs() > 0 )
		end = (qboolean)ev->GetInteger( 1 );

	SetControllerTag( ACTOR_HEAD_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Head" ) );

	real_head_angles = GetControllerAngles( ACTOR_HEAD_TAG );

	CancelEventsOfType( EV_Actor_HeadTwitchEveryFrame );

	if ( end ) {
		// Put head back to normal

		SetControllerTag( ACTOR_HEAD_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Head" ) );

		real_head_angles[PITCH] = real_head_pitch;
		real_head_angles[ROLL] = 0;
		SetControllerAngles( ACTOR_HEAD_TAG, real_head_angles );
		CancelEventsOfType( EV_Actor_HeadTwitch );
	} else {
		pitch_change = ( real_head_pitch + G_CRandom( 6 ) ) - real_head_angles[PITCH];
		roll_change = G_CRandom( 6 ) - real_head_angles[ROLL];

		event = new Event( EV_Actor_HeadTwitchEveryFrame );

		event->AddFloat( pitch_change / 10 );
		event->AddFloat( roll_change / 10 );

		PostEvent( event, FRAMETIME );
	}
}

void Actor::HeadTwitchEveryFrame( Event *ev ) {
	Vector real_head_angles;
	float  pitch_change;
	float  roll_change;


	pitch_change = ev->GetFloat( 1 );
	roll_change = ev->GetFloat( 1 );

	SetControllerTag( ACTOR_HEAD_TAG, gi.Tag_NumForName( edict->s.modelindex, "Bip01 Head" ) );

	real_head_angles = GetControllerAngles( ACTOR_HEAD_TAG );

	if ( GetActorFlag( ACTOR_FLAG_TURNING_HEAD ) ) {
		// Can only change roll

		real_head_angles[ROLL] += roll_change;
		SetControllerAngles( ACTOR_HEAD_TAG, real_head_angles );
	} else {
		real_head_angles[PITCH] += pitch_change;
		real_head_angles[ROLL] += roll_change;
		SetControllerAngles( ACTOR_HEAD_TAG, real_head_angles );
	}

	PostEvent( *ev, FRAMETIME );
}

float Actor::GetDialogRemainingTime( void ) {
	if ( GetActorFlag( ACTOR_FLAG_DIALOG_PLAYING ) ) {
		return dialog_done_time - level.time;
	} else {
		return 0;
	}
}

void Actor::FreeDialogList( void ) {
	DialogNode_t *dialog_node;

	dialog_node = dialog_list;

	while ( dialog_node != NULL ) {
		dialog_list = dialog_node->next;

		delete dialog_node;

		dialog_node = dialog_list;
	}
}

void Actor::DialogDone( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_DIALOG_PLAYING, qfalse );

	if ( dialog_state_name ) {
		dialog_state_name = "";

		if ( mode != ACTOR_MODE_AI && mode != ACTOR_MODE_TALK ) {
			if ( dialog_old_state_name.length() )
				SetState( dialog_old_state_name.c_str() );
		}
	}
}

void Actor::SetMouthAngle( Event *ev ) {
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
		SetControllerTag( ACTOR_MOUTH_TAG, tag_num );

		mouth_angles = vec_zero;
		mouth_angles[PITCH] = max_mouth_angle * angle_percent;

		SetControllerAngles( ACTOR_MOUTH_TAG, mouth_angles );
	}
}

void Actor::SetMaxMouthAngle( Event *ev ) {
	max_mouth_angle = ev->GetFloat( 1 );
}

void Actor::DialogValidate( Event *ev ) {
	const char   *dialog_name;
	DialogNode_t *dialog_node;

	if ( ev->NumArgs() > 0 ) {
		dialog_name = ev->GetString( 1 );

		if ( strcmp( dialog_name, "" ) == 0 ) {
			dialog_node = dialog_list;

			while ( dialog_node ) {
				if ( Q_stricmp( dialog_name, dialog_node->alias_name ) == 0 )
					dialog_node->valid = 1;
			}
		} else {
			warning( "DialogValidate", "dialog %s not found", dialog_name );
		}
	} else {
		warning( "DialogValidate", "dialog_validate requires a dialog name" );
	}
}

void Actor::DialogInvalidate( Event *ev ) {
	const char   *dialog_name;
	DialogNode_t *dialog_node;

	if ( ev->NumArgs() > 0 ) {
		dialog_name = ev->GetString( 1 );

		if ( strcmp( dialog_name, "" ) == 0 ) {
			dialog_node = dialog_list;

			while ( dialog_node ) {
				if ( Q_stricmp( dialog_name, dialog_node->alias_name ) == 0 )
					dialog_node->valid = 0;
			}
		} else {
			warning( "DialogInvalidate", "dialog %s not found", dialog_name );
		}
	} else {
		warning( "DialogInvalidate", "dialog_invalidate requires a dialog name" );
	}
}

//***********************************************************************************************
//
// Mode functions
//
//***********************************************************************************************

qboolean Actor::ModeAllowed( int new_mode ) {
	if ( deadflag && actortype != IS_INANIMATE )
		return qfalse;

	if ( new_mode == ACTOR_MODE_SCRIPT || new_mode == ACTOR_MODE_IDLE ) {
		if ( mode == ACTOR_MODE_AI || mode == ACTOR_MODE_TALK )
			return qfalse;
	} else if ( new_mode == ACTOR_MODE_TALK ) {
		if ( mode == ACTOR_MODE_AI || mode == ACTOR_MODE_TALK || actortype != IS_FRIEND || !GetActorFlag( ACTOR_FLAG_ALLOW_TALK ) ||
			!dialog_list || level.cinematic )
			return qfalse;
	}

	return qtrue;
}

void Actor::StartMode( int new_mode ) {
	if ( new_mode == ACTOR_MODE_TALK )
		SaveMode();

	mode = new_mode;
}

void Actor::EndMode( void ) {
	str currentanim;

	if ( mode == ACTOR_MODE_AI ) {
		if ( GetActorFlag( ACTOR_FLAG_UPDATE_BOSS_HEALTH ) && max_boss_health ) {
			char bosshealth_string[20];
			sprintf( bosshealth_string, "%.5f", 0.0f );
			gi.cvar_set( "bosshealth", bosshealth_string );
		}

		mode = ACTOR_MODE_IDLE;
		ProcessEvent( EV_Actor_Idle );

		currentanim = currentState->getLegAnim( *this, &conditionals );

		if ( currentanim.length() && currentanim != animname )
			SetAnim( currentanim, EV_Anim_Done );

		currentEnemy = NULL;
	} else if ( mode == ACTOR_MODE_TALK ) {
		next_player_near = level.time + 5.0;
		RestoreMode();
	}
}

void Actor::SaveMode( void ) {
	if ( mode == ACTOR_MODE_IDLE ) {
		saved_mode = ACTOR_MODE_IDLE;
		saved_state_name = currentState->getName();
	} else if ( mode == ACTOR_MODE_SCRIPT ) {
		saved_mode = ACTOR_MODE_SCRIPT;
		saved_behavior = behavior;
		saved_scriptthread = scriptthread;
		saved_actorthread = actorthread;
		saved_anim_name = animname;
		saved_anim_event_name = last_anim_event_name;

		behavior = NULL;
		scriptthread = NULL;
		actorthread = NULL;
	} else {
		gi.DPrintf( "Can't saved specified mode: %d\n", mode );
	}
}

void Actor::RestoreMode( void ) {
	Event *idle_event;

	if ( saved_mode == ACTOR_MODE_IDLE ) {
		mode = ACTOR_MODE_IDLE;

		idle_event = new Event( EV_Actor_Idle );
		idle_event->AddString( saved_state_name );
		ProcessEvent( idle_event );
		//StartMode( ACTOR_MODE_IDLE );
	} else if ( saved_mode == ACTOR_MODE_SCRIPT ) {
		StartMode( ACTOR_MODE_SCRIPT );

		behavior = saved_behavior;
		scriptthread = saved_scriptthread;
		actorthread = saved_actorthread;

		if ( saved_behavior )
			currentBehavior = saved_behavior->getClassname();
		else
			currentBehavior = "";

		if ( saved_anim_event_name.length() ) {
			Event *event = new Event( saved_anim_event_name.c_str() );
			SetAnim( saved_anim_name, event );
		} else
			SetAnim( saved_anim_name );
	} else {
		gi.DPrintf( "Can't restore specified mode: %d\n", saved_mode );
	}

	saved_mode = ACTOR_MODE_NONE;
}

//***********************************************************************************************
//
// Finishing functions
//
//***********************************************************************************************

qboolean Actor::CanBeFinished( void ) {
	// See if actor can be finished by any means of death

	if ( can_be_finsihed_by_mods.NumObjects() > 0 )
		return qtrue;
	else
		return qfalse;
}

qboolean Actor::CanBeFinishedBy( int meansofdeath ) {
	int number_of_mods;
	int i;

	// Make sure in limbo

	if ( !InLimbo() )
		return qfalse;

	// Make sure can be finished by this means of death

	number_of_mods = can_be_finsihed_by_mods.NumObjects();

	for ( i = 1; i <= number_of_mods; i++ ) {
		if ( meansofdeath == can_be_finsihed_by_mods.ObjectAt( i ) )
			return qtrue;
	}

	return qfalse;
}

void Actor::SetCanBeFinishedBy( Event *ev ) {
	str mod_string;
	int new_mod;
	int number_of_mods;
	int i;


	number_of_mods = ev->NumArgs();

	for ( i = 1; i <= number_of_mods; i++ ) {
		mod_string = ev->GetString( i );

		new_mod = MOD_string_to_int( mod_string );

		if ( new_mod != -1 )
			can_be_finsihed_by_mods.AddObject( new_mod );
	}
}

void Actor::Finish( int meansofdeath ) {
	// Make sure we can be finsihed by this means of death

	if ( CanBeFinishedBy( meansofdeath ) ) {
		// Save that the actor is being finished

		SetActorFlag( ACTOR_FLAG_FINISHED, qtrue );

		// Kill the actor

		ProcessEvent( EV_Actor_Suicide );

		// Make sure the correct means of death is set

		means_of_death = meansofdeath;
	} else {
		gi.DPrintf( "Actor can't be finished by %d means of death\n", meansofdeath );
	}
}

void Actor::StartLimbo( void ) {
	State   *temp_state;
	qboolean found_state;

	// Make sure we have a little bit of health

	health = 1;

	// Go to the limbo state

	found_state = qfalse;

	if ( statemap ) {
		temp_state = statemap->FindState( "LIMBO" );

		if ( temp_state ) {
			currentState = temp_state;
			InitState();
			found_state = qtrue;
			SetActorFlag( ACTOR_FLAG_IN_LIMBO, qtrue );
		}
	}

	if ( !found_state ) {
		// Didn't find a limbo state so just die

		ProcessEvent( EV_Actor_Suicide );
	}
}

qboolean Actor::InLimbo( void ) {
	return GetActorFlag( ACTOR_FLAG_IN_LIMBO );
}

//***********************************************************************************************
//
// General functions
//
//***********************************************************************************************

void Actor::AlwaysGiveWater( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_ALWAYS_GIVE_WATER, (qboolean)ev->GetBoolean( 1 ) );
}

void Actor::IgnorePainFromActors( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_IGNORE_PAIN_FROM_ACTORS, qtrue );
}

void Actor::UpdateBossHealth( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_UPDATE_BOSS_HEALTH, qtrue );
}

void Actor::SetMaxBossHealth( Event *ev ) {
	max_boss_health = ev->GetFloat( 1 );
}

void Actor::SetWaterLevel( Event *ev ) {
	water_level = ev->GetFloat( 1 );
}

void Actor::IncrementNumSpawns( Event *ev ) {
	num_of_spawns++;
}

void Actor::DecrementNumSpawns( Event *ev ) {
	num_of_spawns--;

	if ( num_of_spawns < 0 )
		num_of_spawns = 0;
}

void Actor::TouchTriggers( Event *ev ) {
	qboolean touch_triggers;

	touch_triggers = (qboolean)ev->GetBoolean( 1 );

	SetActorFlag( ACTOR_FLAG_TOUCH_TRIGGERS, touch_triggers );

	if ( !touch_triggers )
		flags &= ~FL_TOUCH_TRIGGERS;
}

void Actor::IgnoreWater( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_IGNORE_WATER, (qboolean)ev->GetBoolean( 1 ) );
}

void Actor::SetNotAllowedToKill( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_ALLOWED_TO_KILL, qfalse );
}

void Actor::IgnorePlacementWarning( Event *ev ) {
	str warning;

	warning = ev->GetString( 1 );

	if ( warning == "stuck" )
		SetActorFlag( ACTOR_FLAG_IGNORE_STUCK_WARNING, qtrue );
	else if ( warning == "off_ground" )
		SetActorFlag( ACTOR_FLAG_IGNORE_OFF_GROUND_WARNING, qtrue );
}

void Actor::SetTargetable( Event *ev ) {
	qboolean bool_value;

	bool_value = (qboolean)ev->GetBoolean( 1 );

	SetActorFlag( ACTOR_FLAG_TARGETABLE, bool_value );
}

qboolean Actor::CanTarget( void ) {
	return GetActorFlag( ACTOR_FLAG_TARGETABLE );
}

void Actor::SetSpawnChance( Event *ev ) {
	spawn_chance = ev->GetFloat( 1 );
}

void Actor::AddSpawnItem( Event *ev ) {
	str spawn_item_name;

	spawn_item_name = ev->GetString( 1 );

	spawn_items.AddObject( spawn_item_name );
}

void Actor::ClearSpawnItems( Event *ev ) {
	spawn_items.ClearObjectList();
}

void Actor::SyncEnemy( Event *ev ) {
	Event *event;

	if ( currentEnemy && currentEnemy->isSubclassOf( Sentient ) ) {
		( (Sentient *)(Entity *)currentEnemy )->setSyncTarget( this );

		event = new Event( "syncanim" );
		event->AddString( "tag_enemy" );
		currentEnemy->ProcessEvent( event );
	}
}

void Actor::SetLeader( Event *ev ) {
	Event *e;

	if ( !ModeAllowed( ACTOR_MODE_SCRIPT ) ) {
		if ( mode == ACTOR_MODE_TALK )
			PostEvent( *ev, FRAMETIME );
		else if ( mode == ACTOR_MODE_AI )
			SendMoveDone( ev->GetThread() );
		return;
	}

	StartMode( ACTOR_MODE_SCRIPT );

	e = new Event( EV_Behavior_Args );

	e->SetSource( ev->GetSource() );

	if ( ev->GetSource() == EV_FROM_SCRIPT ) {
		e->SetThread( ev->GetThread() );
		e->SetLineNumber( ev->GetLineNumber() );
	}

	leader = ev->GetEntity( 1 );

	e->AddFloat( ev->GetFloat( 2 ) );
	e->AddFloat( ev->GetFloat( 3 ) );

	if ( ev->NumArgs() > 3 )
		e->AddString( ev->GetString( 4 ) );
	else
		e->AddString( "run" );

	SetBehavior( new FollowLeader, e, ev->GetThread() );
}

void Actor::SpawnItems( void ) {
	int number_of_spawn_items;
	int i;
	str spawn_item_name;

	number_of_spawn_items = spawn_items.NumObjects();

	// Spawn in all of the items in the spawn_item list

	if ( number_of_spawn_items ) {
		for ( i = 1; i <= number_of_spawn_items; i++ ) {
			spawn_item_name = spawn_items.ObjectAt( i );

			if ( spawn_item_name != "random" )
				SpawnItem( spawn_item_name );
		}
	}
}

void Actor::SpawnItem( str spawn_item_name ) {
	SpawnArgs args;
	Entity   *ent;
	Item     *item;


	args.setArg( "model", spawn_item_name );
	ent = args.Spawn();

	if ( !ent || !ent->isSubclassOf( Item ) )
		return;

	item = (Item *)ent;

	item->setOrigin( centroid );

	item->ProcessPendingEvents();

	item->PlaceItem();
	item->setOrigin( centroid );
	item->velocity = Vector( G_CRandom( 100 ), G_CRandom( 100 ), 200 + G_Random( 200 ) );
	item->edict->clipmask = CONTENTS_SOLID | CONTENTS_PLAYERCLIP;

	// Give the new item a targetname

	item->targetname = targetname;
	item->targetname += "_item";

	item->SetTargetName( item->targetname );
}

void Actor::Touch( Event *ev ) {
	Entity *other;

	other = ev->GetEntity( 1 );

	if ( other ) {
		if ( other->isSubclassOf( Player ) && !Likes( other ) )
			Stimuli( STIMULI_SIGHT, other, qfalse );

		if ( other->client )
			AddStateFlag( STATE_FLAG_PLAYER_TOUCHED );
	}
}

qboolean Actor::CanJump( void ) {
	return (qboolean)( HasAnim( "jump" ) && HasAnim( "fall" ) && HasAnim( "land" ) );
}

void Actor::SetUseGravity( Event *ev ) {
	qboolean use_gravity;

	use_gravity = (qboolean)ev->GetBoolean( 1 );

	SetActorFlag( ACTOR_FLAG_USE_GRAVITY, use_gravity );

	if ( use_gravity )
		gravity = 1;
	else
		gravity = 0;
}

void Actor::SetAllowFall( Event *ev ) {
	qboolean allow_fall;

	if ( ev->NumArgs() > 0 )
		allow_fall = (qboolean)ev->GetBoolean( 1 );
	else
		allow_fall = qtrue;

	SetActorFlag( ACTOR_FLAG_ALLOW_FALL, allow_fall );
}

void Actor::SetHaveThing( Event *ev ) {
	int      thing_number;
	qboolean thing_bool;

	thing_number = ev->GetInteger( 1 );
	thing_bool = (qboolean)ev->GetBoolean( 2 );

	switch ( thing_number ) {
	case 1:
		SetActorFlag( ACTOR_FLAG_HAS_THING1, thing_bool );
		break;
	case 2:
		SetActorFlag( ACTOR_FLAG_HAS_THING2, thing_bool );
		break;
	case 3:
		SetActorFlag( ACTOR_FLAG_HAS_THING3, thing_bool );
		break;
	case 4:
		SetActorFlag( ACTOR_FLAG_HAS_THING4, thing_bool );
		break;
	default:
		gi.DPrintf( "Has thing %d out of range\n", thing_number );
		return;
	}
}

void Actor::SetActorFlag( int flag, qboolean flag_value ) {
	unsigned int *flags;
	int           index;
	int           shift;

	if ( flag > ACTOR_FLAG_MAX ) {
		gi.DPrintf( "Actor flag %d out of range\n", flag );
		return;
	}

	shift = flag % 32;
	index = flag / 32;

	switch ( index ) {
	case 0:
		flags = &actor_flags1;
		break;
	case 1:
		flags = &actor_flags2;
		break;
	default:
		gi.DPrintf( "Actor flag %d out of range\n", flag );
		return;
	}

	if ( flag_value )
		*flags |= 1 << shift;
	else
		*flags &= ~( 1 << shift );
}

qboolean Actor::GetActorFlag( int flag ) {
	unsigned int *flags;
	int           index;
	int           shift;

	if ( flag > ACTOR_FLAG_MAX ) {
		gi.DPrintf( "Actor flag %d out of range\n", flag );
		return qfalse;
	}

	shift = flag % 32;
	index = flag / 32;

	switch ( index ) {
	case 0:
		flags = &actor_flags1;
		break;
	case 1:
		flags = &actor_flags2;
		break;
	default:
		gi.DPrintf( "Actor flag %d out of range\n", flag );
		return qfalse;
	}

	if ( *flags & ( 1 << shift ) )
		return qtrue;
	else
		return qfalse;
}

void Actor::SetBounceOff( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_BOUNCE_OFF, qtrue );
}

void Actor::BounceOffEvent( Event *ev ) {
	Vector  object_origin;
	Vector  object_angles;
	Entity *effect;
	Event  *event;

	if ( bounce_off_effect.length() ) {
		object_origin = ev->GetVector( 1 );

		effect = new Animate;
		effect->setModel( bounce_off_effect );

		effect->setOrigin( object_origin );
		effect->setSolidType( SOLID_NOT );

		if ( ev->NumArgs() > 1 ) {
			object_angles = ev->GetVector( 2 );
			effect->setAngles( object_angles );
		}

		event = new Event( EV_Remove );
		effect->PostEvent( event, 5 );
	}
}

void Actor::SetBounceOffEffect( Event *ev ) {
	bounce_off_effect = ev->GetString( 1 );
}

void Actor::GotoNextStage( Event *ev ) {
	stage++;
}

void Actor::GotoPrevStage( Event *ev ) {
	stage--;

	if ( stage < 1 )
		stage = 1;
}

void Actor::GotoStage( Event *ev ) {
	stage = ev->GetInteger( 1 );
}

void Actor::NotifyOthersAtDeath( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_NOTIFY_OTHERS_AT_DEATH, qtrue );
}

void Actor::NotifyOthersOfDeath( void ) {
	int    i;
	Actor *act;

	for ( i = 1; i <= ActiveList.NumObjects(); i++ ) {
		act = ActiveList.ObjectAt( i );

		if ( name.length() && name == act->name && Vector( act->origin - origin ).length() < 1000 )
			act->AddStateFlag( STATE_FLAG_OTHER_DIED );
	}
}

void Actor::Pickup( Event *ev ) {
	str    tag_name;
	int    tag_num;
	Vector new_angles;

	tag_name = ev->GetString( 1 );
	tag_num = gi.Tag_NumForName( edict->s.modelindex, tag_name.c_str() );

	new_angles = "0 0 0";

	if ( pickup_ent ) {
		pickup_ent->setAngles( new_angles );
		pickup_ent->attach( entnum, tag_num );
	}
}

void Actor::Throw( Event *ev ) {
	int     i;
	int     num;
	Entity *child;
	Vector  pos;
	Vector  forward;
	str     tag_name;
	int     tag_num;

	tag_name = ev->GetString( 1 );
	tag_num = gi.Tag_NumForName( edict->s.modelindex, tag_name.c_str() );

	for ( i = 0, num = numchildren; i < MAX_MODEL_CHILDREN; i++ ) {
		if ( children[i] == ENTITYNUM_NONE ) {
			continue;
		}

		child = (Entity *)G_GetEntity( children[i] );

		if ( child->edict->s.tag_num == tag_num ) {
			child->detach();

			child->setSolidType( SOLID_BBOX );

			child->setAngles( angles );

			child->groundentity = NULL;
			child->lastgroundentity = NULL;

			tag_num = gi.Tag_NumForName( edict->s.modelindex, tag_name.c_str() );
			GetTag( tag_num, &pos, &forward );

			child->velocity = orientation[0];
			child->velocity *= 500;

			child->velocity.z = 400;
		}

		num--;

		if ( !num )
			break;
	}
}

void Actor::SolidMask( Event *ev ) {
	edict->clipmask = MASK_MONSTERSOLID;
}

void Actor::IgnoreMonsterClip( Event *ev ) {
	edict->clipmask &= ~CONTENTS_MONSTERCLIP;
}

void Actor::NotSolidMask( Event *ev ) {
	edict->clipmask = MASK_DEADSOLID;
}

void Actor::NoMask( Event *ev ) {
	edict->clipmask = 0;
}

void Actor::SawEnemy( Event *ev ) {
	last_enemy_sight_time = level.time;
}

void Actor::SetMask( Event *ev ) {
	str mask_name;

	mask_name = ev->GetString( 1 );

	if ( mask_name == "monstersolid" )
		edict->clipmask = MASK_MONSTERSOLID;
	else if ( mask_name == "deadsolid" )
		edict->clipmask = MASK_DEADSOLID;
	else if ( mask_name == "none" )
		edict->clipmask = 0;
	else if ( mask_name == "pathsolid" )
		edict->clipmask = MASK_PATHSOLID;
	else
		gi.DPrintf( "Unknown mask name - %s\n", mask_name.c_str() );
}

void Actor::TossPlayer( Event *ev ) {
	Vector  dir;
	trace_t trace;
	int     i;
	int     j;
	int     count = 0;

	if ( !currentEnemy || ( currentEnemy->edict->s.parent != entnum ) )
		return;

	Vector toss = ev->GetVector( 1 );

	currentEnemy->flags &= ~FL_PARTIAL_IMMOBILE;
	currentEnemy->ProcessEvent( EV_Detach );

	currentEnemy->velocity.x = orientation[0][0] * toss.x;
	currentEnemy->velocity.y = orientation[0][1] * toss.y;
	currentEnemy->velocity.z = toss.z;

	trace = G_Trace( currentEnemy->origin, currentEnemy->mins, currentEnemy->maxs, currentEnemy->origin, currentEnemy, MASK_PLAYERSOLID, qtrue, "throwcheck" );

	if ( trace.startsolid ) {
		for ( j = 0, i = 0; trace.startsolid && ( i < 1080 ); i += 72, count++, j += 64 ) {
			dir = currentEnemy->velocity;
			dir.normalize();
			dir = dir * i;

			trace = G_Trace( currentEnemy->origin + dir, currentEnemy->mins, currentEnemy->maxs, currentEnemy->origin, currentEnemy, MASK_PLAYERSOLID, qtrue, "throwcheck2" );

			if ( trace.startsolid ) {
				dir.x = 0;
				dir.y = 0;
				dir.z = j;

				trace = G_Trace( currentEnemy->origin + dir, currentEnemy->mins, currentEnemy->maxs, currentEnemy->origin, currentEnemy, MASK_PLAYERSOLID, qtrue, "throwcheck3" );
			}
		}
	}

	if ( count )
		currentEnemy->origin = trace.endpos;
}

void Actor::LetGo( Event *ev ) {
	if ( currentEnemy && currentEnemy->client && ( ( currentEnemy->edict->s.parent == entnum ) || ( currentEnemy->edict->s.parent == ENTITYNUM_NONE ) ) ) {
		( (Player *)(Entity *)currentEnemy )->SetGrabbed( qfalse );
	}
}

void Actor::SetWatchOffset( Event *ev ) {
	watch_offset = ev->GetVector( 1 );
}

void Actor::SetWatchEnemy( Event *ev ) {
	if ( ev->NumArgs() > 0 )
		SetActorFlag( ACTOR_FLAG_WATCH_ENEMY, (qboolean)ev->GetBoolean( 1 ) );
	else
		SetActorFlag( ACTOR_FLAG_WATCH_ENEMY, qtrue );
}

void Actor::SetEnemy( Event *ev ) {
	if ( GetActorFlag( ACTOR_FLAG_AI_ON ) )
		return;

	currentEnemy = ev->GetEntity( 1 );
}

void Actor::SetProjAccuracy( Event *ev ) {
	if ( ev->NumArgs() > 0 )
		proj_accuracy = ev->GetFloat( 1 );
	else
		proj_accuracy = 1;

	switch ( skill->integer ) {
	case 0:
		proj_accuracy -= 0.2;
		break;
	case 2:
		proj_accuracy += 0.1;
		break;
	case 3:
		proj_accuracy += 0.2;
		break;
	}

	if ( proj_accuracy > 1 )
		proj_accuracy = 1;
	else if ( proj_accuracy < 0.2 )
		proj_accuracy = 0.2f;
}

void Actor::SetProjLeadingAccuracy( Event *ev ) {
	if ( ev->NumArgs() > 0 )
		proj_leading_accuracy = ev->GetFloat( 1 );
	else
		proj_leading_accuracy = 0;

	switch ( skill->integer ) {
	case 0:
		proj_leading_accuracy -= 0.2;
		break;
	case 2:
		proj_leading_accuracy += 0.1;
		break;
	case 3:
		proj_leading_accuracy += 0.2;
		break;
	}

	if ( proj_leading_accuracy > 1 )
		proj_leading_accuracy = 1;
	else if ( proj_leading_accuracy < 0 )
		proj_leading_accuracy = 0;
}

void Actor::SetPostThink( Event *ev ) {
	qboolean post_think;

	if ( ev->NumArgs() > 0 )
		post_think = (qboolean)ev->GetBoolean( 1 );
	else
		post_think = qtrue;

	if ( post_think )
		flags |= FL_POSTTHINK;
	else
		flags &= ~FL_POSTTHINK;
}

void Actor::SetStealth( Event *ev ) {
	if ( ev->NumArgs() > 0 )
		stealthy = ev->GetBoolean( 1 );
}

void Actor::setSize( Vector min, Vector max ) {
	min *= edict->s.scale;
	max *= edict->s.scale;
	Sentient::setSize( min, max );
}

void Actor::SetHealth( Event *ev ) {
	health = ev->GetFloat( 1 ) * edict->s.scale;
	max_health = health;
}

void Actor::AddHealth( Event *ev ) {
	float health_to_add;
	float maxhealth;


	health_to_add = ev->GetFloat( 1 );

	if ( ev->NumArgs() > 1 )
		maxhealth = ev->GetFloat( 2 );
	else
		maxhealth = max_health;

	health += health_to_add;

	if ( health > maxhealth )
		health = maxhealth;
}

void Actor::SetTurnSpeed( Event *ev ) {
	turnspeed = ev->GetFloat( 1 );
}

void Actor::SetMaxInactiveTime( Event *ev ) {
	max_inactive_time = ev->GetFloat( 1 );
}

void Actor::SetFov( Event *ev ) {
	fov = ev->GetFloat( 1 );
	fovdot = cos( fov * 0.5 * M_PI / 180.0 );
}

void Actor::SetVisionDistance( Event *ev ) {
	vision_distance = ev->GetFloat( 1 );
}

bool Actor::IsEntityAlive( Entity *ent ) {
	return ( ent &&
		!ent->deadflag &&
		( ent->health > 0 ) &&
		!( ent->flags & FL_NOTARGET ) &&
		level.ai_on );
}

void Actor::Name( Event *ev ) {
	name = ev->GetString( 1 );
}

void Actor::SetupTriggerField( Event *ev ) {
	Vector      min;
	Vector      max;
	TouchField *trig;

	min = ev->GetVector( 1 );
	max = ev->GetVector( 2 );

	min = min + origin;
	max = max + origin;

	trig = new TouchField;
	trig->Setup( this, EV_ActorTriggerTouched, min, max, TRIGGER_PLAYERS | TRIGGER_MONSTERS );
	trigger = trig;
}

void Actor::TriggerTouched( Event *ev ) {
	Entity *other;

	other = ev->GetEntity( 1 );

	if (
		( other->movetype != MOVETYPE_NONE ) &&
		( other->movetype != MOVETYPE_STATIONARY ) &&
		( IsEntityAlive( other ) ) )
		AddStateFlag( STATE_FLAG_TOUCHED );

	if ( other->client )
		AddStateFlag( STATE_FLAG_PLAYER_TOUCHED );
}

void Actor::Postthink( void ) {
	BoundingBox *bbox;

	if ( edict->s.parent != ENTITYNUM_NONE ) {
		Entity       *parent;
		orientation_t orient;

		parent = G_GetEntity( edict->s.parent );
		parent->GetTag( edict->s.tag_num, &orient );
		setOrigin( orient.origin );
		VectorCopy( orient.axis[0], orientation[0] );
		VectorCopy( orient.axis[1], orientation[1] );
		VectorCopy( orient.axis[2], orientation[2] );
	}

	for ( bbox = boundingboxes; bbox; bbox = bbox->next )
		bbox->UpdatePosition();
}

void MonsterStart::Startup( Event *ev ) {
	groupleader = GetGroupLeader( targetname );
	if ( !groupleader ) {
		groupleader = this;
		groupnext = NULL;
	} else {
		groupnext = groupleader->groupnext;
		groupleader->groupnext = this;
	}

	PostEvent( EV_Remove, 0.1f );
}

BoundingBox::~BoundingBox() {
	RemoveFromActor();
}

qboolean BoundingBox::AddToActor( Actor *actor, const char *tagname, Vector mins, Vector maxs, str name ) {
	RemoveFromActor();

	setSize( mins, maxs );
	bbox_name = name;

	tagnum = gi.Tag_NumForName( actor->edict->s.modelindex, tagname );
	if ( tagnum != -1 ) {
		owner = actor;
		next = owner->boundingboxes;
		owner->boundingboxes = this;

		mass = owner->mass;
		takedamage = owner->takedamage;
		edict->contents = CONTENTS_SHOOTABLE_ONLY;
		setSolidType( owner->edict->solid );
		edict->ownerNum = owner->entnum;

		UpdatePosition();

		return qtrue;
	}

	return qfalse;
}

void Actor::OnlyShootable( Event *ev ) {
	setContents( CONTENTS_SHOOTABLE_ONLY );
	link();
}

void Actor::AddStateFlag( unsigned int flag ) {
	int     current_other_part;
	part_t *other_part;
	Entity *other_ent;
	Actor  *other_act;
	int     current_part;
	part_t *part;

	// Update my state flags

	state_flags |= flag;

	// Update all the other parts of my state flags

	for ( current_other_part = 1; current_other_part <= parts.NumObjects(); current_other_part++ ) {
		other_part = &parts.ObjectAt( current_other_part );

		other_ent = other_part->ent;
		other_act = (Actor *)other_ent;

		// Look for ourselves in this part's part list

		for ( current_part = 1; current_part <= other_act->parts.NumObjects(); current_part++ ) {
			part = &other_act->parts.ObjectAt( current_part );

			if ( part->ent == this ) {
				// Found ourselves, update state flags

				part->state_flags |= flag;
			}
		}
	}
}

void Actor::ClearStateFlags( void ) {
	int     current_part;
	part_t *part;


	// Clear my state flags

	state_flags = 0;

	// Clear all the other parts state flags

	for ( current_part = 1; current_part <= parts.NumObjects(); current_part++ ) {
		part = &parts.ObjectAt( current_part );

		part->state_flags = 0;
	}
}

void Actor::NoChatterEvent( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_NOCHATTER, qtrue );
}

void Actor::Chatter( const char *snd, float chance, float volume, int channel ) {
	str realname;

	if ( GetActorFlag( ACTOR_FLAG_NOCHATTER ) || chattime > level.time ) {
		return;
	}

	if ( G_Random( 10 ) > chance ) {
		chattime = level.time + 1 + G_Random( 2 );
		return;
	}

	realname = GetRandomAlias( snd );
	if ( realname.length() > 1 ) {
		float delay;

		delay = gi.SoundLength( realname.c_str() );

		if ( delay < 0 )
			gi.DPrintf( "Lip file not found for dialog %s\n", realname.c_str() );

		chattime = level.time + delay + 4 + G_Random( 5 );
		Sound( realname, channel, volume );
	} else {
		// set it into the future, so we don't check it again right away
		chattime = level.time + 1;
	}
}

void Actor::ActivateEvent( Event *ev ) {
	if ( ( deadflag ) && ( actortype != IS_INANIMATE ) ) {
		return;
	}

	if ( spawnflags & ACTOR_START_HIDDEN ) {
		float height;

		height = maxs.z * 0.5;
		MeleeAttack( origin, origin, 10000, this, MOD_TELEFRAG, maxs.x, -height, height );
		SetActorFlag( ACTOR_FLAG_TARGETABLE, qtrue );
		SetActorFlag( ACTOR_FLAG_AI_ON, qtrue );
		stimuli = STIMULI_ALL;
		showModel();
		setSolidType( SOLID_BBOX );
		ProcessEvent( EV_Actor_Start );
		spawnflags &= ~ACTOR_START_HIDDEN;
	} else {
		ProcessEvent( EV_Actor_AttackPlayer );

		AddStateFlag( STATE_FLAG_ACTIVATED );
	}
}

void Actor::UseEvent( Event *ev ) {
	Sentient *user;
	Talk     *talk;


	AddStateFlag( STATE_FLAG_USED );

	if ( !ModeAllowed( ACTOR_MODE_TALK ) )
		return;

	StartMode( ACTOR_MODE_TALK );

	user = (Sentient *)ev->GetEntity( 1 );

	talk = new Talk;
	talk->SetUser( user );
	SetBehavior( talk );
}

void Actor::Think( void ) {
	// Update boss health if necessary

	if ( GetActorFlag( ACTOR_FLAG_UPDATE_BOSS_HEALTH ) && max_boss_health && mode == ACTOR_MODE_AI ) {
		char bosshealth_string[20];
		sprintf( bosshealth_string, "%.5f", health / max_boss_health );
		gi.cvar_set( "bosshealth", bosshealth_string );
	}

	// Check for the ground

	if ( last_origin != origin )
		SetActorFlag( ACTOR_FLAG_HAVE_MOVED, qtrue );

	if ( !( flags & FL_SWIM ) && !( flags & FL_FLY ) ) {
		if ( GetActorFlag( ACTOR_FLAG_HAVE_MOVED ) ||
			( groundentity && groundentity->entity && groundentity->entity->entnum != ENTITYNUM_WORLD ) )
			CheckGround();
	}

	// Do falling stuff

	if ( groundentity ) {
		if ( !Immune( MOD_FALLING ) && !( flags & FL_FLY ) && ( origin.z + 1000 < last_ground_z ) )
			Damage( world, world, 1000, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_FALLING );

		last_ground_z = origin.z;
	}

	last_origin = origin;

	if ( !deadflag ) {
		// Check to see if stunned

		CheckStun();

		// See if can talk to the player

		TryTalkToPlayer();

		// Make sure we can still see our enemy

		if ( max_inactive_time && currentEnemy && next_enemy_try_sight_time < level.time && !IsBlind() ) {
			float next_sight_delay;

			next_sight_delay = max_inactive_time / 5 + G_CRandom( 0.5 );

			if ( next_sight_delay < 1 )
				next_sight_delay = 1;

			next_enemy_try_sight_time = level.time + next_sight_delay;

			if ( !level.ai_on ) {
				last_enemy_sight_time = level.time;
			} else {
				if ( CanSeeEnemyFrom( origin ) ) {
					last_enemy_sight_time = level.time;
					last_known_enemy_pos = currentEnemy->centroid;
				}

				if ( last_enemy_sight_time + max_inactive_time < level.time )
					currentEnemy = NULL;
			}
		}

		// If actor doesn't have an enemy right now try to find one
		if ( !IsBlind() && !IsEntityAlive( currentEnemy ) && next_find_enemy_time <= level.time ) {
			if ( level.ai_on )
				FindEnemy();
			next_find_enemy_time = level.time + .8 + G_Random( .4 );
		}

		if ( !name.cmpn( "Demon", 5 ) && !strcmp( currentState->getName(), "CHASE" ) && currentEnemy &&
			currentEnemy->isSubclassOf( Actor ) && !( (Actor *)(Entity *)currentEnemy )->name.cmp( "Cheshire Cat" ) )
			ready_to_die = qtrue;

		// Do the state machine for this creature

		ProcessActorStateMachine();

		// See if we should go back to sleep

		if ( ( mode == ACTOR_MODE_AI || mode == ACTOR_MODE_IDLE ) && !currentEnemy && !GetActorFlag( ACTOR_FLAG_INVESTIGATING ) && next_try_sleep_time < level.time ) {
			Entity *player;

			next_try_sleep_time = level.time + 1.0;

			player = g_entities[0].entity;

			if ( mode == ACTOR_MODE_IDLE && player && !( player->flags & FL_NOTARGET ) && gi.inPVS( player->centroid, centroid ) &&
				( world->farplane_distance == 0 || Distance( player->centroid, centroid ) < world->farplane_distance ) )
				last_time_active = level.time;

			if ( !level.ai_on )
				last_time_active = level.time;

			if ( max_inactive_time && last_time_active + 5 < level.time ) {
				if ( mode == ACTOR_MODE_AI ) {
					EndMode();

					Sleep();

					if ( idle_thread.length() > 1 ) {
						actorthread = ExecuteThread( idle_thread, qfalse );

						if ( !actorthread )
							warning( "Idle", "could not process idle_thread" );
					}
				} else {
					Sleep();
				}
			}
		} else if ( currentEnemy || GetActorFlag( ACTOR_FLAG_INVESTIGATING ) || mode == ACTOR_MODE_SCRIPT || mode == ACTOR_MODE_TALK ) {
			last_time_active = level.time;
		}

		if ( actortype == IS_INANIMATE ) {
			if ( behavior && !behavior->Evaluate( *this ) ) {
				// stop thinking
				flags &= ~FL_THINK;
				EndBehavior();

				// remove them from the active list
				ActiveList.RemoveObject( (Actor *)this );
			}
			return;
		}

		eyeposition[2] = maxs[2] + eyeoffset[2];
		//angles.z = 0;

		// Process the current behavior

		if ( behavior && !behavior->Evaluate( *this ) ) {
			if ( Q_stricmp( behavior->getClassname(), "Talk" ) == 0 ) {
				EndBehavior();
				EndMode();
			} else {
				EndBehavior();
			}

			// Process state machine again because the behavior finished
			ProcessActorStateMachine();
		}

		// Reset the animation is done flag

		SetActorFlag( ACTOR_FLAG_ANIM_DONE, qfalse );
		state_flags &= ~( STATE_FLAG_IN_PAIN | STATE_FLAG_SMALL_PAIN );

		// Change the animation if necessary

		if ( newanimnum != -1 )
			ChangeAnim();
	}

	// Do the movement

	if ( !( flags & FL_IMMOBILE ) && !( flags & FL_PARTIAL_IMMOBILE ) ) {
		CalcMove();
		lastmove = STEPMOVE_STUCK;

		if ( flags & FL_SWIM )
			lastmove = WaterMove();
		else if ( flags & FL_FLY )
			lastmove = AirMove();
		else
			lastmove = TryMove();

		if ( lastmove != STEPMOVE_OK ) {
			if ( lastmove == STEPMOVE_BLOCKED_BY_FALL )
				AddStateFlag( STATE_FLAG_MOVE_BLOCKED_FALL );
			else if ( lastmove == STEPMOVE_BLOCKED_BY_WORLD || lastmove == STEPMOVE_BLOCKED_BY_WATER || lastmove == STEPMOVE_BLOCKED_BY_LAVA || lastmove == STEPMOVE_BLOCKED_BY_SLIME )
				AddStateFlag( STATE_FLAG_MOVE_BLOCKED );
		}
	}

	if ( !deadflag ) {
		if ( watertype & CONTENTS_LAVA )
			Damage( world, world, 15, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_LAVA );

		if ( watertype & CONTENTS_SLIME )
			Damage( world, world, 5, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_SLIME );

		// See if we should damage the actor because of waterlevel

		if ( waterlevel == 3 && !( flags & FL_SWIM ) ) {
			// if out of air, start drowning
			if ( air_finished < level.time ) {
				// we may have been in a water brush when we spawned, so check our water level again to be sure
				CheckWater();
				if ( waterlevel < 3 ) {
					// we're ok, so reset our air
					air_finished = level.time + 5;
				} else if ( next_drown_time < level.time && health > 0 ) {
					// drown!
					next_drown_time = level.time + 1;

					//Sound( "snd_uwchoke", CHAN_VOICE );
					BroadcastSound();

					Damage( world, world, 15, origin, vec_zero, vec_zero, 0, DAMAGE_NO_ARMOR, MOD_DROWN );
				}
			}
		} else {
			air_finished = level.time + 5;
		}

		if ( GetActorFlag( ACTOR_FLAG_WATCH_ENEMY ) ) {
			Vector dir;
			Vector angles;
			Vector tag_pos;
			Vector angles_diff;
			Vector watch_position;
			Actor *act = NULL;
			Vector change;
			Vector current_head_angles;

			current_head_angles = GetControllerAngles( ACTOR_HEAD_TAG );

			SetActorFlag( ACTOR_FLAG_TURNING_HEAD, qtrue );

			if ( currentEnemy && ( gi.Tag_NumForName( edict->s.modelindex, "Bip01 Head" ) >= 0 ) && !currentEnemy->stealthy ) {
				GetTag( "Bip01 Head", &tag_pos );

				if ( currentEnemy->isSubclassOf( Actor ) )
					act = (Actor *)(Entity *)currentEnemy;

				if ( act && act->watch_offset != vec_zero ) {
					MatrixTransformVector( act->watch_offset, act->orientation, watch_position );
					watch_position += currentEnemy->origin;
				} else {
					watch_position = currentEnemy->centroid;
				}

				dir = watch_position - tag_pos;
				angles = dir.toAngles();

				angles_diff = angles - this->angles;
			} else {
				angles_diff = vec_zero;
			}

			angles_diff[YAW] = AngleNormalize180( angles_diff[YAW] );
			angles_diff[PITCH] = AngleNormalize180( angles_diff[PITCH] );

			// Make sure we don't turn neck too far

			if ( angles_diff[YAW] < -80 )
				angles_diff[YAW] = -80;
			else if ( angles_diff[YAW] > 80 )
				angles_diff[YAW] = 80;

			if ( angles_diff[PITCH] < -45 )
				angles_diff[PITCH] = -45;
			else if ( angles_diff[PITCH] > 45 )
				angles_diff[PITCH] = 45;

			angles_diff[ROLL] = 0;

			// Make sure we don't change our head angles too much at once

			change = angles_diff - current_head_angles;

			if ( change[YAW] > turnspeed )
				angles_diff[YAW] = current_head_angles[YAW] + turnspeed;
			else if ( change[YAW] < -turnspeed )
				angles_diff[YAW] = current_head_angles[YAW] - turnspeed;

			if ( change[PITCH] > turnspeed )
				angles_diff[PITCH] = current_head_angles[PITCH] + turnspeed;
			else if ( change[PITCH] < -turnspeed )
				angles_diff[PITCH] = current_head_angles[PITCH] - turnspeed;

			SetControllerAngles( ACTOR_HEAD_TAG, angles_diff );
			real_head_pitch = angles_diff[PITCH];
		}

		if (
			( movetype != MOVETYPE_NONE ) &&
			( movetype != MOVETYPE_STATIONARY ) &&
			GetActorFlag( ACTOR_FLAG_TOUCH_TRIGGERS ) &&
			GetActorFlag( ACTOR_FLAG_HAVE_MOVED ) )
			G_TouchTriggers( this );

		if ( groundentity && ( groundentity->entity != world ) && !M_CheckBottom( this ) ) {
			// G_FixCheckBottom( this );
			flags |= FL_PARTIALGROUND;
		}
	}
}

qboolean Actor::GetClosestTag( str tag_name, int number_of_tags, Vector target, Vector *orig ) {
	str      temp_tag_name;
	Vector   temp_orig;
	Vector   diff;
	float    dist;
	float    best_dist = -1;
	qboolean found = qfalse;
	int      i;
	char     number[5];

	if ( number_of_tags == 1 ) {
		return GetTag( tag_name.c_str(), orig );
	}

	for ( i = 1; i <= number_of_tags; i++ ) {
		sprintf( number, "%d", i );

		temp_tag_name = tag_name + str( number );

		if ( GetTag( temp_tag_name.c_str(), &temp_orig ) ) {
			diff = target - temp_orig;
			dist = diff * diff;

			if ( dist < best_dist || best_dist < 0 ) {
				best_dist = dist;
				found = qtrue;
				*orig = temp_orig;
			}
		}
	}

	return found;
}

void Actor::Active( Event *ev ) {
	int active_flag;

	if ( ev->NumArgs() > 0 ) {
		active_flag = ev->GetInteger( 1 );

		if ( active_flag )
			SetActorFlag( ACTOR_FLAG_INACTIVE, qfalse );
		else
			SetActorFlag( ACTOR_FLAG_INACTIVE, qtrue );
	}
}

void Actor::SpawnActorAtLocation( Event *ev ) {
	str       model_name;
	str       pathnode_name;
	qboolean  attack;
	Vector    orig;
	Vector    ang;
	float     width;
	float     height;
	PathNode *goal;
	int       number_of_pathnodes;
	Animate  *effect;
	trace_t   trace;
	Vector    spawn_mins;
	Vector    spawn_maxs;

	model_name = ev->GetString( 1 );
	pathnode_name = ev->GetString( 2 );
	number_of_pathnodes = ev->GetInteger( 3 );
	attack = (qboolean)ev->GetBoolean( 4 );
	width = ev->GetFloat( 5 );
	height = ev->GetFloat( 6 );

	// Get the pathnode name to spawn in to

	pathnode_name += (int)( G_Random( number_of_pathnodes ) + 1 );

	// Find the path node

	goal = AI_FindNode( pathnode_name );

	if ( !goal ) {
		gi.Printf( "Can't find position %s\n", pathnode_name.c_str() );
		return;
	}

	// Set the spawn in position/direction

	orig = goal->origin;
	ang = goal->angles;

	spawn_mins.x = -width;
	spawn_mins.y = -width;
	spawn_mins.z = 0;

	spawn_maxs.x = width;
	spawn_maxs.y = width;
	spawn_maxs.z = height;

	trace = G_Trace( orig + "0 0 64", spawn_mins, spawn_maxs, orig - "0 0 128", (Entity *)NULL, MASK_PATHSOLID, qfalse, "SpawnActorAtLocation" );

	if ( trace.allsolid )
		return;

	orig = trace.endpos;

	SpawnActor( model_name, orig, ang, 1, attack, width, height );

	// Spawn in teleport effect

	effect = new Animate;
	effect->setModel( "fx_teleport3.tik" );
	effect->setOrigin( orig );
	effect->setSolidType( SOLID_NOT );
	effect->RandomAnimate( "idle", EV_Remove );
	effect->Sound( "snd_teleport" );
}

void Actor::SpawnActorAtTag( Event *ev ) {
	str      model_name;
	str      tag_name;
	int      how_many;
	qboolean attack;
	float    spawn_offset = 0;
	Vector   tag_orig;
	Vector   tag_dir;
	float    spawn_speed = 0;
	Vector   new_orig;
	Vector   new_dir;
	float    width;
	float    height;
	Actor   *new_actor;

	model_name = ev->GetString( 1 );
	tag_name = ev->GetString( 2 );
	how_many = ev->GetInteger( 3 );
	attack = (qboolean)ev->GetBoolean( 4 );
	width = ev->GetFloat( 5 );
	height = ev->GetFloat( 6 );

	if ( ev->NumArgs() > 6 )
		spawn_offset = ev->GetFloat( 7 );

	if ( ev->NumArgs() > 7 )
		spawn_speed = ev->GetFloat( 8 );

	// Calculate a good origin/angles

	GetTag( tag_name.c_str(), &tag_orig, &tag_dir );

	new_orig = tag_orig + tag_dir * spawn_offset;
	new_dir = tag_dir * -1;

	new_actor = SpawnActor( model_name, new_orig, new_dir, how_many, attack, width, height );

	if ( new_actor )
		new_actor->velocity = tag_dir * spawn_speed;
}

Actor *Actor::SpawnActor( str model_name, Vector orig, Vector ang, int how_many, qboolean attack, float width, float height ) {
	Actor  *new_actor = NULL;
	int     current_actor;
	trace_t trace;
	Vector  spawn_mins;
	Vector  spawn_maxs;

	// Make sure this origin is reasonable

	spawn_mins[0] = -width;
	spawn_mins[1] = -width;
	spawn_mins[2] = 0;

	spawn_maxs[0] = width;
	spawn_maxs[1] = width;
	spawn_maxs[2] = height;

	//trace = G_Trace( tag_orig, spawn_mins, spawn_maxs, new_orig, this, MASK_MONSTERSOLID, false, "Actor::SpawnActor" );
	trace = G_Trace( orig, spawn_mins, spawn_maxs, orig, NULL, MASK_MONSTERSOLID, qfalse, "Actor::SpawnActor" );

	if ( trace.fraction != 1 || trace.allsolid )
		return NULL;

	// Spawn in all new actors

	for ( current_actor = 0; current_actor < how_many; current_actor++ ) {
		new_actor = new Actor;
		new_actor->setModel( model_name );

		new_actor->setOrigin( orig );
		new_actor->setAngles( angles );

		// Make new actor attack player if requested

		if ( attack )
			new_actor->PostEvent( EV_Actor_AttackPlayer, 0 );

		// Update number of spawns

		num_of_spawns++;

		// Save our parent

		new_actor->spawnparent = this;

		// Give the new actor a targetname

		new_actor->targetname = targetname;
		new_actor->targetname += "_spawned";

		new_actor->SetTargetName( new_actor->targetname );
	}

	return new_actor;
}

void Actor::TryTalkToPlayer( void ) {
	int        player_near = false;
	Entity    *ent_in_range;
	int        i;
	Vector     delta;
	gentity_t *ed;
	float      dist2;
	Sentient  *user = NULL;
	Talk      *talk;

	// See if we should even bother looking for players

	if ( level.cinematic )
		next_player_near = level.time + 5.0;

	if ( deadflag || actortype != IS_FRIEND || next_player_near > level.time || !ModeAllowed( ACTOR_MODE_TALK ) )
		return;

	next_player_near = level.time + .2 + G_Random( .1 );

	// See if we are near the player

	for ( i = 0; i < game.maxclients; i++ ) {
		ed = &g_entities[i];

		if ( !ed->inuse || !ed->entity )
			continue;

		ent_in_range = ed->entity;

		if ( EntityHasFireType( ent_in_range, FT_MELEE ) || EntityHasFireType( ent_in_range, FT_BULLET ) ||
			EntityHasFireType( ent_in_range, FT_PROJECTILE ) )
			continue;

		if ( IsEntityAlive( ent_in_range ) && ent_in_range->velocity == vec_zero ) {
			delta = centroid - ent_in_range->centroid;

			// dot product returns length squared

			dist2 = delta * delta;

			if ( ( dist2 <= 100 * 100 ) && CanSee( ent_in_range ) ) {
				player_near = true;
				user = (Sentient *)ent_in_range;
			}
		}
	}

	if ( !player_near ) {
		SetActorFlag( ACTOR_FLAG_LAST_TRY_TALK, qfalse );
		return;
	}

	if ( !GetActorFlag( ACTOR_FLAG_LAST_TRY_TALK ) ) {
		SetActorFlag( ACTOR_FLAG_LAST_TRY_TALK, qtrue );
		return;
	}

	SetActorFlag( ACTOR_FLAG_LAST_TRY_TALK, qfalse );

	// Go to talk mode

	StartMode( ACTOR_MODE_TALK );

	talk = new Talk;
	talk->SetUser( user );
	SetBehavior( talk );
}

void Actor::AllowTalk( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_ALLOW_TALK, (qboolean)ev->GetBoolean( 1 ) );
}

void Actor::AllowHangBack( Event *ev ) {
	SetActorFlag( ACTOR_FLAG_ALLOW_HANGBACK, (qboolean)ev->GetBoolean( 1 ) );
}

qboolean Actor::CheckBottom( void ) {
	//Vector	test_mins, test_maxs;
	Vector  start, stop;
	trace_t trace;
	int     x, y;
	int     corners_ok;
	int     middle_ok;
	float   width;

	width = maxs[0];

	//test_mins = origin + mins;
	//test_maxs = origin + maxs;

	// First see if the origin is on a solid (this is the really simple test)

	start = origin - Vector( 0, 0, 1 );

	if ( gi.pointcontents( start, 0 ) == CONTENTS_SOLID )
		return qtrue;

	// Next see if at least 3 corners are on a solid (this is the simple test)

	corners_ok = 0;

	start[2] = absmin[2] - 1;

	for ( x = 0; x <= 1; x++ ) {
		for ( y = 0; y <= 1; y++ ) {
			start[0] = x ? absmax[0] : absmin[0];
			start[1] = y ? absmax[1] : absmin[1];

			if ( gi.pointcontents( start, 0 ) == CONTENTS_SOLID )
				corners_ok++;
		}
	}

	if ( corners_ok >= 3 )
		return qtrue;

	// Next do the hard test

	corners_ok = 0;
	middle_ok = 0;

	// Test the origin (if it is close to ground is a plus)

	start = origin;
	stop = start - Vector( 0, 0, width ); // Test down as far as the actor is wide

	trace = G_Trace( start, vec_zero, vec_zero, stop, this, ( CONTENTS_SOLID | CONTENTS_MONSTERCLIP ), qfalse, "CheckBottom 1" );

	if ( trace.fraction < 1 && trace.plane.normal[2] > .7 )
		middle_ok = 1;

	// Test all of the corners

	for ( x = 0; x <= 1; x++ ) {
		for ( y = 0; y <= 1; y++ ) {
			start[0] = x ? absmax[0] : absmin[0];
			start[1] = y ? absmax[1] : absmin[1];
			start[2] = origin[2];

			stop = start - Vector( 0, 0, 2 * width );

			trace = G_Trace( start, vec_zero, vec_zero, stop, this, ( CONTENTS_SOLID | CONTENTS_MONSTERCLIP ), qfalse, "CheckBottom 2" );

			if ( trace.fraction < 1 && trace.plane.normal[2] > .7 )
				corners_ok++;

			if ( ( middle_ok && corners_ok >= 1 ) || ( corners_ok >= 3 ) )
				return qtrue;
		}
	}

	return qfalse;
}

void Actor::ChangeType( Event *ev ) {
	velocity = vec_zero;
	setModel( ev->GetString( 1 ) );
	PostEvent( EV_Actor_Wakeup, FRAMETIME );
	NoLerpThisFrame();
}

MonsterStart *MonsterStart::GetGroupLeader( str &name ) {
	TargetList *tlist;
	Entity     *ent;
	int         num;
	int         i;

	tlist = world->GetTargetList( name, qtrue );
	num = tlist->list.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		ent = tlist->list.ObjectAt( i );
		if ( ent->isSubclassOf( MonsterStart ) && ( (MonsterStart *)ent )->groupleader )
			return ( (MonsterStart *)ent )->groupleader;
	}

	return NULL;
}

MonsterStart *MonsterStart::GetRandomSpot( str &name ) {
	MonsterStart *leader;
	MonsterStart *spot;
	int           num;
	int           i;

	leader = GetGroupLeader( name );
	if ( !leader )
		return NULL;

	num = 0;
	for ( spot = leader; spot; spot = spot->groupnext )
		num++;

	num = G_Random( num );

	for ( spot = leader, i = 0; spot; spot = spot->groupnext, i++ ) {
		if ( i == num )
			break;
	}

	return spot;
}

void BoundingBox::ForwardToOwner( Event *ev ) {
	if ( owner ) {
		owner->ProcessEvent( new Event( ev ) );
	}
}

BoundingBox::BoundingBox() {
	owner = NULL;
	next = NULL;
	tagnum = -1;
}

void BoundingBox::Archive( Archiver &arc ) {
	Entity::Archive( arc );

	arc.ArchiveSafePointer( &owner );
	arc.ArchiveObjectPointer( (Class **)&next );
	arc.ArchiveInteger( &tagnum );
	arc.ArchiveString( &bbox_name );
}

void BoundingBox::UpdatePosition( void ) {
	if ( owner && ( tagnum != -1 ) ) {
		health = owner->health;
		max_health = owner->max_health;
		deadflag = owner->deadflag;
		edict->clipmask = owner->edict->clipmask & ~( CONTENTS_SOLID | CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP | CONTENTS_BODY );
		if ( edict->solid != owner->edict->solid ) {
			setSolidType( owner->edict->solid );
		}
		edict->svflags = owner->edict->svflags;
		owner->GetTag( tagnum, &origin );
		setOrigin( origin );
	}
}

void BoundingBox::RemoveFromActor( void ) {
	Actor       *act;
	BoundingBox *bbox;
	BoundingBox *prev;

	if ( owner ) {
		act = owner;
		prev = NULL;
		for ( bbox = act->boundingboxes; bbox != NULL; bbox = bbox->next ) {
			if ( bbox == this ) {
				if ( prev ) {
					prev->next = next;
				} else {
					act->boundingboxes = next;
				}
				break;
			}
			prev = bbox;
		}
	}

	owner = NULL;
	next = NULL;
	tagnum = -1;
}

void Actor::GetStateAnims( Container<const char *> *c ) {
	statemap->GetAllAnims( c );
}

MonsterStart::MonsterStart() {
	groupleader = NULL;
	groupnext = NULL;
	PostEvent( EV_MonsterStart_Setup, -5.0f );
}

void Actor::EyebeamAttack( Event *ev ) {
	if ( !eyebeam ) {
		eyebeam = new EyestaffBeam;
		eyebeam->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "tag_eye_emitter" ), qtrue, vec_zero );
		EyebeamUpdate( NULL );
		eyebeam->postattach( NULL, entnum,
			gi.Tag_NumForName( edict->s.modelindex, "tag_eye_beam" ),
			gi.Tag_NumForName( edict->s.modelindex, "tag_eye_emitter" ), EYESTAFF_ATTACKING | EYESTAFF_BEAM );
	}
}

void Actor::SetBBoxDamage( Event *ev ) {
	str          name( ev->GetString( 1 ) );
	qboolean     damage;
	BoundingBox *bbox;

	damage = (qboolean)ev->GetBoolean( 2 );
	for ( bbox = boundingboxes; bbox; bbox = bbox->next ) {
		if ( !Q_stricmp( bbox->bbox_name.c_str(), name.c_str() ) ) {
			bbox->takedamage = damage ? DAMAGE_YES : DAMAGE_NO;
			break;
		}
	}
}

int ( *vec3_equals_Vector )( vec3_t, Vector ) = &operator==;
