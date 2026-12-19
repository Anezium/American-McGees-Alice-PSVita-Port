// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Timings are inclusive. Reads and diagnostic output can occur inside any
// of the other phases. Only the private device harness links these probes.
typedef struct {
    unsigned server, client, screen, backend, audio, log, reads, longest;
    unsigned view, world;
    unsigned scene, brush, tiki, skel, mesh, batch, sky, draw, count;
    unsigned snapshot, predict, entities, temp, marks, beams;
    unsigned cg_trace, cg_traces, cg_contents, cg_points;
    unsigned modelanim, emitter, splash, update, rope, fragments, mark_calls;
    unsigned face, grid, triangles, poly, sprite, pack;
    unsigned begin, light, transform, orient, flares, shadow, swap;
    unsigned add_entity, add_sprite, count_sprite, count_face, count_grid;
    float forward[3];
    char file[96];
} VitaFrameCost;

extern VitaFrameCost vita_cost;
void Vita_TraceDetails(int enable);
void Vita_TimeScene(int active);
