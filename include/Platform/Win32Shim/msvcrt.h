// Temporary: the Microsoft C runtime names that shared sources use
// without a header of their own (on Windows <string.h> and <stdlib.h>
// declare them). The POSIX build includes this file ahead of every
// shared game source. Each name keeps the Microsoft behaviour in the C
// locale, which is the only one the game runs in.
#ifndef HOMM3_PLATFORM_WIN32SHIM_MSVCRT_H
#define HOMM3_PLATFORM_WIN32SHIM_MSVCRT_H

#ifdef _WIN32
#error "The Win32 shim is for hosts without the Microsoft C runtime"
#endif

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Compare after folding A to Z to lower case, so '_' sorts before the
// letters. LOD directories are sorted this way.
int _stricmp(const char* left, const char* right);
int stricmp(const char* left, const char* right);
int _strcmpi(const char* left, const char* right);

// Writes the absolute form of path to buffer: relative to the current
// directory, with "." and ".." removed and backslashes turned into
// slashes. A trailing separator stays. Nothing on disk is consulted.
char* _fullpath(char* buffer, const char* path, size_t size);

#ifdef __cplusplus
}
#endif

// The default calling convention of every host compiler.
#define __cdecl

#define _MAX_PATH 260
#define __max(a, b) (((a) > (b)) ? (a) : (b))
#define __min(a, b) (((a) < (b)) ? (a) : (b))

#endif
