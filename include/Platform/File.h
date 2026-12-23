#ifndef HOMM3_PLATFORM_FILE_H
#define HOMM3_PLATFORM_FILE_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>

// The game names its files the way Windows does: with either separator
// and in any letter case, as in ".\DATA\h3bitmap.lod" for the file
// installed as "Data/H3bitmap.lod". Shared game code opens such a path
// with openFile. On Windows both calls are the C runtime's own, inline
// here, so the Windows builds compile no additional unit.
//
//     game path     .\DATA\h3bitmap.lod
//     components    .   DATA       h3bitmap.lod
//     on disk       .   Data       H3bitmap.lod      (one match each)
namespace platform {

#ifdef _WIN32

inline bool resolvePath(const char* path, char* buffer, size_t size)
{
    if (strlen(path) >= size)
        return false;
    strcpy(buffer, path);
    return true;
}

inline FILE* openFile(const char* path, const char* mode)
{
    return fopen(path, mode);
}

// The game is about to load an item of an archive. The Windows game drew
// on the screen itself, so that what it drew before loading was seen.
inline void beforeLoading()
{
}

#else

// Writes the host spelling of path into buffer. Backslashes become
// slashes. Each component takes the spelling that exists in its
// directory: the exact one first, otherwise the only one that differs
// in ASCII letter case. The result is false when a component is missing
// or ambiguous; the rest of the path then keeps the spelling it was
// given, which is the name a new file is created under. It is also
// false when the result does not fit in size bytes.
bool resolvePath(const char* path, char* buffer, size_t size);

// fopen of the resolved path, with fopen's modes.
FILE* openFile(const char* path, const char* mode);

void beforeLoading();

#endif

}

#endif
