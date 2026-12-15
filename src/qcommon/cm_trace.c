#include "cm_local.h"

sphere_t	sphere;		// sphere for oriendted capsule collision

#ifdef ALICE_VITA
#include "cm_vita_tree.h"
#include "cm_vita_motion.h"
// A world query only sees the immutable BSP. Client and server entity
// tests still run afterwards with their current poses. Never reuse an
// externally oriented cylinder, transformed model or temporary hull
// in this table.
typedef struct {
	vec3_t a, b;
	int valid, mask, noCurves;
	trace_t hit;
} worldRay_t;
static worldRay_t worldRays[1024];
// A predicted move may be replayed several times before the next snapshot.
// Keep its volume, shape and patch settings out of the hot point-ray table.
typedef struct {
	worldRay_t world;
	vec3_t mins, maxs;
	int cylinder, playerClip;
} worldSweep_t;
static worldSweep_t worldSweeps[512];
// Inline models have immutable geometry, even when their pose changes.
// Reuse a clip in model space only. The caller still transforms the
// hit normal and interpolates the end position for the CURRENT pose.
typedef struct {
	int model, mask, noCurves, playerClip;
	vec3_t a, b, size[2];
	sphere_t capsule;
	trace_t hit;
} inlineSweep_t;
static inlineSweep_t inlineSweeps[512];

// An axial prefix that took only one side at every branch. Its
// certificate contains the intersection of those half-spaces.
// Slot aliasing replaces a proof, never a trace or a collision result.
typedef struct {
	vitaTraceBox_t cover;
	int root;
} sweepLead_t;
static sweepLead_t sweepLeads[128];

static inline int CM_VitaInlineMatch( const inlineSweep_t *p, int model, int mask,
		int noCurves, int playerClip, const vec3_t a, const vec3_t b,
		const vec3_t *size, const sphere_t *cap ) {
	return p->model == model && p->mask == mask && p->noCurves == noCurves &&
	       p->playerClip == playerClip && p->capsule.use == cap->use &&
	       !memcmp( p->a, a, sizeof(p->a) ) && !memcmp( p->b, b, sizeof(p->b) ) &&
	       !memcmp( p->size, size, sizeof(p->size) ) &&
	       !memcmp( &p->capsule.radius, &cap->radius, sizeof(cap->radius) ) &&
	       !memcmp( p->capsule.offset, cap->offset, sizeof(cap->offset) );
}

static inline void CM_VitaInlineStore( inlineSweep_t *p, int model, int mask,
		int noCurves, int playerClip, const vec3_t a, const vec3_t b,
		const vec3_t *size, const sphere_t *cap, const trace_t *trace ) {
	p->model = model;
	p->mask = mask;
	p->noCurves = noCurves;
	p->playerClip = playerClip;
	VectorCopy( a, p->a );
	VectorCopy( b, p->b );
	memcpy( p->size, size, sizeof(p->size) );
	p->capsule = *cap;
	p->hit = *trace;
}
// A boolean point query cannot supply an impact plane or the closest
// fraction. Never reuse this result in a full trace.
typedef struct {
	vec3_t a, b;
	int mask, noCurves, result; // 0 empty, 1 clear, 2 blocked
} lightRay_t;
static lightRay_t lightRays[1024];
#ifdef ALICE_VITA_VERIFY_TRACES
static unsigned verifiedRays, verifiedBounds, verifiedBrushMisses, verifiedLights;
static unsigned checkedSweeps, verifiedSweeps;
static unsigned verifiedTrees, skippedNodes, fullSplits;
static unsigned checkedInline, verifiedInline;
#endif

void CM_ClearWorldRays( void ) {
#ifdef ALICE_VITA_VERIFY_TRACES
	if ( verifiedRays || verifiedBounds )
		Com_Printf( "CM PROOF: rays=%u bounds=%u\n", verifiedRays, verifiedBounds );
	verifiedRays = verifiedBounds = 0;
	if ( verifiedBrushMisses ) Com_Printf( "CM PROOF: brushMisses=%u\n", verifiedBrushMisses );
	verifiedBrushMisses = 0;
	if ( verifiedLights ) Com_Printf( "CM PROOF: lights=%u\n", verifiedLights );
	verifiedLights = 0;
	if ( checkedSweeps ) Com_Printf( "SWEEP PROOF: reused=%u checked=%u\n", verifiedSweeps, checkedSweeps );
	verifiedSweeps = checkedSweeps = 0;
	if ( verifiedTrees )
		Com_Printf( "TREE PROOF: checked=%u pruned=%u full=%u\n", verifiedTrees, skippedNodes, fullSplits );
	verifiedTrees = skippedNodes = fullSplits = 0;
	if ( checkedInline )
		Com_Printf( "INLINE PROOF: checked=%u reused=%u\n", checkedInline, verifiedInline );
	verifiedInline = checkedInline = 0;
#endif
	motion.warm = 0;
	memset( worldRays, 0, sizeof(worldRays) );
	memset( worldSweeps, 0, sizeof(worldSweeps) );
	memset( inlineSweeps, 0, sizeof(inlineSweeps) );
	memset( sweepLeads, 0, sizeof(sweepLeads) );
	memset( lightRays, 0, sizeof(lightRays) );
}

static unsigned CM_WorldRaySlot( const float *a, const float *b, int mask ) {
	unsigned x[3], y[3];
	memcpy( x, a, sizeof(x) );
	memcpy( y, b, sizeof(y) );
	unsigned h = x[0] * 73u + x[1] * 131u + x[2] * 199u +
	             y[0] * 239u + y[1] * 281u + y[2] * 313u + (unsigned)mask;
	h *= 2654435761u;
	return h >> 22;
}
#endif

/*
===============================================================================

POSITION TESTING

===============================================================================
*/

/*
================
CM_TestBoxInBrush
================
*/
void CM_TestBoxInBrush( traceWork_t *tw, cbrush_t *brush ) {
	int			i;
	cplane_t	*plane;
	float		dist;
	float		d1;
	cbrushside_t	*side;
	float		t;
	vec3_t		startp;

	if (!brush->numsides) {
		return;
	}

	// special test for axial
	if ( tw->bounds[0][0] > brush->bounds[1][0]
		|| tw->bounds[0][1] > brush->bounds[1][1]
		|| tw->bounds[0][2] > brush->bounds[1][2]
		|| tw->bounds[1][0] < brush->bounds[0][0]
		|| tw->bounds[1][1] < brush->bounds[0][1]
		|| tw->bounds[1][2] < brush->bounds[0][2]
		) {
		return;
	}

	if ( sphere.use ) {
		// the first six planes are the axial planes, so we only
		// need to test the remainder
		for ( i = 6 ; i < brush->numsides ; i++ ) {
			side = brush->sides + i;
			plane = side->plane;

			// adjust the plane distance apropriately for radius
			dist = plane->dist + sphere.radius;
			// find the closest point on the capsule to the plane
			t = DotProduct( plane->normal, sphere.offset );
			if ( t > 0 )
			{
				VectorSubtract( tw->start, sphere.offset, startp );
			}
			else
			{
				VectorAdd( tw->start, sphere.offset, startp );
			}
			d1 = DotProduct( startp, plane->normal ) - dist;
			// if completely in front of face, no intersection
			if ( d1 > 0 ) {
				return;
			}
		}
	} else {
		// the first six planes are the axial planes, so we only
		// need to test the remainder
		for ( i = 6 ; i < brush->numsides ; i++ ) {
			side = brush->sides + i;
			plane = side->plane;

			// adjust the plane distance apropriately for mins/maxs
			dist = plane->dist - DotProduct( tw->offsets[ plane->signbits ], plane->normal );

			d1 = DotProduct( tw->start, plane->normal ) - dist;

			// if completely in front of face, no intersection
			if ( d1 > 0 ) {
				return;
			}
		}
	}

	// inside this brush
	tw->trace.startsolid = tw->trace.allsolid = qtrue;
	tw->trace.fraction = 0;
	tw->trace.contents = brush->contents;
}

