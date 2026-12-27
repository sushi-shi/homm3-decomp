// The POSIX names that the platform layer uses and MinGW-w64 lacks or spells
// in another way. Only the C++ of the WindowsSdl3 build includes this file.
#ifndef HOMM3_WINDOWSSDL3_POSIX_H
#define HOMM3_WINDOWSSDL3_POSIX_H

#include <io.h>
#include <direct.h>
#include <stdlib.h>
#include <time.h>

// The permissions have no meaning here.
inline int mkdir(const char* path, int) { return ::_mkdir(path); }

inline int setenv(const char* name, const char* value, int) { return ::_putenv_s(name, value); }
inline int unsetenv(const char* name) { return ::_putenv_s(name, ""); }

// Reads at a place of its own and leaves the descriptor's where it is.
ssize_t pread(int descriptor, void* buffer, size_t size, long long offset);

#endif
