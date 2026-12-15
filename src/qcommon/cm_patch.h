#ifndef __CM_PATCH_H__
#define __CM_PATCH_H__

#define	MAX_FACETS			1024
#define	MAX_PATCH_PLANES	4096

typedef struct {
	float	plane[4];
	int		signbits;		// signx + (signy<<1) + (signz<<2), used as lookup during collision
} patchPlane_t;

typedef struct {
	int			surfacePlane;
	int			numBorders;		// 3 or four + 6 axial bevels + 4 or 3 * 4 edge bevels
	int			borderPlanes[4+6+16];
	int			borderInward[4+6+16];
	qboolean	borderNoAdjust[4+6+16];
} facet_t;

typedef struct patchCollide_s {
	vec3_t	bounds[2];
	int		numPlanes;			// surface planes plus edge planes
	patchPlane_t	*planes;
	int		numFacets;
	facet_t	*facets;
#ifdef ALICE_VITA
	vitaTraceBox_t	*facetSweep;
	vec3_t	sweep[2];			// Conservative bounds from the final facet equations
#endif
} patchCollide_t;


#define	MAX_GRID_SIZE	129

typedef struct {
	int			width;
	int			height;
	qboolean	wrapWidth;
	qboolean	wrapHeight;
	vec3_t	points[MAX_GRID_SIZE][MAX_GRID_SIZE];	// [width][height]
} cGrid_t;

#define	PLANE_TRI_EPSILON	0.1
#define	WRAP_POINT_EPSILON	0.1

#endif
