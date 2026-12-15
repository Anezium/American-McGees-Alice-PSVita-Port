// SPDX-License-Identifier: GPL-2.0-only
#pragma once

void VitaMusic_Init(void);
void VitaMusic_FreeSongs(void);
void VitaMusic_Register(int index, const char *path);
void VitaMusic_Mix(short *samples, int frames);
void VitaMusic_Update(void);
void VitaMusic_Stop(qboolean music);
void VitaMusic_Shutdown(void);
void VitaMusic_Report(void);
