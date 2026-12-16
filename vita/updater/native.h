#pragma once
#include "update.h"

int Vita_UpdateStart(void);
int Vita_UpdatePoll(int enabled, const char *language);
int up_check(Release *release);
int up_fetch(const Release *release, const char *path);
void up_progress(int value);