/*
================
CM_TestInLeaf
================
*/
void CM_TestInLeaf( traceWork_t *tw, cLeaf_t *leaf ) {
	int			k;
	int			brushnum;
	cbrush_t	*b;
	cPatch_t	*patch;

	// test box position against all brushes in the leaf
	for (k=0 ; k<leaf->numLeafBrushes ; k++) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush+k];
		b = &cm.brushes[brushnum];
		if (b->checkcount == cm.checkcount) {
			continue;	// already checked this brush in another leaf
		}
		b->checkcount = cm.checkcount;

		if ( !(b->contents & tw->contents)) {
			continue;
		}

		CM_TestBoxInBrush( tw, b );
		if ( tw->trace.allsolid ) {
			return;
		}
	}

	// test against all patches
	if ( !cm_noCurves->integer ) {
		for ( k = 0 ; k < leaf->numLeafSurfaces ; k++ ) {
			patch = cm.surfaces[ cm.leafsurfaces[ leaf->firstLeafSurface + k ] ];
			if ( !patch ) {
				continue;
			}
			if ( patch->checkcount == cm.checkcount ) {
				continue;	// already checked this patch in another leaf
			}
			patch->checkcount = cm.checkcount;

			if ( !(patch->contents & tw->contents)) {
				continue;
			}

			if ( CM_PositionTestInPatchCollide( tw, patch->pc ) ) {
				tw->trace.startsolid = tw->trace.allsolid = qtrue;
				tw->trace.fraction = 0;
				return;
			}
		}
	}
}

/*
==================
CM_PositionTest
==================
*/
#define MAX_POSITION_LEAFS	1024
void CM_PositionTest( traceWork_t *tw ) {
	int		leafs[MAX_POSITION_LEAFS];
	int		i;
	leafList_t	ll;

	// identify the leafs we are touching
	VectorAdd( tw->start, tw->size[0], ll.bounds[0] );
	VectorAdd( tw->start, tw->size[1], ll.bounds[1] );

	for (i=0 ; i<3 ; i++) {
		ll.bounds[0][i] -= 1;
		ll.bounds[1][i] += 1;
	}

	ll.count = 0;
	ll.maxcount = MAX_POSITION_LEAFS;
	ll.list = leafs;
	ll.storeLeafs = CM_StoreLeafs;
	ll.lastLeaf = 0;
	ll.overflowed = qfalse;

	cm.checkcount++;

	CM_BoxLeafnums_r( &ll, 0 );


	cm.checkcount++;

	// test the contents of the leafs
	for (i=0 ; i < ll.count ; i++) {
		CM_TestInLeaf( tw, &cm.leafs[leafs[i]] );
		if ( tw->trace.allsolid ) {
			break;
		}
	}
}

/*
===============================================================================

TRACING

===============================================================================
*/

/*
================
CM_TraceThroughPatch
================
*/
void CM_TraceThroughPatch( traceWork_t *tw, cPatch_t *patch ) {
	float		oldFrac;

	c_patch_traces++;

	oldFrac = tw->trace.fraction;

	CM_TraceThroughPatchCollide( tw, patch->pc );

	if ( tw->trace.fraction < oldFrac ) {
		tw->trace.surfaceFlags = patch->surfaceFlags;
		tw->trace.contents = patch->contents;
	}
}

#ifdef ALICE_VITA
// CM_VitaSweepBox opens an axis for a non-finite centre or size. A
// multiply by zero on a different component is only redundant for
// finite inputs. Inline models and ordinary point traces have no box.
static inline int CM_VitaAxialQuery( const traceWork_t *tw ) {
	if ( !tw->useNodeBounds || tw->anyHit ) return 0;
	for ( int i = 0; i < 3; ++i ) {
		if ( tw->query.lo[i] == -32768 || tw->query.hi[i] == 32767 ) return 0;
	}
	return 1;
}

// Clip only planes with at least one endpoint outside. Keep the two
// float subtractions and double epsilon/division in the original order.
// A tie retains the first side, including its material and plane flags.
static inline int CM_VitaCrossFace( int side, float a, float b, float *enter,
                                   float *leave, int *lead, qboolean *exits ) {
	if ( b > 0 ) *exits = qtrue;
	if ( a > 0 ) {
		if ( b >= SURFACE_CLIP_EPSILON || b >= a ) return 0;
		float f = (a - SURFACE_CLIP_EPSILON) / (a - b);
		if ( f < 0 ) f = 0;
		if ( f > *enter ) {
			*enter = f;
			*lead = side;
		}
	} else if ( b > 0 ) {
		float f = (a + SURFACE_CLIP_EPSILON) / (a - b);
		if ( f < *leave ) *leave = f;
	}
	return 1;
}
#endif

