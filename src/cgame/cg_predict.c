//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// this file generates cg.predicted_player_state by either
// interpolating between snapshots from the server or locally predicting
// ahead the client's movement. It also handles local physics interaction,
// like fragments bouncing off walls

#include "cg_local.h"
#ifdef ALICE_VITA
#include "../qcommon/vita_lens.h"
#endif

static pmove_t cg_pmove;

static int        cg_numSolidEntities;
static centity_t *cg_solidEntities[MAX_ENTITIES_IN_SNAPSHOT];
#ifdef ALICE_VITA
// The packed value is the whole definition of a temporary body. It can
// change between snapshots, even while the centity address stays fixed.
static struct {
	int packed, valid;
	vec3_t mins, maxs;
} cg_boxes[MAX_ENTITIES_IN_SNAPSHOT];

// CG_BuildSolidList can use nextSnap before currentState is installed.
// Select the inline models after CG_ProcessSnapshots, using the very
// currentState.solid that shadow, target and contents queries test.
// Preserve order and duplicates. Never cache pose or model bounds here.
static int cg_effectCount = -1;
static centity_t *cg_effectSolids[MAX_ENTITIES_IN_SNAPSHOT];

void CG_EffectSolidList( int enable ) {
	cg_effectCount = -1;
	if ( !enable || cg_numSolidEntities < 4 ) return;
	int n = 0;
	for ( int i = 0; i < cg_numSolidEntities; ++i ) {
		centity_t *cent = cg_solidEntities[i];
		if ( cent->currentState.solid == SOLID_BMODEL )
			cg_effectSolids[n++] = cent;
	}
	cg_effectCount = n;
}

static inline centity_t **CG_EffectSolids( int *count ) {
	if ( cg_effectCount < 0 ) return cg_solidEntities;
#ifdef ALICE_VITA_VERIFY_EFFECT_SOLIDS
	static unsigned calls, visited, selected;
	int k = 0;
	for ( int i = 0; i < cg_numSolidEntities; ++i ) {
		centity_t *cent = cg_solidEntities[i];
		if ( cent->currentState.solid == SOLID_BMODEL &&
		     ( k >= cg_effectCount || cg_effectSolids[k++] != cent ) )
			cgi.Error( ERR_DROP, "Effect solids changed during submission" );
	}
	if ( k != cg_effectCount )
		cgi.Error( ERR_DROP, "Effect solid count changed during submission" );
	visited += cg_numSolidEntities;
	selected += k;
	if ( !(++calls & 2047u) )
		cgi.Printf( "SOLID PROOF: queries=%u full=%u inline=%u\n", calls, visited, selected );
#endif
	*count = cg_effectCount;
	return cg_effectSolids;
}

// CM_InlineModel validates an index and returns that exact index.
// During this pass cgs.numInlineModels is the bound from CM_NumInlineModels.
// Let the engine report invalid indices at the original call sites.
static inline clipHandle_t CG_EffectHandle( int index ) {
	if ( cg_effectCount >= 0 && (unsigned)index < (unsigned)cgs.numInlineModels ) {
#ifdef ALICE_VITA_VERIFY_EFFECT_SOLIDS
		if ( cgi.CM_InlineModel( index ) != index )
			cgi.Error( ERR_DROP, "Effect inline model index changed" );
#endif
		return index;
	}
	return cgi.CM_InlineModel( index );
}
#endif
static int        cg_numTriggerEntities;
//static	centity_t	*cg_triggerEntities[MAX_ENTITIES_IN_SNAPSHOT];

/*
====================
CG_BuildSolidList

When a new cg.snap has been set, this function builds a sublist
of the entities that are actually solid, to make for more
efficient collision detection
====================
*/
void CG_BuildSolidList( void ) {
	int            i;
	centity_t     *cent;
	snapshot_t    *snap;
	entityState_t *ent;

	cg_numSolidEntities = 0;
#ifdef ALICE_VITA
	cg_effectCount = -1;
#endif

	if ( cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport && !cg.nextFrameCameraCut ) {
		snap = cg.nextSnap;
	} else {
		snap = cg.snap;
	}

	for ( i = 0; i < snap->numEntities; i++ ) {
		cent = &cg_entities[snap->entities[i].number];
		ent = &snap->entities[i];

		if ( ent->eType == ET_ITEM || ent->eType == ET_PUSH_TRIGGER || ent->eType == ET_TELEPORT_TRIGGER ) {
			/*
			cg_triggerEntities[cg_numTriggerEntities] = cent;
			cg_numTriggerEntities++;
			*/
			continue;
		}

		if ( ent->solid ) {
			cg_solidEntities[cg_numSolidEntities] = cent;
			cg_numSolidEntities++;
			continue;
		}
	}
}

