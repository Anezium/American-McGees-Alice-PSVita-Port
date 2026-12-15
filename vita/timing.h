// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Timings are inclusive. Reads and diagnostic output can occur inside any
// of the other phases. Only the private device harness links these probes.
typedef struct {
    unsigned server, client, screen, backend, audio, log, reads, longest;
    unsigned view, world;
    char file[96];
} VitaFrameCost;

extern VitaFrameCost vita_cost;