/*
================
CM_TraceThroughBrush
================
*/
void CM_TraceThroughBrush( traceWork_t *tw, cbrush_t *brush ) {
	int			i;
	cplane_t	*plane, *clipplane;
	float		dist;
	float		enterFrac, leaveFrac;
	float		d1, d2;
	qboolean	getout, startout;
	float		f;
	cbrushside_t	*side, *leadside;
	float		t;
	vec3_t		startp;
	vec3_t		endp;

	enterFrac = -1.0;
	leaveFrac = 1.0;
	clipplane = NULL;

	if ( !brush->numsides ) {
		return;
	}

	c_brush_traces++;

	getout = qfalse;
	startout = qfalse;

	leadside = NULL;

	if ( sphere.use ) {
		//
		// compare the trace against all planes of the brush
		// find the latest time the trace crosses a plane towards the interior
		// and the earliest time the trace crosses a plane towards the exterior
		//
		for (i = 0; i < brush->numsides; i++) {
			side = brush->sides + i;
			plane = side->plane;

			// adjust the plane distance apropriately for radius
			dist = plane->dist + sphere.radius;

			// find the closest point on the capsule to the plane
			t = DotProduct( plane->normal, sphere.offset );
			if ( t > 0 )
			{
				VectorSubtract( tw->start, sphere.offset, startp );
				VectorSubtract( tw->end, sphere.offset, endp );
			}
			else
			{
				VectorAdd( tw->start, sphere.offset, startp );
				VectorAdd( tw->end, sphere.offset, endp );
			}

			d1 = DotProduct( startp, plane->normal ) - dist;
			d2 = DotProduct( endp, plane->normal ) - dist;

			if (d2 > 0) {
				getout = qtrue;	// endpoint is not in solid
			}
			if (d1 > 0) {
				startout = qtrue;
			}

			// if completely in front of face, no intersection with the entire brush
			if (d1 > 0 && ( d2 >= SURFACE_CLIP_EPSILON || d2 >= d1 )  ) {
				return;
			}

			// if it doesn't cross the plane, the plane isn't relevent
			if (d1 <= 0 && d2 <= 0 ) {
				continue;
			}

			// crosses face
			if (d1 > d2) {	// enter
				f = (d1-SURFACE_CLIP_EPSILON) / (d1-d2);
				if ( f < 0 ) {
					f = 0;
				}
				if (f > enterFrac) {
					enterFrac = f;
					clipplane = plane;
					leadside = side;
				}
			} else {	// leave
				f = (d1+SURFACE_CLIP_EPSILON) / (d1-d2);
				if ( f > 1 ) {
					f = 1;
				}
				if (f < leaveFrac) {
					leaveFrac = f;
				}
			}
		}
	} else {
		//
		// compare the trace against all planes of the brush
		// find the latest time the trace crosses a plane towards the interior
		// and the earliest time the trace crosses a plane towards the exterior
		//
		i = 0;
#ifdef ALICE_VITA
		if ( brush->axialBounds && CM_VitaAxialQuery( tw ) ) {
			// CM_VitaAxialBounds certifies exactly -X,+X,-Y,+Y,-Z,+Z
			// with the standard sign bits. Use the same support point
			// as offsets[signbits], even for asymmetric rounded sizes.
			int lead = -1;
			for ( int axis = 0; axis < 3; ++axis ) {
				float a = tw->start[axis], b = tw->end[axis];
				float low = brush->bounds[0][axis] - tw->size[1][axis];
				float high = brush->bounds[1][axis] - tw->size[0][axis];
				if ( (a < low || b < low) &&
				     !CM_VitaCrossFace( 2 * axis, low - a, low - b,
				                        &enterFrac, &leaveFrac, &lead, &getout ) ) return;
				if ( (a > high || b > high) &&
				     !CM_VitaCrossFace( 2 * axis + 1, a - high, b - high,
				                        &enterFrac, &leaveFrac, &lead, &getout ) ) return;
			}
			if ( lead >= 0 ) {
				startout = qtrue;
				leadside = brush->sides + lead;
				clipplane = leadside->plane;
			}
			i = 6;
		}
#endif
		for ( ; i < brush->numsides; i++ ) {
			side = brush->sides + i;
			plane = side->plane;

			// adjust the plane distance apropriately for mins/maxs
			dist = plane->dist - DotProduct( tw->offsets[ plane->signbits ], plane->normal );

			d1 = DotProduct( tw->start, plane->normal ) - dist;
			d2 = DotProduct( tw->end, plane->normal ) - dist;

			if (d2 > 0) {
				getout = qtrue;	// endpoint is not in solid
			}
			if (d1 > 0) {
				startout = qtrue;
			}

			// if completely in front of face, no intersection with the entire brush
			if (d1 > 0 && ( d2 >= SURFACE_CLIP_EPSILON || d2 >= d1 )  ) {
				return;
			}

			// if it doesn't cross the plane, the plane isn't relevent
			if (d1 <= 0 && d2 <= 0 ) {
				continue;
			}

			// crosses face
			if (d1 > d2) {	// enter
				f = (d1-SURFACE_CLIP_EPSILON) / (d1-d2);
				if ( f < 0 ) {
					f = 0;
				}
				if (f > enterFrac) {
					enterFrac = f;
					clipplane = plane;
					leadside = side;
				}
			} else {	// leave
				f = (d1+SURFACE_CLIP_EPSILON) / (d1-d2);
				if ( f > 1 ) {
					f = 1;
				}
				if (f < leaveFrac) {
					leaveFrac = f;
				}
			}
		}
	}

	//
	// all planes have been checked, and the trace was not
	// completely outside the brush
	//
	if (!startout) {	// original point was inside brush
		tw->trace.startsolid = qtrue;
		if (!getout) {
			tw->trace.allsolid = qtrue;
			tw->trace.fraction = 0;
		}
		return;
	}

	if (enterFrac < leaveFrac) {
		if (enterFrac > -1 && enterFrac < tw->trace.fraction) {
			if (enterFrac < 0) {
				enterFrac = 0;
			}
			tw->trace.fraction = enterFrac;
			tw->trace.plane = *clipplane;
			tw->trace.surfaceFlags = leadside->surfaceFlags;
			tw->trace.contents = brush->contents;
		}
	}
}

#ifdef ALICE_VITA
#ifdef __ARM_NEON
#include <arm_neon.h>

// The sweep box already encloses both centres plus each absolute
// support with more than two units of padding before saturation.
// Tighten ordinary ends by one unit, keeping more than the clip
// epsilon. An open end or unused vector lane must never reject.
static inline void CM_VitaBrushWindow( traceWork_t *tw ) {
	for ( int i = 0; i < 3; ++i ) {
		int lo = tw->query.lo[i], hi = tw->query.hi[i];
		tw->brushWindow[0][i+1] = lo == -32768 ? -__builtin_inff() : (float)(lo + 1);
		tw->brushWindow[1][i] = hi == 32767 ? __builtin_inff() : (float)(hi - 1);
	}
	tw->brushWindow[0][0] = -__builtin_inff();
	tw->brushWindow[1][3] = __builtin_inff();
}

// Each four-lane read stays within the six bounds of this brush.
// NEON may flush tiny distances to zero. Against integer ends this
// can only remove an early rejection, leaving the usual exact test.
static inline uint32x4_t CM_VitaBrushGreater( float32x4_t a, float32x4_t b ) {
	uint32x4_t out;
	__asm__( "vcgt.f32 %q0, %q1, %q2" : "=w"(out) : "w"(a), "w"(b) );
	return out;
}

static inline int CM_VitaFarBrush( const traceWork_t *tw, const cbrush_t *b ) {
	const unsigned char *src = (const unsigned char *)&b->bounds;
	float32x4_t lo = vreinterpretq_f32_u8( vld1q_u8( src ) );
	float32x4_t hi = vreinterpretq_f32_u8( vld1q_u8( src + sizeof(b->bounds) - sizeof(hi) ) );
	uint32x4_t miss = vorrq_u32(
		CM_VitaBrushGreater( lo, vld1q_f32( tw->brushWindow[1] ) ),
		CM_VitaBrushGreater( vld1q_f32( tw->brushWindow[0] ), hi ) );
	uint32x2_t both = vorr_u32( vget_high_u32( miss ), vget_low_u32( miss ) );
	return vget_lane_u32( vpmax_u32( both, both ), 0 ) != 0;
}
#endif

