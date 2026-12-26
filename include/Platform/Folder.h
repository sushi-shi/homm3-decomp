#ifndef HOMM3_PLATFORM_FOLDER_H
#define HOMM3_PLATFORM_FOLDER_H

#include <stddef.h>

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's current folder, the names in a folder and what can be done to
// a file by name. Paths are game paths (File.h). The current folder is the
// platform's own, and a listing merges the player's folder with the
// installed game.
namespace platform {

struct FoundFile {
    char name[260];
    // Seconds since 1970.
    i32 time_write;
    u32 size;
};

void PLATFORM_CALL currentFolder(char* buffer, size_t size);
bool PLATFORM_CALL changeFolder(const char* path);

// The first name that matches a pattern such as "*.h3m", and a search for
// the others; -1 if there is none.
intptr_t PLATFORM_CALL findFirst(const char* pattern, FoundFile* found);
bool PLATFORM_CALL findNext(intptr_t search, FoundFile* found);
void PLATFORM_CALL closeFind(intptr_t search);

// While one of these exists, files are looked up in folders as they were when
// the first name was looked for in each. A list of many files is read so: a
// name that is not there as it is spelled costs a look through the whole
// folder. Nothing may be created or deleted meanwhile. One inside another
// changes nothing.
class RememberedFolders {
public:
    RememberedFolders();
    ~RememberedFolders();

private:
    RememberedFolders(const RememberedFolders&);
    RememberedFolders& operator=(const RememberedFolders&);
};

bool PLATFORM_CALL fileExists(const char* path);
bool PLATFORM_CALL deleteFile(const char* path);

// The current drive; its free bytes are the product of the first three.
bool PLATFORM_CALL diskSpace(u32* sectorsPerCluster, u32* bytesPerSector,
                             u32* freeClusters, u32* totalClusters);

}

#endif
