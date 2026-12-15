#include "server.h"

extern qshared_t	qshared;

/*
=============
SV_EmitPacketEntities

Writes a delta update of an entityState_t list to the message.
=============
*/
static void SV_EmitPacketEntities( clientSnapshot_t *from, clientSnapshot_t *to, msg_t *msg ) {
	entityState_t	*oldent, *newent;
	int		oldindex, newindex;
	int		oldnum, newnum;
	int		from_num_entities;

	// generate the delta update
	if ( !from ) {
		from_num_entities = 0;
	} else {
		from_num_entities = from->num_entities;
	}

	newent = NULL;
	oldent = NULL;
	newindex = 0;
	oldindex = 0;
	while ( newindex < to->num_entities || oldindex < from_num_entities ) {
		if ( newindex >= to->num_entities ) {
			newnum = 9999;
		} else {
			newent = &svs.snapshotEntities[(to->first_entity+newindex) % svs.numSnapshotEntities];
			newnum = newent->number;
		}

		if ( oldindex >= from_num_entities ) {
			oldnum = 9999;
		} else {
			oldent = &svs.snapshotEntities[(from->first_entity+oldindex) % svs.numSnapshotEntities];
			oldnum = oldent->number;
		}

		if ( newnum == oldnum ) {
			// delta update from old position
			// because the force parm is qfalse, this will not result
			// in any bytes being emited if the entity has not changed at all
			MSG_WriteDeltaEntity (msg, oldent, newent, qfalse );
			oldindex++;
			newindex++;
			continue;
		}

		if ( newnum < oldnum ) {
			// this is a new entity, send it from the baseline
			MSG_WriteDeltaEntity (msg, &sv.svEntities[newnum].baseline, newent, qtrue );
			newindex++;
			continue;
		}

		if ( newnum > oldnum ) {
			// the old entity isn't present in the new message
			MSG_WriteDeltaEntity (msg, oldent, NULL, qtrue );
			oldindex++;
			continue;
		}
	}

	MSG_WriteBits( msg, (MAX_GENTITIES-1), GENTITYNUM_BITS );	// end of packetentities
}


/*
==================
SV_WriteSnapshotToClient
==================
*/
static void SV_WriteSnapshotToClient( client_t *client, msg_t *msg ) {
	clientSnapshot_t	*frame, *oldframe;
	int					lastframe;
	int					i;
	int					snapFlags;

	// this is the snapshot we are creating
	frame = &client->frames[ client->netchan.outgoingSequence & PACKET_MASK ];

	// try to use a previous frame as the source for delta compressing the snapshot
	if ( client->deltaMessage <= 0 || client->state != CS_ACTIVE ) {
		// client is asking for a retransmit
		oldframe = NULL;
		lastframe = 0;
	} else if ( client->netchan.outgoingSequence - client->deltaMessage
		>= (PACKET_BACKUP - 3) ) {
		// client hasn't gotten a good message through in a long time
		Com_DPrintf ("%s: Delta request from out of date packet.\n", client->name);
		oldframe = NULL;
		lastframe = 0;
	} else {
		// we have a valid snapshot to delta from
		oldframe = &client->frames[ client->deltaMessage & PACKET_MASK ];
		lastframe = client->netchan.outgoingSequence - client->deltaMessage;

		// the snapshot's entities may still have rolled off the buffer, though
		if ( oldframe->first_entity <= svs.nextSnapshotEntities - svs.numSnapshotEntities ) {
			Com_DPrintf ("%s: Delta request from out of date entities.\n", client->name);
			oldframe = NULL;
			lastframe = 0;
		}
	}

	MSG_WriteByte (msg, svc_snapshot);

	// let the client know which reliable clientCommands we have received
	MSG_WriteLong( msg, client->lastClientCommand );

	// send over the current server time so the client can drift
	// its view of time to try to match
	MSG_WriteLong (msg, svs.time);

	if ( sv.timeResidual < 255 ) {
		MSG_WriteByte (msg, sv.timeResidual);
	} else {
		MSG_WriteByte (msg, 255);
	}

	// what we are delta'ing from
	MSG_WriteByte (msg, lastframe);

	snapFlags = svs.snapFlagServerBit;
	if ( client->rateDelayed ) {
		snapFlags |= SNAPFLAG_RATE_DELAYED;
	}
	if ( client->state != CS_ACTIVE ) {
		snapFlags |= SNAPFLAG_NOT_ACTIVE;
	}

	MSG_WriteByte (msg, snapFlags);

	// send over the areabits
	MSG_WriteByte (msg, frame->areabytes);
	MSG_WriteData (msg, frame->areabits, frame->areabytes);

	// delta encode the playerstate
	if ( oldframe ) {
		MSG_WriteDeltaPlayerstate( msg, &oldframe->ps, &frame->ps );
	} else {
		MSG_WriteDeltaPlayerstate( msg, NULL, &frame->ps );
	}

	// delta encode the entities
	SV_EmitPacketEntities (oldframe, frame, msg);

	MSG_WriteSounds( msg, client->sounds, client->number_of_sounds );

	if ( client->centerprint[0] ) {
		if ( client->locationprint ) {
			MSG_WriteByte( msg, svc_locprint );
			MSG_WriteShort( msg, client->locationprint_x );
			MSG_WriteShort( msg, client->locationprint_y );
			MSG_WriteString( msg, client->centerprint );
			client->locationprint = qfalse;
		} else {
			MSG_WriteByte( msg, svc_centerprint );
			MSG_WriteString( msg, client->centerprint );
		}
	}

	// padding for rate debugging
	if ( sv_padPackets->integer ) {
		for ( i = 0 ; i < sv_padPackets->integer ; i++ ) {
			MSG_WriteByte (msg, svc_nop);
		}
	}
}