#ifdef ALICE_VITA
// Prepare the translation-only part of CM_TransformedBoxTrace once per
// query. Match its subtraction order, including the 1-unit guard. For a
// cylinder the unrotated Y half-size must also cover the capsule radius.
typedef struct { vec3_t low, high, half; } bodySweep_t;
static int CG_BodySweep( bodySweep_t *s, const vec3_t start, const vec3_t end,
                         const vec3_t mins, const vec3_t maxs, qboolean cylinder ) {
	for ( int i = 0; i < 3; ++i ) {
		float lo = mins ? mins[i] : 0;
		float hi = maxs ? maxs[i] : 0;
		float offset = (lo + hi) * 0.5f;
		float half = hi - offset;
		if ( !(half >= 0 && half <= 65536 && half == -(lo - offset)) ) return 0;
		s->half[i] = half;
		s->low[i] = (start[i] < end[i] ? start[i] : end[i]) + offset;
		s->high[i] = (start[i] < end[i] ? end[i] : start[i]) + offset;
	}
	if ( cylinder ) {
		float radius = s->half[0] < s->half[2] ? s->half[0] : s->half[2];
		if ( radius > s->half[1] ) s->half[1] = radius;
		float cap = radius + (s->half[2] - radius);
		if ( cap > s->half[2] ) s->half[2] = cap;
	}
	return 1;
}

static inline int CG_MissesAxis( const bodySweep_t *s, const vec3_t origin,
                                 const vec3_t mins, const vec3_t maxs, int i ) {
	return s->high[i] - origin[i] < mins[i] - s->half[i] - 1 ||
	       s->low[i] - origin[i] > maxs[i] + s->half[i] + 1;
}

static int CG_MissesBounds( const bodySweep_t *s, const vec3_t origin,
                            const vec3_t mins, const vec3_t maxs ) {
	for ( int i = 0; i < 3; ++i )
		if ( CG_MissesAxis( s, origin, mins, maxs, i ) ) return 1;
	return 0;
}

// Require simultaneous separation for brushes (CM_TransformedBoxTrace),
// facet sweeps (CM_VitaMissesPatch), and positions. Keep the two distinct
// float evaluation orders. A larger Pmove window is conservative as well.
static inline int CG_OutsidePatchAxis( float a, float b, float extent, float lo, float hi ) {
	if ( !( a >= -131072.f && b <= 131072.f && a <= b ) ) return 0;
	return ( b < lo - extent - 1 && b < lo - (extent + 1) && b + extent < lo ) ||
	       ( a > hi + extent + 1 && a > hi + (extent + 1) && a - extent > hi );
}

// Project the entire translated sweep into model space. On each row
// choose the lower and upper corners by coefficient sign, then retain
// CM_TransformedBoxTrace's DotProduct order. This also covers the Pmove
// window, which can span many shorter sweeps with different end points.
// Only the pure AngleVectors result is reused, keyed on all input bits.
static int CG_OutsideRotated( int model, const bodySweep_t *s, const vec3_t origin,
                              const vec3_t angles, int tested ) {
	typedef struct { int valid; vec3_t angles, rows[3]; } clipBasis_t;
	static clipBasis_t cache[32];
	clipBasis_t *basis = cache + ( model & 31 );
	vec3_t low, high;
	VectorSubtract( s->low, origin, low );
	VectorSubtract( s->high, origin, high );
	if ( !basis->valid || memcmp( basis->angles, angles, sizeof(vec3_t) ) ) {
		AngleVectors( angles, basis->rows[0], basis->rows[1], basis->rows[2] );
		VectorCopy( angles, basis->angles );
		basis->valid = 1;
	}
	for ( int i = 0; i < 3; ++i ) {
		if ( i == tested ) continue;
		const float *row = basis->rows[i];
		vec3_t a, b;
		for ( int k = 0; k < 3; ++k ) {
			a[k] = row[k] < 0 ? high[k] : low[k];
			b[k] = row[k] < 0 ? low[k] : high[k];
		}
		float lo = DotProduct( a, row );
		float hi = DotProduct( b, row );
		float extent = s->half[i];
		// CM keeps the unrotated box. Its optional capsule instead has
		// reach r + abs((halfZ-r)*row.z), r <= halfZ and r <= half[i].
		// Cover both, without assuming the row rounded to unit length.
		if ( row[2] != 0 ) {
			if ( !( fabsf( row[2] ) <= 1.5f ) ) continue;
			float cap = 2 * s->half[2];
			if ( cap > extent ) extent = cap;
			if ( extent > 65536.f ) continue;
		}
		if ( CG_OutsidePatchAxis( lo, hi, extent, cgs.inlineClips[model].mins[i],
		                          cgs.inlineClips[model].maxs[i] ) ) return 1;
	}
	return 0;
}

