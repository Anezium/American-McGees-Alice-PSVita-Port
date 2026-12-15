// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// For finite, ordered bounds the extreme dot products come from opposite
// corners. Preserve the same multiply and add order as DotProduct.
static inline float R_BoxDot( const float bounds[2][3], const float *normal, int farthest ) {
	return bounds[farthest ^ (normal[0] < 0)][0] * normal[0]
	     + bounds[farthest ^ (normal[1] < 0)][1] * normal[1]
	     + bounds[farthest ^ (normal[2] < 0)][2] * normal[2];
}