/*
==================
SV_UpdateServerCommandsToClient

(re)send all server commands the client hasn't acknowledged yet
==================
*/
static void SV_UpdateServerCommandsToClient( client_t *client, msg_t *msg ) {
	int		i;

	// write any unacknowledged serverCommands
	for ( i = client->reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		MSG_WriteByte( msg, svc_serverCommand );
		MSG_WriteLong( msg, i );
		MSG_WriteString( msg, client->reliableCommands[ i & (MAX_RELIABLE_COMMANDS-1) ] );
	}
}

/*
=============================================================================

Build a client snapshot structure

=============================================================================
*/

#define	MAX_SNAPSHOT_ENTITIES	1024
typedef struct {
	int		numSnapshotEntities;
	int		snapshotEntities[MAX_SNAPSHOT_ENTITIES];
#ifdef ALICE_VITA
	unsigned skyCandidates[(MAX_GENTITIES + 31) / 32];
#endif
} snapshotEntityNumbers_t;

#ifdef ALICE_VITA
// Same byte stride as SV_GentityNum. The game owns a variable-sized
// record, so keep the published stride even for consecutive IDs.
static inline gentity_t *SV_SnapshotEntity( int e ) {
	return (gentity_t *)((byte *)sv.gentities + sv.gentitySize * e);
}

// Only the final sky walk runs after the complete eye walk. Its callers
// cannot relink or change inuse/NOCLIENT during snapshot construction.
// Recheck the live parent, flags, area, PVS and already-sent rules even
// for a candidate that was rejected in the eye or a recursive portal.
static inline int SV_NextSkyCandidate( const unsigned *bits, int e, int count ) {
	while ( e < count ) {
		unsigned hits = bits[e >> 5] & (~0u << (e & 31));
		if ( hits ) return (e & ~31) + __builtin_ctz( hits );
		e = (e & ~31) + 32;
	}
	return count;
}

static int SV_InSnapshotOrder( const int *ids, int count ) {
	for ( int i = 1; i < count; ++i ) {
		// Send duplicates through the original diagnostic comparator.
		if ( ids[i - 1] >= ids[i] ) return 0;
	}
	return 1;
}
#endif

/*
=======================
SV_QsortEntityNumbers
=======================
*/
static int QDECL SV_QsortEntityNumbers( const void *a, const void *b ) {
	int	*ea, *eb;

	ea = (int *)a;
	eb = (int *)b;

	if ( *ea == *eb ) {
		Com_Error( ERR_DROP, "SV_QsortEntityStates: duplicated entity" );
	}

	if ( *ea < *eb ) {
		return -1;
	}

	return 1;
}


