// Temporary: the runtime's folder calls. The game's current folder is the
// shim's own, so that a game path names a file in either root of the
// game's file system (src/Platform/Win32Shim/io.cpp); the process's
// working folder does not change.
#ifndef HOMM3_PLATFORM_WIN32SHIM_DIRECT_H
#define HOMM3_PLATFORM_WIN32SHIM_DIRECT_H

#include <stddef.h>
#include <unistd.h>

#ifdef __cplusplus
extern "C" {
#endif
int _mkdir(const char* path);
int _chdir(const char* path);
char* _getcwd(char* buffer, size_t size);
#ifdef __cplusplus
}
#endif

#define chdir _chdir
#define getcwd _getcwd

#endif
