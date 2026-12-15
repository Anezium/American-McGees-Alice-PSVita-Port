// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Only the private qualification SELF links these scenarios.
int Vita_TrialInit(const char *request, char *map);
int Vita_TrialFrame(void);
void Vita_TrialPad(SceCtrlData *pad);