// Clip handles for inline BSP models are their model indices. Never use
// a cached pose. Queries run both before and after entity interpolation.
static int CG_InlineMiss( int model, int mask, const bodySweep_t *s,
                          const vec3_t origin, const vec3_t angles ) {
	if ( model <= 0 || model >= cgs.numInlineModels || !cgs.inlineClips[model].valid )
		return 0;
	if ( !(mask & cgs.inlineClips[model].contents) ) return 1;
	if ( !s ) return 0;

	// AngleVectors leaves exactly one coordinate unchanged on a single-axis
	// rotation. This is also true of the capsule offset on that coordinate.
	// Test that row first. On combined rotations project all rows.
	int axis;
	if ( angles[PITCH] ) {
		if ( !isfinite( angles[PITCH] ) || !isfinite( angles[YAW] ) || !isfinite( angles[ROLL] ) ) return 0;
		if ( angles[YAW] || angles[ROLL] ) return CG_OutsideRotated( model, s, origin, angles, -1 );
		axis = 1;
	} else if ( angles[YAW] ) {
		if ( !isfinite( angles[YAW] ) || !isfinite( angles[ROLL] ) ) return 0;
		if ( angles[ROLL] ) return CG_OutsideRotated( model, s, origin, angles, -1 );
		axis = 2;
	} else if ( angles[ROLL] ) {
		if ( !isfinite( angles[ROLL] ) ) return 0;
		axis = 0;
	} else {
		if ( cgs.inlineClips[model].valid == 2 ) {
			for ( int k = 0; k < 3; ++k )
				if ( CG_OutsidePatchAxis( s->low[k] - origin[k], s->high[k] - origin[k], s->half[k],
				         cgs.inlineClips[model].mins[k], cgs.inlineClips[model].maxs[k] ) ) return 1;
			return 0;
		}
		return CG_MissesBounds( s, origin, cgs.inlineClips[model].mins, cgs.inlineClips[model].maxs );
	}
	int miss = cgs.inlineClips[model].valid == 2 ?
		CG_OutsidePatchAxis( s->low[axis] - origin[axis], s->high[axis] - origin[axis], s->half[axis],
				cgs.inlineClips[model].mins[axis], cgs.inlineClips[model].maxs[axis] ) :
		CG_MissesAxis( s, origin, cgs.inlineClips[model].mins, cgs.inlineClips[model].maxs, axis );
	if ( !miss ) miss = CG_OutsideRotated( model, s, origin, angles, axis );
#ifdef ALICE_VITA_VERIFY_TRACES
	static unsigned probes, removed;
	removed += miss;
	if ( !( ++probes & 8191u ) )
		cgi.Printf( "AXIS PROOF: probes=%u removed=%u\n", probes, removed );
#endif
	return miss;
}