/*
===============
SV_AddEntToSnapshot
===============
*/
static void SV_AddEntToSnapshot( svEntity_t *svEnt, gentity_t *gEnt, snapshotEntityNumbers_t *eNums, qboolean portal, qboolean sky ) {
	// if we have already added this entity to this snapshot, don't add again
	if ( svEnt->snapshotCounter == sv.snapshotCounter ) {
		gEnt->s.renderfx = ( gEnt->s.renderfx & ~RF_PORTALENTITY ) | RF_DUALENTITY;
		return;
	}
	svEnt->snapshotCounter = sv.snapshotCounter;

	// if we are full, silently discard entities
	if ( eNums->numSnapshotEntities == MAX_SNAPSHOT_ENTITIES ) {
		return;
	}

	gEnt->s.renderfx &= ~( RF_PORTALENTITY | RF_DUALENTITY | RF_SKYENTITY );
	if ( portal ) {
		gEnt->s.renderfx |= RF_PORTALENTITY;
	} else if ( sky ) {
		gEnt->s.renderfx |= RF_SKYENTITY;
	}

	eNums->snapshotEntities[ eNums->numSnapshotEntities ] = gEnt->s.number;
	eNums->numSnapshotEntities++;
}

/*
===============
SV_AddEntitiesVisibleFromPoint
===============
*/
static void SV_AddEntitiesVisibleFromPoint( vec3_t origin, clientSnapshot_t *frame,
									snapshotEntityNumbers_t *eNums, svEntity_t *portal, qboolean sky ) {
	int		e, i;
	gentity_t *ent, *parent, *skyent;
	svEntity_t	*svEnt, *pvsEnt, *svParent;
	int		l;
	int		clientarea, clientcluster;
	int		leafnum;
	byte	*clientpvs;
	byte	*camerapvs;
	byte	*viewpvs;
	byte	*bitvector;

	skyent = NULL;

	// during an error shutdown message we may need to transmit
	// the shutdown message after the server has shutdown, so
	// specfically check for it
	if ( !sv.state ) {
		return;
	}

	leafnum = CM_PointLeafnum (origin);
	clientarea = CM_LeafArea (leafnum);
	clientcluster = CM_LeafCluster (leafnum);

	// calculate the visible areas
	frame->areabytes = CM_WriteAreaBits( frame->areabits, clientarea );

	clientpvs = CM_ClusterPVS (clientcluster);

	camerapvs = clientpvs;
	if ( !portal && !sky && !( frame->ps.pm_flags & PMF_CAMERA_VIEW ) ) {
		l = CM_LeafCluster( CM_PointLeafnum( qshared.cameraOrigin ) );
		if ( l != -1 ) {
			camerapvs = CM_ClusterPVS( l );
		}
	}

	for ( e = 0 ; e < sv.num_entities ; e++ ) {
#ifdef ALICE_VITA
		if ( sky && sv.num_entities <= MAX_GENTITIES ) {
			e = SV_NextSkyCandidate( eNums->skyCandidates, e, sv.num_entities );
			if ( e >= sv.num_entities ) break;
		} else if ( e < sv.num_entities - 3 ) {
			gentity_t *ahead = SV_SnapshotEntity( e + 3 );
			__builtin_prefetch( &ahead->inuse, 0, 1 );
			__builtin_prefetch( &ahead->s.number, 0, 1 );
		}
		ent = SV_SnapshotEntity( e );
#else
		ent = SV_GentityNum(e);
#endif

		if ( !ent->inuse ) {
			continue;
		}

		if (ent->s.number != e) {
			Com_DPrintf ("FIXING ENT->S.NUMBER!!!\n");
			ent->s.number = e;
		}

		ent->svflags |= SVF_SENT;

		// never send entities that aren't linked in
		if ( !ent->linked ) {
			continue;
		}

		// entities can be flagged to explicitly not be sent to the client
		if ( ent->svflags & SVF_NOCLIENT ) {
			continue;
		}

#ifdef ALICE_VITA
		if ( !portal && !sky && sv.skyportal && e < MAX_GENTITIES )
			eNums->skyCandidates[e >> 5] |= 1u << (e & 31);
#endif
		if ( ent->s.parent != ENTITYNUM_NONE ) {
			parent = SV_GentityNum( ent->s.parent );
		} else if ( ent->s.bindparent != ENTITYNUM_NONE ) {
			parent = SV_GentityNum( ent->s.bindparent );
		} else {
			parent = NULL;
		}

		if ( parent ) {
			if ( parent->svflags & SVF_NOCLIENT ) {
				continue;
			}
			if ( parent->s.renderfx & RF_DONTDRAW ) {
				continue;
			}
			if ( ent->s.parent == ENTITYNUM_NONE ) {
				parent = NULL;
			}
		}

#ifdef ALICE_VITA
		// The loop repaired ent->s.number above. Retain the checked
		// helper for out-of-range values and all parent lookups.
		svEnt = (unsigned)e < MAX_GENTITIES ? &sv.svEntities[e] : SV_SvEntityForGentity( ent );
#else
		svEnt = SV_SvEntityForGentity( ent );
#endif

		if ( ent->s.renderfx & RF_SKYORIGIN ) {
			if ( sv.skyportal && !sky && !portal ) {
				if ( skyent ) {
					Com_Error( ERR_DROP, "SV_AddEntitiesVisibleFromPoint: duplicate sky origin" );
				}
				skyent = ent;
				SV_AddEntToSnapshot( svEnt, ent, eNums, qfalse, qfalse );
			}
			continue;
		}

		// broadcast entities are always sent
		if ( ( ent->svflags & SVF_BROADCAST ) || ( ent->svflags & SVF_SENDONCE ) ) {
			SV_AddEntToSnapshot( svEnt, ent, eNums, ( qboolean )portal, sky );
			continue;
		}

		if ( parent ) {
			svParent = SV_SvEntityForGentity( parent );
			if ( svParent->snapshotCounter == sv.snapshotCounter ) {
				SV_AddEntToSnapshot( svEnt, ent, eNums, ( qboolean )portal, sky );
				continue;
			}
			pvsEnt = svParent;
		} else {
			pvsEnt = svEnt;
		}

		if ( !( ent->svflags & SVF_SENDPVS ) && !ent->s.modelindex && !ent->s.loopSound ) {
			continue;
		}

		if ( ent->s.loopSound && ent->s.loopSoundMinDist == LEVEL_WIDE_MIN_DIST ) {
			SV_AddEntToSnapshot( svEnt, ent, eNums, ( qboolean )portal, sky );
			continue;
		}

		// ignore if not touching a PV leaf
		// check area
		if ( !CM_AreasConnected( clientarea, pvsEnt->areanum ) ) {
			// doors can legally straddle two areas, so
			// we may need to check another one
			if ( !CM_AreasConnected( clientarea, pvsEnt->areanum2 ) ) {
				continue;		// blocked by a door
			}
		}

		if ( sv.farplane ) {
			vec3_t	delta;
			float	dist;

			if ( parent ) {
				VectorSubtract( parent->centroid, origin, delta );
				dist = VectorLength( delta ) - parent->radius;
			} else {
				VectorSubtract( ent->centroid, origin, delta );
				dist = VectorLength( delta ) - ent->radius;
			}
			if ( dist > sv.farplane ) {
				continue;
			}
		}

		bitvector = clientpvs;
		viewpvs = ( ent->s.loopSound && !ent->s.modelindex ) ? clientpvs : camerapvs;

		// check individual leafs
		l = 0;
		for ( i=0 ; i < pvsEnt->numClusters ; i++ ) {
			l = pvsEnt->clusternums[i];
			if ( ( bitvector[l >> 3] | viewpvs[l >> 3] ) & (1 << (l&7) ) ) {
				break;
			}
		}

		// if we haven't found it to be visible,
		// check overflow clusters that coudln't be stored
		if ( i == pvsEnt->numClusters ) {
			if ( pvsEnt->lastCluster ) {
				for ( ; l <= svEnt->lastCluster ; l++ ) {
					if ( ( bitvector[l >> 3] | viewpvs[l >> 3] ) & (1 << (l&7) ) ) {
						break;
					}
				}
				if ( l == pvsEnt->lastCluster ) {
					continue;	// not visible
				}
			} else {
				continue;
			}
		}

		// don't double add an entity through portals
		if ( svEnt->snapshotCounter == sv.snapshotCounter ) {
			ent->s.renderfx = ( ent->s.renderfx & ~RF_PORTALENTITY ) | RF_DUALENTITY;
			continue;
		}

		// add it
		SV_AddEntToSnapshot( svEnt, ent, eNums, ( qboolean )portal, sky );

		// if its a portal entity, add everything visible from its camera position
		if ( ent->svflags & SVF_PORTAL ) {
			if ( svEnt != portal ) {
				SV_AddEntitiesVisibleFromPoint( ent->s.origin2, frame, eNums, svEnt, qfalse );
			}
		}
	}

	if ( !sky && skyent && !portal ) {
		SV_AddEntitiesVisibleFromPoint( skyent->s.origin, frame, eNums, NULL, qtrue );
	}
}