// Repeat only the cheap outside-plane test, in the same precision and
// subtraction order as CM_TraceThroughBrush. Expanding the ray's bounds
// instead could round the wrong way at the epsilon threshold.
static inline int CM_VitaBrushMiss( const traceWork_t *tw, const cbrush_t *b ) {
	if ( !b->axialBounds ) return 0;
	if ( sphere.use ) {
		// An axial plane selects the nearer capsule endpoint, including
		// after rotation. Keep the radius on the plane and the signed
		// displacement on each endpoint exactly as in the full clip.
		for ( int i = 0; i < 3; ++i ) {
			float delta = fabsf( sphere.offset[i] );
			float lo = b->bounds[0][i] - sphere.radius;
			float hi = b->bounds[1][i] + sphere.radius;
			if ( lo > tw->start[i] + delta && lo - ( tw->end[i] + delta ) >= SURFACE_CLIP_EPSILON ) return 1;
			if ( hi < tw->start[i] - delta && ( tw->end[i] - delta ) - hi >= SURFACE_CLIP_EPSILON ) return 1;
		}
		return 0;
	}
	for ( int i = 0; i < 3; ++i ) {
		float lo = b->bounds[0][i] - tw->size[1][i];
		float hi = b->bounds[1][i] - tw->size[0][i];
		if ( lo > tw->start[i] && lo - tw->end[i] >= SURFACE_CLIP_EPSILON ) return 1;
		if ( hi < tw->start[i] && tw->end[i] - hi >= SURFACE_CLIP_EPSILON ) return 1;
	}
	return 0;
}

// Fraction-only specialization of the point path in CM_TraceThroughBrush.
// The first six planes have been verified at load. Keep the original
// epsilon, float subtractions and double division at grazing intersections.
static int CM_LightHitsBrush( const traceWork_t *tw, const cbrush_t *b ) {
	float enter = -1, leave = 1;
	int outside = 0, exits = 0;
	for ( int i = 0; i < b->numsides; ++i ) {
		float d1, d2, f;
		if ( i < 6 ) {
			int axis = i >> 1;
			float edge = b->bounds[i & 1][axis];
			d1 = tw->start[axis] - edge;
			d2 = tw->end[axis] - edge;
			if ( !(i & 1) ) { d1 = -d1; d2 = -d2; }
		} else {
			const cplane_t *p = b->sides[i].plane;
			d1 = DotProduct( tw->start, p->normal ) - p->dist;
			d2 = DotProduct( tw->end, p->normal ) - p->dist;
		}
		if ( d1 > 0 ) {
			if ( d2 >= SURFACE_CLIP_EPSILON || d2 >= d1 ) return 0;
			outside = 1;
		} else if ( d2 <= 0 ) continue;
		if ( d2 > 0 ) exits = 1;
		if ( d1 > d2 ) {
			f = (d1 - SURFACE_CLIP_EPSILON) / (d1 - d2);
			if ( f < 0 ) f = 0;
			if ( f > enter ) enter = f;
		} else {
			f = (d1 + SURFACE_CLIP_EPSILON) / (d1 - d2);
			if ( f < leave ) leave = f;
		}
		if ( outside && enter >= leave ) return 0;
	}
	// Starting inside while exiting marks startsolid but keeps fraction 1.
	return outside ? enter > -1 && enter < leave : !exits;
}
#endif

