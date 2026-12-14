#pragma once

#include <strings.h>

#define VITA_DATA_DIR "ux0:data/alice-decomp"
#define __cdecl
#define __stdcall
#ifndef __fastcall
#define __fastcall
#endif
#define __declspec(attr)
#define __debugbreak() __builtin_trap()
#define __forceinline static inline
#define _vsnprintf vsnprintf
#define _snprintf snprintf
#define stricmp strcasecmp
#define _stricmp strcasecmp
#define strnicmp strncasecmp
#define _strnicmp strncasecmp
#define strcmpi strcasecmp
#define _strdup strdup
#define _alloca alloca
#define __int64 long long