/*
=============
SV_BuildClientSnapshot

Decides which entities are going to be visible to the client, and
copies off the playerstate and areabits.

This properly handles multiple recursive portals, but the render
currently doesn't.

For viewing through other player's eyes, clent can be something other than client->gentity
=============
*/
static void SV_BuildClientSnapshot( client_t *client ) {
	vec3_t						org;
	clientSnapshot_t			*frame;
	snapshotEntityNumbers_t		entityNumbers;
	int							i;
	gentity_t					*ent;
	entityState_t				*state;
	svEntity_t					*svEnt;
	gentity_t					*clent;
	playerState_t				*ps;

	// bump the counter used to prevent double adding
	sv.snapshotCounter++;

	// this is the frame we are creating
	frame = &client->frames[ client->netchan.outgoingSequence & PACKET_MASK ];

	// clear everything in this snapshot
	entityNumbers.numSnapshotEntities = 0;
#ifdef ALICE_VITA
	if ( sv.skyportal ) memset( entityNumbers.skyCandidates, 0, sizeof(entityNumbers.skyCandidates) );
#endif
	memset( frame->areabits, 0, sizeof( frame->areabits ) );

	if ( !client->gentity || client->state == CS_ZOMBIE ) {
		return;
	}

	// grab the current playerState_t
	ps = SV_GameClientNum( client - svs.clients );
	frame->ps = *ps;

	// find the client's viewpoint
	if ( ps->pm_flags & PMF_CAMERA_VIEW ) {
		VectorCopy( ps->camera_origin, org );
	} else {
		VectorCopy( ps->origin, org );
		org[2] += ps->viewheight;
	}

	clent = SV_GentityNum( client - svs.clients );
	svEnt = SV_SvEntityForGentity( clent );
	SV_AddEntToSnapshot( svEnt, clent, &entityNumbers, qfalse, qfalse );

	// add all the entities directly visible to the eye, which
	// may include portal entities that merge other viewpoints
	SV_AddEntitiesVisibleFromPoint( org, frame, &entityNumbers, NULL, qfalse );

	// if there were portals visible, there may be out of order entities
	// in the list which will need to be resorted for the delta compression
	// to work correctly.  This also catches the error condition
	// of an entity being included twice.
#ifdef ALICE_VITA
	if ( !SV_InSnapshotOrder( entityNumbers.snapshotEntities, entityNumbers.numSnapshotEntities ) )
#endif
		qsort( entityNumbers.snapshotEntities, entityNumbers.numSnapshotEntities,
			sizeof( entityNumbers.snapshotEntities[0] ), SV_QsortEntityNumbers );

	// now that all viewpoint's areabits have been OR'd together, invert
	// all of them to make it a mask vector, which is what the renderer wants
	for ( i = 0 ; i < MAX_MAP_AREA_BYTES/4 ; i++ ) {
		((int *)frame->areabits)[i] = ((int *)frame->areabits)[i] ^ -1;
	}

	// copy the entity states out
	frame->num_entities = 0;
	frame->first_entity = svs.nextSnapshotEntities;
#ifdef ALICE_VITA
	int slot = entityNumbers.numSnapshotEntities ? svs.nextSnapshotEntities % svs.numSnapshotEntities : 0;
#endif
	for ( i = 0 ; i < entityNumbers.numSnapshotEntities ; i++ ) {
#ifdef ALICE_VITA
		ent = SV_SnapshotEntity( entityNumbers.snapshotEntities[i] );
		state = &svs.snapshotEntities[slot];
		if ( ++slot == svs.numSnapshotEntities ) slot = 0;
#else
		ent = SV_GentityNum(entityNumbers.snapshotEntities[i]);
		state = &svs.snapshotEntities[svs.nextSnapshotEntities % svs.numSnapshotEntities];
#endif
		*state = ent->s;
		svs.nextSnapshotEntities++;
		frame->num_entities++;
	}
}