void CM_TraceToLeaf( traceWork_t *tw, cLeaf_t *leaf ) {
	int			k;
	int			brushnum;
	cbrush_t	*b;
	cPatch_t	*patch;

	const int *brushIds = cm.leafbrushes, *surfaceIds = cm.leafsurfaces;
#ifdef ALICE_VITA
	if ( tw->useNodeBounds == CM_MOTION_TREE ) brushIds = surfaceIds = motion.indices;
#endif
	// trace line against all brushes in the leaf
	for ( k = 0 ; k < leaf->numLeafBrushes ; k++ ) {
		brushnum = brushIds[leaf->firstLeafBrush+k];

		b = &cm.brushes[brushnum];
		if ( b->checkcount == cm.checkcount ) {
			continue;	// already checked this brush in another leaf
		}
		b->checkcount = cm.checkcount;

		if ( !(b->contents & tw->contents) ) {
			continue;
		}

#ifdef ALICE_VITA
#ifdef __ARM_NEON
		if ( tw->useNodeBounds && b->axialBounds && CM_VitaFarBrush( tw, b ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
			if ( !CM_VitaBrushMiss( tw, b ) )
				Com_Error( ERR_FATAL, "Vita far brush mismatch" );
#else
			continue;
#endif
		}
#endif
		if ( CM_VitaBrushMiss( tw, b ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
			trace_t before;
			memcpy( &before, &tw->trace, sizeof(before) );
			CM_TraceThroughBrush( tw, b );
			if ( memcmp( &before, &tw->trace, sizeof(before) ) )
				Com_Error( ERR_FATAL, "Vita brush bound missed brush %d", brushnum );
			++verifiedBrushMisses;
#endif
			continue;
		}
		if ( tw->anyHit && b->axialBounds ) {
			if ( !CM_LightHitsBrush( tw, b ) ) continue;
			tw->trace.fraction = 0;
			return;
		}
#endif
		CM_TraceThroughBrush( tw, b );
#ifdef ALICE_VITA
		if ( tw->anyHit && tw->trace.fraction < 1 ) tw->trace.fraction = 0;
#endif
		if ( !tw->trace.fraction ) {
			return;
		}
	}

	// trace line against all patches in the leaf
	if ( !cm_noCurves->integer ) {
		for ( k = 0 ; k < leaf->numLeafSurfaces ; k++ ) {
			patch = cm.surfaces[ surfaceIds[ leaf->firstLeafSurface + k ] ];
			if ( !patch ) {
				continue;
			}
			if ( patch->checkcount == cm.checkcount ) {
				continue;	// already checked this patch in another leaf
			}
			patch->checkcount = cm.checkcount;

			if ( !(patch->contents & tw->contents) ) {
				continue;
			}

			CM_TraceThroughPatch( tw, patch );
#ifdef ALICE_VITA
			if ( tw->anyHit && tw->trace.fraction < 1 ) tw->trace.fraction = 0;
#endif
			if ( !tw->trace.fraction ) {
				return;
			}
		}
	}
}

//=========================================================================================

/*
==================
CM_TraceThroughTree

Traverse all the contacted leafs from the start to the end position.
If the trace is a point, they will be exactly in order, but for larger
trace volumes it is possible to hit something in a later leaf with
a smaller intercept fraction.
==================
*/
void CM_TraceThroughTree( traceWork_t *tw, int num, float p1f, float p2f, vec3_t p1, vec3_t p2) {
	cNode_t		*node;
	cplane_t	*plane;
	float		t1, t2, offset;
	float		frac, frac2;
	float		idist;
	vec3_t		mid;
	int			side;
	float		midf;

	if (tw->trace.fraction <= p1f) {
		return;		// already hit something nearer
	}

#ifdef ALICE_VITA
	if ( tw->useNodeBounds == CM_MOTION_TREE ) {
		unsigned pending = CM_MotionPending( num ) & ~motion.seen;
		if ( !pending ) return;
		if ( num < 0 ) {
			CM_TraceToLeaf( tw, &motion.leaf[-1-num] );
			// A zero-fraction early out also ends the entire walk.
			motion.seen |= pending & ~(1u << 31);
			return;
		}
	}
#endif
	// if < 0, we are in a leaf node
	if (num < 0) {
		CM_TraceToLeaf( tw, &cm.leafs[-1-num] );
		return;
	}

	//
	// find the point distances to the seperating plane
	// and the offset for the size of the box
	//
#ifdef ALICE_VITA
	node = ( tw->useNodeBounds == CM_MOTION_TREE ? motion.splits : cm.nodes ) + num;
#else
	node = cm.nodes + num;
#endif
	plane = node->plane;

	// adjust the plane distance apropriately for mins/maxs
	if ( plane->type < 3 ) {
		t1 = p1[plane->type] - plane->dist;
		t2 = p2[plane->type] - plane->dist;
		offset = tw->extents[plane->type];
	} else {
#ifdef ALICE_VITA
		if ( tw->useNodeBounds == 1 && CM_VitaSeparate( &tw->query, &cm.traceBounds[num] ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
			++skippedNodes;
#endif
			return;
		}
#endif
		t1 = DotProduct (plane->normal, p1) - plane->dist;
		t2 = DotProduct (plane->normal, p2) - plane->dist;
		if ( tw->isPoint ) {
			offset = 0;
		} else {
			// this is silly
			offset = 2048;
		}
	}

	// see which sides we need to consider
	if ( t1 >= offset + 1 && t2 >= offset + 1 ) {
		CM_TraceThroughTree( tw, node->children[0], p1f, p2f, p1, p2 );
		return;
	}
	if ( t1 < -offset - 1 && t2 < -offset - 1 ) {
		CM_TraceThroughTree( tw, node->children[1], p1f, p2f, p1, p2 );
		return;
	}

	// put the crosspoint SURFACE_CLIP_EPSILON pixels on the near side
#ifdef ALICE_VITA
	if ( tw->useNodeBounds && CM_VitaFullSplit( t1, t2, offset ) ) {
		side = t1 < t2;
		frac = 1;
		frac2 = 0;
#ifdef ALICE_VITA_VERIFY_TRACES
		++fullSplits;
#endif
	} else
#endif
	if ( t1 < t2 ) {
		idist = 1.0/(t1-t2);
		side = 1;
		frac2 = (t1 + offset + SURFACE_CLIP_EPSILON)*idist;
		frac = (t1 - offset + SURFACE_CLIP_EPSILON)*idist;
	} else if (t1 > t2) {
		idist = 1.0/(t1-t2);
		side = 0;
		frac2 = (t1 - offset - SURFACE_CLIP_EPSILON)*idist;
		frac = (t1 + offset + SURFACE_CLIP_EPSILON)*idist;
	} else {
		side = 0;
		frac = 1;
		frac2 = 0;
	}

	// move up to the node
	if ( frac < 0 ) {
		frac = 0;
	}
	if ( frac > 1 ) {
		frac = 1;
	}

	midf = p1f + (p2f - p1f)*frac;

	mid[0] = p1[0] + frac*(p2[0] - p1[0]);
	mid[1] = p1[1] + frac*(p2[1] - p1[1]);
	mid[2] = p1[2] + frac*(p2[2] - p1[2]);

	CM_TraceThroughTree( tw, node->children[side], p1f, midf, p1, mid );


	// go past the node
	if ( frac2 < 0 ) {
		frac2 = 0;
	}
	if ( frac2 > 1 ) {
		frac2 = 1;
	}

	midf = p1f + (p2f - p1f)*frac2;

	mid[0] = p1[0] + frac2*(p2[0] - p1[0]);
	mid[1] = p1[1] + frac2*(p2[1] - p1[1]);
	mid[2] = p1[2] + frac2*(p2[2] - p1[2]);

	CM_TraceThroughTree( tw, node->children[side^1], midf, p2f, mid, p2 );
}


//======================================================================


#ifdef ALICE_VITA
// CM_VitaSweepBox encloses both centres plus each absolute extent
// with more than one unit to spare. An invalid or saturated end is
// unbounded in that direction. Never skip a non-axial split, or a
// plane outside the strictly interior range of the short certificate.
static int CM_VitaSweepLead( const vitaTraceBox_t *q ) {
	unsigned x = (unsigned)( q->lo[0] + q->hi[0] ) >> 9;
	unsigned y = (unsigned)( q->lo[1] + q->hi[1] ) >> 9;
	unsigned z = (unsigned)( q->lo[2] + q->hi[2] ) >> 9;
	sweepLead_t *slot = &sweepLeads[( x ^ (y * 17u) ^ (z * 67u) ) & 127u];
	const vitaTraceBox_t *cover = &slot->cover;
	if ( slot->root &&
	     q->lo[0] >= cover->lo[0] && q->hi[0] <= cover->hi[0] &&
	     q->lo[1] >= cover->lo[1] && q->hi[1] <= cover->hi[1] &&
	     q->lo[2] >= cover->lo[2] && q->hi[2] <= cover->hi[2] )
		return slot->root;

	vitaTraceBox_t span = { {-32768,-32768,-32768}, {32767,32767,32767} };
	int n = 0;
	for ( int i = 0; i < 32 && n >= 0; ++i ) {
		const cNode_t *p = cm.nodes + n;
		const cplane_t *plane = p->plane;
		int axis = plane->type;
		float dist = plane->dist;
		if ( axis >= 3 || !(dist >= -32760 && dist <= 32760) ) break;
		// Integer lo >= dist iff lo >= ceil(dist). The opposite
		// branch is strict, including at a negative integer plane.
		int split = (int)dist;
		split += (float)split < dist;
		if ( q->lo[axis] >= split ) {
			if ( span.lo[axis] < split ) span.lo[axis] = split;
			n = p->children[0];
		} else if ( q->hi[axis] < split ) {
			if ( span.hi[axis] >= split ) span.hi[axis] = split - 1;
			n = p->children[1];
		} else break;
	}
	if ( n ) {
		slot->cover = span;
		slot->root = n;
	}
	return n;
}

// Whenever a split sends the full incoming segment to both sides, the
// scalar walk still interpolates with 0 and 1. In float, a+(b-a) need
// not equal b. Check both endpoints once, including signs of zero.
static int CM_VitaUncutEndpoints( const traceWork_t *tw ) {
	for ( int i = 0; i < 3; ++i ) {
		float a = tw->start[i], b = tw->end[i];
		float delta = b - a;
		if ( !(fabsf(delta) <= 65536.f) ) return 0;
		float lo = a + 0.f * delta, hi = a + 1.f * delta;
		if ( memcmp( &lo, &a, sizeof(a) ) || memcmp( &hi, &b, sizeof(b) ) ) return 0;
	}
	return 1;
}

// Root box sweeps only. Pending siblings all have exactly the original
// endpoints and [0,1] fractions. Delegate any clipped subtree, including
// the first uncertain split, to the ordinary recursive walk.
static void CM_VitaUncutSweep( traceWork_t *tw ) {
	int num = CM_VitaSweepLead( &tw->query ), depth = 0, checked = 0;
	int pending[24];
	for ( ;; ) {
		while ( num >= 0 ) {
			const cNode_t *node = &cm.nodes[num];
			const cplane_t *plane = node->plane;
			float a, b, offset;
			if ( plane->type < 3 ) {
				int i = plane->type;
				a = tw->start[i] - plane->dist;
				b = tw->end[i] - plane->dist;
				offset = tw->extents[i];
			} else {
				if ( CM_VitaSeparate( &tw->query, &cm.traceBounds[num] ) ) goto next;
				a = DotProduct( plane->normal, tw->start ) - plane->dist;
				b = DotProduct( plane->normal, tw->end ) - plane->dist;
				offset = 2048;
			}
			if ( a >= offset + 1 && b >= offset + 1 ) {
				num = node->children[0];
				continue;
			}
			if ( a < -offset - 1 && b < -offset - 1 ) {
				num = node->children[1];
				continue;
			}
			if ( (a != b && !CM_VitaFullSplit( a, b, offset )) ||
			     depth == (int)(sizeof(pending) / sizeof(pending[0])) ||
			     (!checked && !CM_VitaUncutEndpoints( tw )) ) {
				CM_TraceThroughTree( tw, num, 0, 1, tw->start, tw->end );
				goto next;
			}
			checked = 1;
			int side = a < b;
			pending[depth++] = node->children[side ^ 1];
			num = node->children[side];
		}
		CM_TraceToLeaf( tw, &cm.leafs[-1-num] );
	next:
		if ( !depth || tw->trace.fraction <= 0 ) return;
		num = pending[--depth];
	}
}
#endif

/*
==================
CM_BoxTrace
==================
*/
void CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end,
						const vec3_t mins, const vec3_t maxs,
						clipHandle_t model, int brushmask, qboolean cylinder ) {
	int			i;
	traceWork_t	tw;
	vec3_t		offset;
	cmodel_t	*cmod;

#ifdef ALICE_VITA
	worldRay_t *ray = NULL;
	worldSweep_t *sweep = NULL;
	int hit = 0;
	if ( !model && !sphere.use && cm.numNodes ) {
		unsigned slot = CM_WorldRaySlot( start, end, brushmask );
		if ( !mins && !maxs && !cylinder ) {
			ray = &worldRays[slot];
		} else {
			if ( !mins ) mins = vec3_origin;
			if ( !maxs ) maxs = vec3_origin;
			// Different standing/crouching and grounding volumes can
			// have the very same endpoints. Equality uses all 12 floats.
			unsigned top, width;
			memcpy( &top, maxs+2, sizeof(top) );
			memcpy( &width, maxs, sizeof(width) );
			slot ^= (top * 13u + width * 29u) >> 17;
			sweep = &worldSweeps[(slot ^ ((unsigned)cylinder * 73u)) & 511u];
			ray = &sweep->world;
#ifdef ALICE_VITA_VERIFY_TRACES
			++checkedSweeps;
#endif
		}
		hit = ray->valid && ray->mask == brushmask && ray->noCurves == cm_noCurves->integer &&
		      !memcmp( start, ray->a, sizeof(vec3_t) ) && !memcmp( end, ray->b, sizeof(vec3_t) );
		if ( hit && sweep )
			hit = sweep->cylinder == (int)cylinder && sweep->playerClip == cm_playerCurveClip->integer &&
			      !memcmp( mins, sweep->mins, sizeof(vec3_t) ) && !memcmp( maxs, sweep->maxs, sizeof(vec3_t) );
#ifndef ALICE_VITA_VERIFY_TRACES
		if ( hit ) {
			*results = ray->hit;
			return;
		}
#endif
	}
#endif
	cmod = CM_ClipHandleToModel( model );

	cm.checkcount++;		// for multi-check avoidance

	c_traces++;				// for statistics, may be zeroed

	// fill in a default trace
	Com_Memset( &tw, 0, sizeof(tw) );
	tw.trace.fraction = 1;	// assume it goes the entire distance until shown otherwise

	if (!cm.numNodes) {
		*results = tw.trace;

		return;	// map not loaded, shouldn't happen
	}

	// allow NULL to be passed in for 0,0,0
	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	// set basic parms
	tw.contents = brushmask;

	// adjust so that mins and maxs are always symetric, which
	// avoids some complications with plane expanding of rotated
	// bmodels
	for ( i = 0 ; i < 3 ; i++ ) {
		offset[i] = ( mins[i] + maxs[i] ) * 0.5;
		tw.size[0][i] = mins[i] - offset[i];
		tw.size[1][i] = maxs[i] - offset[i];
		tw.start[i] = start[i] + offset[i];
		tw.end[i] = end[i] + offset[i];
	}

	tw.halfheight = tw.size[1][2];
	tw.radius = tw.size[1][0];

	// if a sphere is already specified
	if ( cylinder && !sphere.use ) {
		sphere.use = qtrue;
		sphere.radius = ( tw.size[1][0] > tw.size[1][2] ) ? tw.size[1][2]: tw.size[1][0];
		VectorSet( sphere.offset, 0, 0, tw.size[1][2] - sphere.radius );
	}

	tw.maxOffset = tw.size[1][0] + tw.size[1][1] + tw.size[1][2];

	// tw.offsets[signbits] = vector to apropriate corner from origin
	tw.offsets[0][0] = tw.size[0][0];
	tw.offsets[0][1] = tw.size[0][1];
	tw.offsets[0][2] = tw.size[0][2];

	tw.offsets[1][0] = tw.size[1][0];
	tw.offsets[1][1] = tw.size[0][1];
	tw.offsets[1][2] = tw.size[0][2];

	tw.offsets[2][0] = tw.size[0][0];
	tw.offsets[2][1] = tw.size[1][1];
	tw.offsets[2][2] = tw.size[0][2];

	tw.offsets[3][0] = tw.size[1][0];
	tw.offsets[3][1] = tw.size[1][1];
	tw.offsets[3][2] = tw.size[0][2];

	tw.offsets[4][0] = tw.size[0][0];
	tw.offsets[4][1] = tw.size[0][1];
	tw.offsets[4][2] = tw.size[1][2];

	tw.offsets[5][0] = tw.size[1][0];
	tw.offsets[5][1] = tw.size[0][1];
	tw.offsets[5][2] = tw.size[1][2];

	tw.offsets[6][0] = tw.size[0][0];
	tw.offsets[6][1] = tw.size[1][1];
	tw.offsets[6][2] = tw.size[1][2];

	tw.offsets[7][0] = tw.size[1][0];
	tw.offsets[7][1] = tw.size[1][1];
	tw.offsets[7][2] = tw.size[1][2];

	//
	// calculate bounds
	//
	for ( i = 0 ; i < 3 ; i++ ) {
		if ( tw.start[i] < tw.end[i] ) {
			tw.bounds[0][i] = tw.start[i] + tw.size[0][i];
			tw.bounds[1][i] = tw.end[i] + tw.size[1][i];
		} else {
			tw.bounds[0][i] = tw.end[i] + tw.size[0][i];
			tw.bounds[1][i] = tw.start[i] + tw.size[1][i];
		}
	}

	//
	// check for position test special case
	//
	if (start[0] == end[0] && start[1] == end[1] && start[2] == end[2]) {
		if ( model ) {
			CM_TestInLeaf( &tw, &cmod->leaf );
		} else {
			CM_PositionTest( &tw );
		}
	} else {
		//
		// check for point special case
		//
		if ( tw.size[0][0] == 0 && tw.size[0][1] == 0 && tw.size[0][2] == 0 ) {
			tw.isPoint = qtrue;
			VectorClear( tw.extents );
		} else {
			tw.isPoint = qfalse;
			tw.extents[0] = tw.size[1][0];
			tw.extents[1] = tw.size[1][1];
			tw.extents[2] = tw.size[1][2];
		}

		//
		// general sweeping through world
		//
		if ( model ) {
			CM_TraceToLeaf( &tw, &cmod->leaf );
		} else {
#ifdef ALICE_VITA
			if ( !tw.isPoint && cm.traceBounds ) {
				CM_VitaSweepBox( &tw, &sphere, &tw.query );
				tw.useNodeBounds = 1;
#ifdef __ARM_NEON
				CM_VitaBrushWindow( &tw );
#endif
			}
#endif
			int root = 0;
#ifdef ALICE_VITA
			root = CM_MotionRoot( &tw );
			if ( tw.useNodeBounds == 1 ) CM_VitaUncutSweep( &tw );
			else
#endif
				CM_TraceThroughTree( &tw, root, 0, 1, tw.start, tw.end );
#ifdef ALICE_VITA_VERIFY_TRACES
			if ( tw.useNodeBounds ) {
				trace_t candidate = tw.trace;
				tw.useNodeBounds = 0;
				memset( &tw.trace, 0, sizeof(tw.trace) );
				tw.trace.fraction = 1;
				++cm.checkcount;
				CM_TraceThroughTree( &tw, 0, 0, 1, tw.start, tw.end );
				if ( memcmp( &candidate, &tw.trace, sizeof(candidate) ) )
					Com_Error( ERR_FATAL, "Vita BSP traversal diverged" );
				++verifiedTrees;
			}
#endif
		}
	}

	// generate endpos from the original, unmodified start/end
	if ( tw.trace.fraction == 1 ) {
		VectorCopy (end, tw.trace.endpos);
	} else {
		for ( i=0 ; i<3 ; i++ ) {
			tw.trace.endpos[i] = start[i] + tw.trace.fraction * (end[i] - start[i]);
		}
	}

#ifdef ALICE_VITA
	if ( ray ) {
#ifdef ALICE_VITA_VERIFY_TRACES
		if ( hit ) {
			if ( sweep ) ++verifiedSweeps;
			else ++verifiedRays;
			if ( memcmp( &ray->hit, &tw.trace, sizeof(tw.trace) ) )
				Com_Error( ERR_FATAL, "Vita world trace diverged (sweep=%d)", sweep != NULL );
		}
#endif
		VectorCopy( start, ray->a );
		VectorCopy( end, ray->b );
		ray->mask = brushmask;
		ray->noCurves = cm_noCurves->integer;
		ray->hit = tw.trace;
		if ( sweep ) {
			VectorCopy( mins, sweep->mins );
			VectorCopy( maxs, sweep->maxs );
			sweep->cylinder = cylinder;
			sweep->playerClip = cm_playerCurveClip->integer;
		}
		ray->valid = 1;
	}
#endif
	*results = tw.trace;
	sphere.use = qfalse;
}

#ifdef ALICE_VITA
// Queries for a clear line care only about fraction == 1. Keep the
// original tree, leaf order, contents mask and curves from CM_BoxTrace.
#include "cm_vita_light.h"

int CM_VitaRayBlocked( const vec3_t start, const vec3_t end, int mask ) {
	trace_t ref;
	if ( sphere.use || !cm.numNodes || VectorCompare( start, end ) ) {
		CM_BoxTrace( &ref, start, end, NULL, NULL, 0, mask, qfalse );
		return ref.fraction < 1;
	}
	lightRay_t *ray = &lightRays[CM_WorldRaySlot( start, end, mask )];
	if ( !ray->result || ray->mask != mask || ray->noCurves != cm_noCurves->integer ||
	     memcmp( start, ray->a, sizeof(vec3_t) ) || memcmp( end, ray->b, sizeof(vec3_t) ) ) {
		traceWork_t tw;
		memset( &tw, 0, sizeof(tw) );
		tw.trace.fraction = 1;
		tw.contents = mask;
		tw.isPoint = qtrue;
		tw.anyHit = 1;
		for ( int i = 0; i < 3; ++i ) {
			tw.start[i] = start[i];
			tw.end[i] = end[i];
			tw.bounds[0][i] = start[i] < end[i] ? start[i] : end[i];
			tw.bounds[1][i] = start[i] < end[i] ? end[i] : start[i];
		}
		cm.checkcount++;
		c_traces++;
		CM_TraceThroughTree( &tw, 0, 0, 1, tw.start, tw.end );
		VectorCopy( start, ray->a );
		VectorCopy( end, ray->b );
		ray->noCurves = cm_noCurves->integer;
		ray->mask = mask;
		ray->result = 1 + (tw.trace.fraction < 1);
	}
#ifdef ALICE_VITA_VERIFY_TRACES
	CM_BoxTrace( &ref, start, end, NULL, NULL, 0, mask, qfalse );
	if ( (ref.fraction < 1) != (ray->result == 2) )
		Com_Error( ERR_FATAL, "Vita point visibility diverged" );
	++verifiedLights;
#endif
	return ray->result == 2;
}

int CM_VitaLightBlocked( const vec3_t start, const vec3_t end ) {
	return CM_VitaRayBlocked( start, end, CONTENTS_SOLID );
}
#endif

/*
==================
CM_TransformedBoxTrace

Handles offseting and rotation of the end points for moving and
rotating entities
==================
*/
void CM_TransformedBoxTrace( trace_t *results, const vec3_t start, const vec3_t end,
						const vec3_t mins, const vec3_t maxs,
						  clipHandle_t model, int brushmask,
						const vec3_t origin, const vec3_t angles, qboolean cylinder ) {
	trace_t		trace;
	vec3_t		start_l, end_l;
	qboolean	rotated;
	vec3_t		offset;
	vec3_t		symetricSize[2];
#ifndef ALICE_VITA
	vec3_t		forward, left, up;
#endif
	vec3_t		temp;
	int			i;
	float		halfwidth;
	float		halfheight;
	float		t;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	// adjust so that mins and maxs are always symetric, which
	// avoids some complications with plane expanding of rotated
	// bmodels
	for ( i = 0 ; i < 3 ; i++ ) {
		offset[i] = ( mins[i] + maxs[i] ) * 0.5;
		symetricSize[0][i] = mins[i] - offset[i];
		symetricSize[1][i] = maxs[i] - offset[i];
		start_l[i] = start[i] + offset[i];
		end_l[i] = end[i] + offset[i];
	}

	// subtract origin offset
	VectorSubtract( start_l, origin, start_l );
	VectorSubtract( end_l, origin, end_l );

#ifdef ALICE_VITA
	cmodel_t *local = CM_ClipHandleToModel( model );
	// The trace visits brushes only. The cached basis stays immutable
	// until the next transformed trace, including the result rotation.
	const float *forward = local->lastAxis[0];
	const float *left = local->lastAxis[1];
	const float *up = local->lastAxis[2];
#endif

	// rotate start and end into the models frame of reference
	if ( model != BOX_MODEL_HANDLE &&
		(angles[0] || angles[1] || angles[2]) ) {
		rotated = qtrue;
	} else {
		rotated = qfalse;
	}

	halfwidth = symetricSize[ 1 ][ 0 ];
	halfheight = symetricSize[ 1 ][ 2 ];

	sphere.use = cylinder;
	sphere.radius = ( halfwidth > halfheight ) ? halfheight : halfwidth;
	t = halfheight - sphere.radius;

	if ( rotated ) {
		// rotation on trace line (start-end) instead of rotating the bmodel
		// NOTE: This is still incorrect for bounding boxes because the actual bounding
		//		 box that is swept through the model is not rotated. We cannot rotate
		//		 the bounding box or the bmodel because that would make all the brush
		//		 bevels invalid.
		//		 However this is correct for capsules since a capsule itself is rotated too.
#ifdef ALICE_VITA
		// Moving models are queried many times between pose updates.
		// Keep the full input bits, including signed zeros.
		if ( !local->haveAxis || memcmp( angles, local->lastAngles, sizeof(vec3_t) ) ) {
			VectorCopy( angles, local->lastAngles );
			AngleVectors( angles, local->lastAxis[0], local->lastAxis[1], local->lastAxis[2] );
			local->haveAxis = 1;
		}
#else
		AngleVectors( angles, forward, left, up );
#endif

		VectorCopy( start_l, temp );
		start_l[0] = DotProduct( temp, forward );
		start_l[1] = DotProduct( temp, left );
		start_l[2] = DotProduct( temp, up );

		VectorCopy( end_l, temp );
		end_l[0] = DotProduct( temp, forward );
		end_l[1] = DotProduct( temp, left );
		end_l[2] = DotProduct( temp, up );

		// rotated sphere offset for capsule
		sphere.offset[0] = t * forward[ 2 ];
		sphere.offset[1] = t * left[ 2 ];
		sphere.offset[2] = t * up[ 2 ];
	}
	else {
		VectorSet( sphere.offset, 0, 0, t );
	}

	// sweep the box through the model
#ifdef ALICE_VITA
	if ( model && local->traceBounded ) {
		for ( i = 0; i < 3; ++i ) {
			float extent = symetricSize[1][i];
			// Only skip when recentering in CM_BoxTrace is exact. Keep
			// the unrotated box for position tests and include both
			// rotated capsule endpoints for sweeps.
			if ( extent != -symetricSize[0][i] || extent < 0 ) continue;
			if ( cylinder ) {
				float cap = sphere.radius + fabsf( sphere.offset[i] );
				if ( cap > extent ) extent = cap;
			}
			if ( extent > 65536 ) continue;
			// One full unit covers the 1/8-unit clip epsilon as well
			// as float rounding at the largest supported local extent.
			float lo = local->traceMin[i] - extent - 1;
			float hi = local->traceMax[i] + extent + 1;
			if ( ( start_l[i] < lo && end_l[i] < lo ) ||
			     ( start_l[i] > hi && end_l[i] > hi ) ) {
#ifdef ALICE_VITA_VERIFY_TRACES
				++verifiedBounds;
				CM_BoxTrace( &trace, start_l, end_l, symetricSize[0], symetricSize[1], model, brushmask, cylinder );
				if ( trace.startsolid || trace.allsolid || trace.fraction != 1 || trace.contents ) {
					Com_Error( ERR_FATAL, "Vita bound missed model %d on axis %d", model, i );
				}
#endif
				Com_Memset( &trace, 0, sizeof( trace ) );
				trace.fraction = 1;
				goto finishTrace;
			}
		}
	}
	// Temporary entity hulls are mutable. A single cheap brush also
	// rarely amortises looking up and storing a full local trace.
	if ( model > 0 && model < BOX_MODEL_HANDLE && model < cm.numSubModels &&
	     local->leaf.numLeafBrushes + local->leaf.numLeafSurfaces >= 4 ) {
		unsigned slot = CM_WorldRaySlot( start_l, end_l, brushmask ) ^
		                ((unsigned)model * 97u) ^ ((unsigned)cylinder * 11u);
		inlineSweep_t *p = &inlineSweeps[slot & 511u];
		int curves = cm_noCurves->integer, clip = cm_playerCurveClip->integer;
		int match = CM_VitaInlineMatch( p, model, brushmask, curves, clip, start_l, end_l,
		                                symetricSize, &sphere );
#ifdef ALICE_VITA_VERIFY_TRACES
		++checkedInline;
#else
		if ( match ) {
			trace = p->hit;
			goto finishTrace;
		}
#endif
		// CM_BoxTrace clears the global sphere.use upon returning.
		sphere_t cap = sphere;
		CM_BoxTrace( &trace, start_l, end_l, symetricSize[0], symetricSize[1], model, brushmask, cylinder );
#ifdef ALICE_VITA_VERIFY_TRACES
		if ( match ) {
			++verifiedInline;
			if ( memcmp( &p->hit, &trace, sizeof(trace) ) )
				Com_Error( ERR_FATAL, "Vita local trace diverged for model %d", model );
		}
#endif
		CM_VitaInlineStore( p, model, brushmask, curves, clip, start_l, end_l,
		                    symetricSize, &cap, &trace );
		goto finishTrace;
	}
#endif
	CM_BoxTrace( &trace, start_l, end_l, symetricSize[0], symetricSize[1], model, brushmask, cylinder );
#ifdef ALICE_VITA
finishTrace:
#endif
	sphere.use = qfalse;

	// if the bmodel was rotated and there was a collision
	if ( rotated && trace.fraction != 1.0 ) {
		// rotation of bmodel collision plane
		VectorCopy( trace.plane.normal, temp );
		trace.plane.normal[0] = forward[0] * temp[0] + left[0] * temp[1] + up[0] * temp[2];
		trace.plane.normal[1] = forward[1] * temp[0] + left[1] * temp[1] + up[1] * temp[2];
		trace.plane.normal[2] = forward[2] * temp[0] + left[2] * temp[1] + up[2] * temp[2];
	}

	// re-calculate the end position of the trace because the trace.endpos
	// calculated by CM_Trace could be rotated and have an offset
	trace.endpos[0] = start[0] + trace.fraction * (end[0] - start[0]);
	trace.endpos[1] = start[1] + trace.fraction * (end[1] - start[1]);
	trace.endpos[2] = start[2] + trace.fraction * (end[2] - start[2]);

	*results = trace;
}
