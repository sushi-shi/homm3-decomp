#ifndef HOMM3_PLATFORM_FOLDER_H
#define HOMM3_PLATFORM_FOLDER_H

#include <stddef.h>

#include <string>

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/OpenFile.h"

// The game's current folder, the names in a folder and what can be done to
// a file by name. Paths are game paths (File.h). On Linux, a Mac and the web the
// current folder is the platform's own, and a listing merges the player's
// folder with the installed game.
namespace platform {

struct FoundFile {
    char name[260];
    // Seconds since 1970.
    i32 time_write;
    // The same moment as getFileTime gives it for the open file.
    FileTime changed;
    // Where the host has the file, so that opening it needs no search. Empty
    // on Windows, which searches by itself.
    std::string hostPath;
    // The date on the disk, which a replay does not show, and the size.
    i64 written;
    i64 size;
};

// Whether the file has not been written between two listings, going by its
// place, date and size.
bool PLATFORM_CALL isUnchanged(const FoundFile& before, const FoundFile& now);

void PLATFORM_CALL currentFolder(char* buffer, size_t size);
bool PLATFORM_CALL changeFolder(const char* path);

// The first name that matches a pattern such as "*.h3m", and a search for
// the others; -1 if there is none.
intptr_t PLATFORM_CALL findFirst(const char* pattern, FoundFile* found);
bool PLATFORM_CALL findNext(intptr_t search, FoundFile* found);
void PLATFORM_CALL closeFind(intptr_t search);

bool PLATFORM_CALL fileExists(const char* path);
bool PLATFORM_CALL deleteFile(const char* path);

// The current drive; its free bytes are the product of the first three.
bool PLATFORM_CALL diskSpace(u32* sectorsPerCluster, u32* bytesPerSector,
                             u32* freeClusters, u32* totalClusters);

}

#endif