/*
====================
SV_RateMsec

Return the number of msec a given size message is supposed
to take to clear, based on the current rate
====================
*/
#define	HEADER_RATE_BYTES	48		// include our header, IP header, and some overhead
static int SV_RateMsec( client_t *client, int messageSize ) {
	int		rate;
	int		rateMsec;

	// individual messages will never be larger than fragment size
	if ( messageSize > 1500 ) {
		messageSize = 1500;
	}
	rate = client->rate;
	if ( sv_maxRate->integer ) {
		if ( sv_maxRate->integer < 1000 ) {
			Cvar_Set( "sv_MaxRate", "1000" );
		}
		if ( sv_maxRate->integer < rate ) {
			rate = sv_maxRate->integer;
		}
	}
	rateMsec = ( messageSize + HEADER_RATE_BYTES ) * 1000 / rate;

	return rateMsec;
}

/*
=======================
SV_SendMessageToClient

Called by SV_SendClientSnapshot and SV_SendClientGameState
=======================
*/
void SV_SendMessageToClient( msg_t *msg, client_t *client ) {
	int			rateMsec;

	// record information about the message
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSize = msg->cursize;
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageSent = svs.time;
	client->frames[client->netchan.outgoingSequence & PACKET_MASK].messageAcked = -1;

	// send the datagram
	Netchan_Transmit( &client->netchan, msg->cursize, msg->data );

	// set nextSnapshotTime based on rate and requested number of updates

	// local clients get snapshots every frame
	if ( client->netchan.remoteAddress.type == NA_LOOPBACK ) {
		if ( client->state == CS_ACTIVE ) {
			client->nextSnapshotTime = svs.time + 1000 / sv_fps->integer;
		}
		return;
	}

	// normal rate / snapshotMsec calculation
	rateMsec = SV_RateMsec( client, msg->cursize );

	if ( rateMsec < client->snapshotMsec ) {
		// never send more packets than this, no matter what the rate is at
		rateMsec = client->snapshotMsec;
		client->rateDelayed = qfalse;
	} else {
		client->rateDelayed = qtrue;
	}

	client->nextSnapshotTime = svs.time + rateMsec;

	// don't pile up empty snapshots while connecting
	if ( client->state != CS_ACTIVE ) {
		// a gigantic connection message may have already put the nextSnapshotTime
		// more than a second away, so don't shorten it
		if ( client->nextSnapshotTime < svs.time + 1000 ) {
			client->nextSnapshotTime = svs.time + 1000;
		}
	}
}