static int CG_InlineContents( const vec3_t point, int model, const entityState_t *ent, int mask ) {
	bodySweep_t s;
	VectorCopy( point, s.low );
	VectorCopy( point, s.high );
	VectorClear( s.half );
	if ( CG_InlineMiss( model, mask, &s, ent->origin, ent->angles ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
		if ( cgi.CM_TransformedPointContents( point, model, ent->origin, ent->angles ) & mask )
			cgi.Error( ERR_DROP, "Contents missed model %d", model );
#endif
		return 0;
	}
	return cgi.CM_TransformedPointContents( point, model, ent->origin, ent->angles ) & mask;
}

static inline void CG_PackedBounds( int i, int solid ) {
	if ( !cg_boxes[i].valid || cg_boxes[i].packed != solid ) {
		IntegerToBoundingBox( solid, cg_boxes[i].mins, cg_boxes[i].maxs );
		cg_boxes[i].packed = solid;
		cg_boxes[i].valid = 1;
	}
}

// A single Pmove can test the same surroundings many times, e.g. for
// step and floor probes. Keep all solids that might intersect any sweep
// in a larger volume. Never filter by skipNumber: a retry can change it.
typedef struct {
	bodySweep_t outer;
	int mask, count;
	int indices[MAX_ENTITIES_IN_SNAPSHOT];
} moveWindow_t;
static moveWindow_t cg_moveWindow;
// Private to this TU. CG_Trace still handles world contact and all other
// callers retain the full list, except inline-only effect queries.
enum { CG_CLIP_PMOVE = CLIP_ENTITIES | 4 };

static int CG_MoveCovered( const bodySweep_t *outer, const bodySweep_t *s ) {
	for ( int i = 0; i < 3; ++i ) {
		// In CG_MissesAxis the left side is monotone in low/high, the
		// right side in half. Do not combine bounds or reorder arithmetic.
		if ( !( s->low[i] >= outer->low[i] && s->high[i] <= outer->high[i] &&
		        s->half[i] <= outer->half[i] ) ) return 0;
	}
	return 1;
}

static void CG_MoveCandidates( moveWindow_t *w, const bodySweep_t *s, int mask ) {
	// Padding affects only how often we fall back to the full list.
	for ( int i = 0; i < 3; ++i ) {
		w->outer.low[i] = s->low[i] - 48;
		w->outer.high[i] = s->high[i] + 48;
		w->outer.half[i] = s->half[i] < 48 ? 48 : s->half[i];
	}
	w->mask = mask;
	w->count = 0;
	for ( int i = 0; i < cg_numSolidEntities; ++i ) {
		const centity_t *cent = cg_solidEntities[i];
		const entityState_t *ent = &cent->currentState;
		if ( ent->solid == SOLID_BMODEL ) {
			if ( CG_InlineMiss( ent->modelindex, mask, &w->outer,
			                    cent->lerpOrigin, cent->lerpAngles ) ) continue;
		} else {
			CG_PackedBounds( i, ent->solid );
			if ( CG_MissesBounds( &w->outer, cent->lerpOrigin, cg_boxes[i].mins, cg_boxes[i].maxs ) ) continue;
		}
		w->indices[w->count++] = i;
	}
}
#endif

/*
====================
CG_ClipMoveToEntities

====================
*/
static void CG_ClipMoveToEntities( const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, int mask, trace_t *tr, qboolean cylinder, int cliptoentities ) {
	int            i;
	trace_t        trace;
	entityState_t *ent;
	clipHandle_t   cmodel;
#ifndef ALICE_VITA
	vec3_t         bmins, bmaxs;
#else
	bodySweep_t    sweep;
	int            prepared = -1;
#endif
	vec3_t         origin, angles;
	centity_t     *cent;

#ifdef ALICE_VITA
	int count = cg_numSolidEntities;
	const int *indices = NULL;
	centity_t **solids = cg_solidEntities;
	if ( cliptoentities & CLIP_BMODELS_ONLY ) solids = CG_EffectSolids( &count );
	if ( cliptoentities == CG_CLIP_PMOVE && count >= 4 ) {
		moveWindow_t *w = &cg_moveWindow;
		prepared = CG_BodySweep( &sweep, start, end, mins, maxs, cylinder );
		if ( prepared ) {
			if ( w->count < 0 ) CG_MoveCandidates( w, &sweep, mask );
			if ( mask == w->mask && CG_MoveCovered( &w->outer, &sweep ) ) {
				count = w->count;
				indices = w->indices;
			}
		}
	}
	for ( int j = 0; j < count; ++j ) {
		i = indices ? indices[j] : j;
		cent = solids[i];
#else
	for ( i = 0; i < cg_numSolidEntities; i++ ) {
		cent = cg_solidEntities[i];
#endif
		ent = &cent->currentState;

		if ( ent->number == skipNumber )
			continue;

		if ( ent->solid == SOLID_BMODEL ) {
			// special value for bmodel
#ifdef ALICE_VITA
			cmodel = CG_EffectHandle( ent->modelindex );
#else
			cmodel = cgi.CM_InlineModel( ent->modelindex );
#endif
			if ( !cmodel )
				continue;
#ifdef ALICE_VITA
			if ( prepared < 0 ) prepared = CG_BodySweep( &sweep, start, end, mins, maxs, cylinder );
			if ( CG_InlineMiss( cmodel, mask, prepared ? &sweep : NULL, cent->lerpOrigin, cent->lerpAngles ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
				static unsigned skipped;
				cgi.CM_TransformedBoxTrace( &trace, start, end, mins, maxs, cmodel, mask,
				                            cent->lerpOrigin, cent->lerpAngles, cylinder );
				if ( trace.allsolid || trace.startsolid || trace.fraction != 1 || trace.contents )
					cgi.Error( ERR_DROP, "Inline sweep missed model %d", cmodel );
				++skipped;
				if ( skipped >= 4096 && !(skipped & (skipped - 1)) )
					cgi.Printf( "INLINE PROOF: misses=%u\n", skipped );
#endif
				continue;
			}
#endif
			VectorCopy( cent->lerpAngles, angles );
			VectorCopy( cent->lerpOrigin, origin );
		} else {
			if ( cliptoentities & CLIP_BMODELS_ONLY )
				continue;
#ifdef ALICE_VITA
			CG_PackedBounds( i, ent->solid );
			if ( prepared < 0 ) prepared = CG_BodySweep( &sweep, start, end, mins, maxs, cylinder );
			if ( prepared && CG_MissesBounds( &sweep, cent->lerpOrigin, cg_boxes[i].mins, cg_boxes[i].maxs ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
				static unsigned skipped;
				cmodel = cgi.CM_TempBoxModel( cg_boxes[i].mins, cg_boxes[i].maxs, CONTENTS_BODY );
				cgi.CM_TransformedBoxTrace( &trace, start, end, mins, maxs, cmodel, mask, cent->lerpOrigin, vec3_origin, cylinder );
				if ( trace.allsolid || trace.startsolid || trace.fraction != 1 || trace.contents )
					cgi.Error( ERR_DROP, "Body sweep missed entity %d", ent->number );
				++skipped;
				if ( skipped >= 4096 && !(skipped & (skipped - 1)) )
					cgi.Printf( "BODY PROOF: misses=%u\n", skipped );
#endif
				continue;
			}
			cmodel = cgi.CM_TempBoxModel( cg_boxes[i].mins, cg_boxes[i].maxs, CONTENTS_BODY );
#else
			IntegerToBoundingBox( ent->solid, bmins, bmaxs );
			cmodel = cgi.CM_TempBoxModel( bmins, bmaxs, CONTENTS_BODY ); //CONTENTS_SOLID | CONTENTS_BODY );
#endif
			VectorCopy( vec3_origin, angles );
			VectorCopy( cent->lerpOrigin, origin );
		}

		cgi.CM_TransformedBoxTrace( &trace, start, end, mins, maxs, cmodel, mask, origin, angles, cylinder );

		if ( trace.allsolid || trace.fraction < tr->fraction ) {
			trace.entityNum = ent->number;
			*tr = trace;
#ifdef ALICE_VITA
			if ( cliptoentities == VITA_CLIP_LENS && trace.fraction < 1.0f )
				return;
#endif
		} else if ( trace.startsolid ) {
			tr->startsolid = qtrue;
		}
	}
}

void CG_ShowTrace( trace_t *trace, int passent, const char *reason ) {
	char text[1024];

	assert( reason );
	assert( trace );

	sprintf( text, "%0.2f : Pass (%d) Frac %f Hit (%d): '%s'\n",
		(float)cg.time / 1000.0f, passent, trace->fraction, trace->entityNum, reason ? reason : "" );

	if ( cg_traceinfo->integer == 3 ) {
		cgi.DebugPrintf( text );
	} else {
		cgi.DPrintf( text );
	}
}

/*
================
CG_Trace
================
*/
void CG_Trace( trace_t *result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, int mask, qboolean cylinder, int cliptoentities, const char *description ) {
	trace_t t;

	cgi.CM_BoxTrace( &t, start, end, mins, maxs, 0, mask, cylinder );
	t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;

	// If starting in a solid make sure the world is set as the entitynum

	if ( t.startsolid )
		t.entityNum = ENTITYNUM_WORLD;

#ifdef ALICE_VITA
	if ( cliptoentities == VITA_CLIP_LENS ) {
		// Once blocked, another hit can only shorten the segment. An
		// all-solid result always has fraction zero. Starting inside a
		// brush but exiting it can still leave fraction one.
#ifdef ALICE_VITA_VERIFY_TRACES
		trace_t full = t;
#endif
		if ( !(t.fraction < 1.0f) )
			CG_ClipMoveToEntities( start, mins, maxs, end, skipNumber, mask, &t, cylinder, cliptoentities );
#ifdef ALICE_VITA_VERIFY_TRACES
		CG_ClipMoveToEntities( start, mins, maxs, end, skipNumber, mask, &full, cylinder, CLIP_ENTITIES );
		if ( (t.fraction == 1.0f && !(t.contents & CONTENTS_BODY)) !=
		     (full.fraction == 1.0f && !(full.contents & CONTENTS_BODY)) )
			cgi.Error( ERR_DROP, "Flare visibility mismatch" );
#endif
	} else
#endif
	if ( cliptoentities & CLIP_ENTITIES ) {
		// check all other solid models
		CG_ClipMoveToEntities( start, mins, maxs, end, skipNumber, mask, &t, cylinder, cliptoentities );
	}

	*result = t;
}

/*
================
CG_PlayerTrace
================
*/
void CG_PlayerTrace( trace_t *result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, int mask, qboolean cylinder ) {
#ifdef ALICE_VITA
	CG_Trace( result, start, mins, maxs, end, skipNumber, mask, cylinder, CG_CLIP_PMOVE, "PlayerTrace" );
#else
	CG_Trace( result, start, mins, maxs, end, skipNumber, mask, cylinder, CLIP_ENTITIES, "PlayerTrace" );
#endif
}

/*
================
CG_PointContents
================
*/
int CG_PointContents( const vec3_t point, int passEntityNum ) {
	int            i;
	entityState_t *ent;
	centity_t     *cent;
	clipHandle_t   cmodel;
	int            contents;

	contents = cgi.CM_PointContents( point, 0 );

#ifdef ALICE_VITA
	int count = cg_numSolidEntities;
	centity_t **solids = CG_EffectSolids( &count );
	for ( i = 0; i < count; i++ ) {
		cent = solids[i];
#else
	for ( i = 0; i < cg_numSolidEntities; i++ ) {
		cent = cg_solidEntities[i];
#endif
		ent = &cent->currentState;

		if ( ent->number == passEntityNum ) {
			continue;
		}

		if ( ent->solid != SOLID_BMODEL ) { // special value for bmodel
			continue;
		}

#ifdef ALICE_VITA
		cmodel = CG_EffectHandle( ent->modelindex );
#else
		cmodel = cgi.CM_InlineModel( ent->modelindex );
#endif
		if ( !cmodel ) {
			continue;
		}

#ifdef ALICE_VITA
		contents |= CG_InlineContents( point, cmodel, ent, -1 );
#else
		contents |= cgi.CM_TransformedPointContents( point, cmodel, ent->origin, ent->angles );
#endif
	}

	return contents;
}

/*
================
CG_PlayerPointContents
================
*/
#ifdef ALICE_VITA
static struct {
	const snapshot_t *snap;
	int count;
	unsigned short index[MAX_ENTITIES_IN_SNAPSHOT];
} cg_moveWater;
#endif

static int CG_PlayerPointContents( const vec3_t point, int passEntityNum ) {
	int            i;
	snapshot_t    *snap;
	entityState_t *ent;
	clipHandle_t   cmodel;
	int            contents;

	contents = CG_PointContents( point, passEntityNum );

	if ( cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport && !cg.nextFrameCameraCut ) {
		snap = cg.nextSnap;
	} else {
		snap = cg.snap;
	}

#ifdef ALICE_VITA
	// One prediction replays multiple commands over the same snapshots.
	// Record eligible indices on demand. A camera/teleport change can
	// select a different snapshot, even during the same prediction.
	if ( cg_moveWater.snap != snap ) {
		cg_moveWater.snap = snap;
		cg_moveWater.count = 0;
		for ( i = 0; i < snap->numEntities; i++ ) {
			ent = &snap->entities[i];
			int model = ent->modelindex;
			if ( ent->solid || !model || model >= cgs.numInlineModels ) continue;
			if ( model > 0 && cgs.inlineClips[model].valid &&
			     !( cgs.inlineClips[model].contents & MASK_WATER ) ) continue;
			cg_moveWater.index[cg_moveWater.count++] = i;
		}
	}
	for ( i = 0; i < cg_moveWater.count; i++ ) {
		ent = &snap->entities[cg_moveWater.index[i]];
		if ( ent->number == passEntityNum ) continue;
#else
	for ( i = 0; i < snap->numEntities; i++ ) {
		ent = &snap->entities[i];

		if ( ent->number == passEntityNum || ent->solid || !ent->modelindex || ent->modelindex >= cgs.numInlineModels ) {
			continue;
		}
#endif

		cmodel = cgi.CM_InlineModel( ent->modelindex );
		if ( !cmodel ) {
			continue;
		}

#ifdef ALICE_VITA
		contents |= CG_InlineContents( point, cmodel, ent, MASK_WATER );
#else
		contents |= cgi.CM_TransformedPointContents( point, cmodel, ent->origin, ent->angles ) & MASK_WATER;
#endif
	}

	return contents;
}

/*
========================
CG_InterpolatePlayerStateCamera

Generates cg.predicted_player_state by interpolating between
cg.snap->player_state and cg.nextFrame->player_state
========================
*/
static void CG_InterpolatePlayerStateCamera( void ) {
	float       f;
	int         i;
	snapshot_t *prev, *next;

	prev = cg.snap;
	next = cg.nextSnap;

	//
	// copy in the current ones if nothing else
	//
	VectorCopy( cg.predicted_player_state.camera_angles, cg.camera_angles );
	VectorCopy( cg.predicted_player_state.camera_origin, cg.camera_origin );
	cg.camera_fov = cg.predicted_player_state.fov;

	// if the next frame is a teleport, we can't lerp to it
	if ( cg.nextFrameCameraCut ) {
		return;
	}

	if (
		!next ||
		next->serverTime <= prev->serverTime ) {
		return;
	}

	f = (float)( cg.time - prev->serverTime ) / ( next->serverTime - prev->serverTime );

	// interpolate fov
	cg.camera_fov = prev->ps.fov + f * ( next->ps.fov - prev->ps.fov );

	if ( !( cg.snap->ps.pm_flags & PMF_CAMERA_VIEW ) && !( prev->ps.camera_flags & next->ps.camera_flags & CF_CAMERA_BULLETCAM ) ) {
		return;
	}

	for ( i = 0; i < 3; i++ ) {
		cg.camera_origin[i] = prev->ps.camera_origin[i] + f * ( next->ps.camera_origin[i] - prev->ps.camera_origin[i] );
		cg.camera_angles[i] = LerpAngle( prev->ps.camera_angles[i], next->ps.camera_angles[i], f );
	}
}

/*
========================
CG_InterpolatePlayerState

Generates cg.predicted_player_state by interpolating between
cg.snap->player_state and cg.nextFrame->player_state
========================
*/
static void CG_InterpolatePlayerState( qboolean grabAngles ) {
	float          f;
	int            i;
	playerState_t *out;
	snapshot_t    *prev, *next;

	out = &cg.predicted_player_state;
	prev = cg.snap;
	next = cg.nextSnap;

	*out = cg.snap->ps;

	// interpolate the camera if necessary
	CG_InterpolatePlayerStateCamera();

	// if we are still allowing local input, short circuit the view angles
	if ( grabAngles ) {
		usercmd_t cmd;
		int       cmdNum;

		cmdNum = cgi.GetCurrentCmdNumber();
		cgi.GetUserCmd( cmdNum, &cmd );

		if ( !cg.nextFrameTeleport && next && next->serverTime > prev->serverTime ) {
			out->delta_angles[YAW] = prev->ps.delta_angles[YAW] + cg.frameInterpolation * (short)( next->ps.delta_angles[YAW] - prev->ps.delta_angles[YAW] );
		}

		PM_UpdateViewAngles( out, &cmd );
	}

	// if the next frame is a teleport, we can't lerp to it
	if ( cg.nextFrameTeleport ) {
		return;
	}

	if ( !next || next->serverTime <= prev->serverTime ) {
		return;
	}

	f = cg.frameInterpolation;

	i = next->ps.bobCycle;
	if ( i < prev->ps.bobCycle ) {
		i += 256; // handle wraparound
	}
	out->bobCycle = prev->ps.bobCycle + f * ( i - prev->ps.bobCycle );

	for ( i = 0; i < 3; i++ ) {
		out->origin[i] = prev->ps.origin[i] + f * ( next->ps.origin[i] - prev->ps.origin[i] );
		if ( !grabAngles ) {
			out->viewangles[i] = LerpAngle(
				prev->ps.viewangles[i], next->ps.viewangles[i], f );
		}
		out->velocity[i] = prev->ps.velocity[i] +
			f * ( next->ps.velocity[i] - prev->ps.velocity[i] );
	}
}

/*
=================
CG_PredictPlayerState

Generates cg.predicted_player_state for the current cg.time
cg.predicted_player_state is guaranteed to be valid after exiting.

For demo playback, this will be an interpolation between two valid
playerState_t.

For normal gameplay, it will be the result of predicted usercmd_t on
top of the most recent playerState_t received from the server.

Each new snapshot will usually have one or more new usercmd over the last,
but we simulate all unacknowledged commands each time, not just the new ones.
This means that on an internet connection, quite a few pmoves may be issued
each frame.

OPTIMIZE: don't re-simulate unless the newly arrived snapshot playerState_t
differs from the predicted one.  Would require saving all intermediate
playerState_t during prediction.

We detect prediction errors and allow them to be decayed off over several frames
to ease the jerk.
=================
*/
void CG_PredictPlayerState( void ) {
	int           cmdNum, current;
	playerState_t oldPlayerState;
	qboolean      moved;
	usercmd_t     oldestCmd;
	usercmd_t     latestCmd;
	int           i;
	vec3_t        origin;

	cg.hyperspace = qfalse; // will be set if touching a trigger_teleport

	// if this is the first frame we must guarantee
	// predicted_player_state is valid even if there is some
	// other error condition
	if ( !cg.validPPS ) {
		cg.validPPS = qtrue;
		cg.predicted_player_state = cg.snap->ps;
	}

	cg.inDeadTime = ( cg.snap->ps.pm_flags & PMF_DEADTIME ) != 0;

	// demo playback just copies the moves
	if (
		cg.demoPlayback ||
		( cg.snap->ps.pm_flags & PMF_NO_PREDICTION ) ||
		( cg.snap->ps.pm_flags & PMF_FROZEN ) ||
		( cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport && !cg.nextFrameCameraCut &&
			( cg.nextSnap->ps.pm_flags & ( PMF_NO_PREDICTION | PMF_FROZEN ) ) ) ) {
		CG_InterpolatePlayerState( (qboolean)( !cg.demoPlayback && ( ( cg.snap->ps.pm_flags & PMF_PREDICT_ANGLES ) ||
			!( cg.snap->ps.pm_flags & ( PMF_NO_PREDICTION | PMF_FROZEN ) ) ) ) );
		cg.numSmoothOrigins = 0;
		return;
	}

	// non-predicting local movement will grab the latest angles
	//FIXME
	// Noclip is jittery for some reason, so I'm disabling prediction while noclipping
	if ( cg_nopredict->integer || cg_syncronousClients->integer || ( cg.snap->ps.pm_type == PM_NOCLIP ) ) {
		CG_InterpolatePlayerState( qtrue );
		cg.numSmoothOrigins = 0;
		return;
	}

	// prepare for pmove
#ifdef ALICE_VITA
	// The snapshot buffers may have been recycled since the last frame.
	cg_moveWater.snap = NULL;
#endif
	cg_pmove.ps = &cg.predicted_player_state;
	cg_pmove.trace = CG_PlayerTrace;
	cg_pmove.pointcontents = CG_PlayerPointContents;
	cg_pmove.trypush = NULL;

	if ( cg_pmove.ps->pm_type == PM_DEAD ) {
		cg_pmove.tracemask = MASK_PLAYERSOLID & ~CONTENTS_BODY;
	} else {
		cg_pmove.tracemask = MASK_PLAYERSOLID;
	}

	/* FIXME
	if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR )
		{
		cg_pmove.tracemask &= ~CONTENTS_BODY;	// spectators can fly through bodies
	   }
	*/

	cg_pmove.noFootsteps = ( cgs.dmflags & DF_NO_FOOTSTEPS ) > 0;

	// save the state before the pmove so we can detect transitions
	oldPlayerState = cg.predicted_player_state;

	current = cgi.GetCurrentCmdNumber();

	// if we don't have the commands right after the snapshot, we
	// can't accurately predict a current position, so just freeze at
	// the last good position we had
	cmdNum = current - CMD_BACKUP + 1;
	cgi.GetUserCmd( cmdNum, &oldestCmd );
	if ( oldestCmd.serverTime > cg.snap->ps.commandTime && oldestCmd.serverTime < cg.time ) { // special check for map_restart
		if ( cg_showmiss->integer ) {
			cgi.Printf( "exceeded PACKET_BACKUP on commands\n" );
		}

		return;
	}

	// get the latest command so we can know which commands are from previous map_restarts
	cgi.GetUserCmd( current, &latestCmd );

	// get the most recent information we have, even if
	// the server time is beyond our current cg.time,
	// because predicted player positions are going to
	// be ahead of everything else anyway
	if ( cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport && !cg.nextFrameCameraCut ) {
		cg.predicted_player_state = cg.nextSnap->ps;
		cg.physicsTime = cg.nextSnap->serverTime;
	} else {
		cg.predicted_player_state = cg.snap->ps;
		cg.physicsTime = cg.snap->serverTime;
	}

	// run cmds
	moved = qfalse;
	for ( cmdNum = current - CMD_BACKUP + 1; cmdNum <= current; cmdNum++ ) {
		// get the command
		cgi.GetUserCmd( cmdNum, &cg_pmove.cmd );

		// don't do anything if the time is before the snapshot player time
		if ( cg_pmove.cmd.serverTime <= cg.predicted_player_state.commandTime ) {
			continue;
		}

		// don't do anything if the command was from a previous map_restart
		if ( cg_pmove.cmd.serverTime > latestCmd.serverTime ) {
			continue;
		}

		// check for a prediction error from last frame
		// on a lan, this will often be the exact value
		// from the snapshot, but on a wan we will have
		// to predict several commands to get to the point
		// we want to compare
		if ( cg.predicted_player_state.commandTime == oldPlayerState.commandTime ) {
			vec3_t delta;
			float  len;

			if ( cg.thisFrameTeleport ) {
				// a teleport will not cause an error decay
				VectorClear( cg.predictedError );
				cg.thisFrameTeleport = qfalse;
				if ( cg_showmiss->integer ) {
					cgi.Printf( "PredictionTeleport\n" );
				}
			} else {
				vec3_t adjusted;

				CG_AdjustPositionForMover( cg.predicted_player_state.origin,
					cg.predicted_player_state.groundEntityNum, cg.physicsTime, cg.oldTime, adjusted );
				VectorSubtract( oldPlayerState.origin, adjusted, delta );
				len = VectorLength( delta );
				if ( len > 0.1 ) {
					if ( cg_showmiss->integer ) {
						cgi.Printf( "Prediction miss: %f\n", len );
					}
					if ( cg_errorDecay->integer ) {
						int   t;
						float f;

						t = cg.time - cg.predictedErrorTime;
						f = ( cg_errorDecay->value - t ) / cg_errorDecay->value;
						if ( f < 0 ) {
							f = 0;
						}
						if ( f > 0 && cg_showmiss->integer ) {
							cgi.Printf( "Double prediction decay: %f\n", f );
						}
						VectorScale( cg.predictedError, f, cg.predictedError );
					} else {
						VectorClear( cg.predictedError );
					}
					VectorAdd( delta, cg.predictedError, cg.predictedError );
					cg.predictedErrorTime = cg.oldTime;
				}
			}
		}

		// if our feet are falling, don't try to move
		if ( cg_pmove.ps->feetfalling && ( cg_pmove.waterlevel < 2 ) && cg_pmove.ps->pm_time ) {
			cg_pmove.cmd.forwardmove = 0;
			cg_pmove.cmd.rightmove = 0;
		}

#ifdef ALICE_VITA
		// Only the callbacks within one Pmove see identical solid poses.
		// CG_AdjustPositionForMover may rewrite lerpOrigin between commands.
		cg_moveWindow.count = -1;
#endif
		Pmove( &cg_pmove );

		moved = qtrue;

		// add push trigger movement effects
		//CG_TouchTriggerPrediction();
	}

	if ( cg_showmiss->integer > 1 ) {
		cgi.Printf( "[%i : %i] ", cg_pmove.cmd.serverTime, cg.time );
	}

	// interpolate the camera if necessary
	CG_InterpolatePlayerStateCamera();

	// adjust for the movement of the groundentity
	CG_AdjustPositionForMover( cg.predicted_player_state.origin,
		cg.predicted_player_state.groundEntityNum,
		cg.snap->serverTime, cg.time, cg.predicted_player_state.origin );

	if ( !moved ) {
		if ( cg_showmiss->integer ) {
			cgi.Printf( "not moved\n" );
		}
		return;
	}

	// fire events and other transition triggered things
	CG_TransitionPlayerState( &cg.predicted_player_state, &oldPlayerState );

	if ( ( cg.predicted_player_state.camera_flags ^ oldPlayerState.camera_flags ) & CF_CAMERA_CUT_BIT ) {
		cg.numSmoothOrigins = 0;
	}

	if ( cg.numSmoothOrigins >= 4 ) {
		for ( i = 0; i < 3; i++ ) {
			VectorCopy( cg.smoothOrigins[i + 1], cg.smoothOrigins[i] );
		}
		VectorCopy( cg.predicted_player_state.origin, cg.smoothOrigins[3] );

		VectorClear( origin );
		for ( i = 0; i < 4; i++ ) {
			VectorAdd( origin, cg.smoothOrigins[i], origin );
		}
		VectorScale( origin, 0.25f, cg.predicted_player_state.origin );
	} else {
		VectorCopy( cg.predicted_player_state.origin, cg.smoothOrigins[cg.numSmoothOrigins] );
	}
	cg.numSmoothOrigins++;
}
