// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Private clientTrace mode for ordinary lens flares only. The caller
// observes visibility, never the closest contact, normal or entity.
// Portal-sky flares need the nearest surface flags and must not opt in.
#define VITA_CLIP_LENS ( CLIP_ENTITIES | 8 )
