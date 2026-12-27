// Temporary: the Microsoft C runtime names that shared sources use
// without a header of their own (on Windows <string.h> and <stdlib.h>
// declare them). The builds other than Windows include this file ahead of every
// shared game source. Each name keeps the Microsoft behaviour in the C
// locale, which is the only one the game runs in.
#ifndef HOMM3_PLATFORM_WIN32SHIM_MSVCRT_H
#define HOMM3_PLATFORM_WIN32SHIM_MSVCRT_H

#include <stddef.h>

#include "fixed_ints.h"

#ifdef _WIN32
// Windows over SDL3 has the runtime itself. Only the paths are the port's.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef _fullpath
#define _fullpath homm3_fullpath
#ifdef __cplusplus
extern "C"
#endif
char* homm3_fullpath(char* buffer, const char* path, size_t size);

#define WINAPI
#define APIENTRY
#define CALLBACK
#define PASCAL
#define FAR
#define NEAR
#define CONST const
#define VOID void
#else

#ifdef __cplusplus
extern "C" {
#endif

// Compare after folding A to Z to lower case, so '_' sorts before the
// letters. LOD directories are sorted this way.
i32 _stricmp(const char* left, const char* right);
i32 stricmp(const char* left, const char* right);
i32 _strcmpi(const char* left, const char* right);
i32 strcmpi(const char* left, const char* right);
char* _strrev(char* text);
char* strrev(char* text);

// Writes the absolute form of path to buffer: relative to the current
// directory, with "." and ".." removed and backslashes turned into
// slashes. A trailing separator stays. Nothing on disk is consulted.
char* _fullpath(char* buffer, const char* path, size_t size);

#ifdef __cplusplus
}
#endif

// Calling conventions. Every unit is compiled from source by one
// compiler, so they only have to agree among themselves.
#define __cdecl
#define _cdecl
#define __stdcall
#define _stdcall
#define __fastcall
#define _fastcall
#define __thiscall
#define WINAPI
#define APIENTRY
#define CALLBACK
#define PASCAL
#define FAR
#define NEAR
#define CONST const
#define VOID void

// Microsoft's sized integer keyword.
#define __int64 long long
#define _int64 long long
#define __int32 int
#define __int16 short
#define __int8 char

// <stdlib.h> names.
#define _MAX_DRIVE 3
#define _MAX_DIR 256
#define _MAX_FNAME 256
#define _MAX_EXT 256

#ifdef __cplusplus
extern "C" {
#endif
char* _itoa(i32 value, char* buffer, i32 radix);
char* itoa(i32 value, char* buffer, i32 radix);
char* _ltoa(i32 value, char* buffer, i32 radix);
char* _ultoa(u32 value, char* buffer, i32 radix);
char* _strupr(char* text);
char* strupr(char* text);
char* _strlwr(char* text);
char* strlwr(char* text);
i32 _strnicmp(const char* left, const char* right, size_t count);
i32 strnicmp(const char* left, const char* right, size_t count);
i32 _memicmp(const void* left, const void* right, size_t count);
char* _strdup(const char* text);
void _splitpath(const char* path, char* drive, char* directory, char* name, char* extension);
void _makepath(char* path, const char* drive, const char* directory, const char* name,
               const char* extension);
i32 _snprintf(char* buffer, size_t count, const char* format, ...);
#ifdef __cplusplus
}
#endif

#define _MAX_PATH 260
#define __max(a, b) (((a) > (b)) ? (a) : (b))
#define __min(a, b) (((a) < (b)) ? (a) : (b))

#endif

#endif