/*
=======================
SV_SendClientSnapshot

Also called by SV_FinalMessage

=======================
*/
void SV_SendClientSnapshot( client_t *client ) {
	byte		msg_buf[MAX_MSGLEN];
	msg_t		msg;

	// build the snapshot
	SV_BuildClientSnapshot( client );

	// bots need to have their snapshots build, but
	// the query them directly without needing to be sent
	if ( client->gentity && client->gentity->svflags & SVF_BOT ) {
		return;
	}

	MSG_Init (&msg, msg_buf, sizeof(msg_buf));
	msg.allowoverflow = qtrue;

	// (re)send any reliable server commands
	SV_UpdateServerCommandsToClient( client, &msg );

	// send over all the relevant entityState_t
	// and the playerState_t
	SV_WriteSnapshotToClient( client, &msg );

	SV_ClearSounds( client );
	client->centerprint[0] = 0;

	// check for overflow
	if ( msg.overflowed ) {
		Com_Printf ("WARNING: msg overflowed for %s\n", client->name);
		MSG_Clear (&msg);
	}

	SV_SendMessageToClient( &msg, client );
}


/*
=======================
SV_SendClientMessages
=======================
*/
void SV_SendClientMessages( void ) {
	int			i;
	client_t	*c;

	// send a message to each connected client
	for (i=0, c = svs.clients ; i < sv_maxclients->integer ; i++, c++) {
		if ( c->state != CS_ACTIVE ) {
			continue;		// not connected
		}
		if ( svs.time < c->nextSnapshotTime ) {
			continue;		// not time yet
		}

		// generate and send a new message
		SV_SendClientSnapshot( c );
	}
}

void SV_Sound( vec3_t *org, int entnum, int channel, const char *sound_name, float volume, float min_dist ) {
	int				i;
	client_t		*cl;
	server_sound_t	*sound;

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state >= CS_PRIMED && cl->number_of_sounds < MAX_SERVER_SOUNDS ) {
			sound = &cl->sounds[ cl->number_of_sounds ];
			sound->stop_flag = qfalse;
			sound->entity_number = entnum;
			if ( org ) {
				VectorCopy( *org, sound->origin );
			} else {
				VectorSet( sound->origin, 0, 0, 0 );
			}
			sound->channel = channel;
			sound->sound_index = SV_SoundIndex( sound_name );
			sound->volume = volume;
			sound->min_dist = min_dist;
			cl->number_of_sounds++;
		}
	}
}

void SV_ClearSounds( client_t *client ) {
	client->number_of_sounds = 0;
}

void SV_StopSound( int entnum, int channel ) {
	int				i;
	client_t		*cl;
	server_sound_t	*sound;

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state >= CS_PRIMED && cl->number_of_sounds < MAX_SERVER_SOUNDS ) {
			sound = &cl->sounds[ cl->number_of_sounds ];
			sound->stop_flag = qtrue;
			sound->entity_number = entnum;
			sound->channel = channel;
			cl->number_of_sounds++;
		}
	}
}
