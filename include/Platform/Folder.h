#ifndef HOMM3_PLATFORM_FOLDER_H
#define HOMM3_PLATFORM_FOLDER_H

// The game's current folder, the names in a folder and what can be done to
// a file by name. Paths are game paths (File.h). On Windows each function
// is the original call, inline here; elsewhere the current folder is the
// platform's own, and a listing merges the player's folder with the
// installed game (src/Platform/Posix/Folder.cpp).
#include <stddef.h>

#include "fixed_ints.h"

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <io.h>
#endif

namespace platform {

#ifdef _WIN32

// Holds name and time_write among others.
typedef struct _finddata_t FoundFile;

inline void currentFolder(char* buffer, size_t size)
{
    _getcwd(buffer, size);
}

inline bool changeFolder(const char* path)
{
    return _chdir(path) == 0;
}

// The first name that matches a pattern such as "*.h3m", and a search for
// the others; -1 if there is none.
inline i32 findFirst(const char* pattern, FoundFile* found)
{
    return _findfirst(pattern, found);
}

inline bool findNext(i32 search, FoundFile* found)
{
    return _findnext(search, found) == 0;
}

inline void closeFind(i32 search)
{
    _findclose(search);
}

inline bool fileExists(const char* path)
{
    return _access(path, 0) == 0;
}

inline bool deleteFile(const char* path)
{
    return DeleteFileA(path) != 0;
}

// The current drive; its free bytes are the product of the first three.
inline bool diskSpace(u32* sectorsPerCluster, u32* bytesPerSector,
                      u32* freeClusters, u32* totalClusters)
{
    return GetDiskFreeSpaceA(NULL, sectorsPerCluster, bytesPerSector, freeClusters,
        totalClusters) != 0;
}

#else

struct FoundFile {
    char name[260];
    // Seconds since 1970.
    i32 time_write;
};

void currentFolder(char* buffer, size_t size);
bool changeFolder(const char* path);
i32 findFirst(const char* pattern, FoundFile* found);
bool findNext(i32 search, FoundFile* found);
void closeFind(i32 search);
bool fileExists(const char* path);
bool deleteFile(const char* path);
bool diskSpace(u32* sectorsPerCluster, u32* bytesPerSector,
               u32* freeClusters, u32* totalClusters);

#endif

}

#endif
