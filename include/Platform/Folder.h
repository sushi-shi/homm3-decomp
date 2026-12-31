#ifndef HOMM3_PLATFORM_FOLDER_H
#define HOMM3_PLATFORM_FOLDER_H

#include <stddef.h>
#include <string>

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
    bool directory;
};

void PLATFORM_CALL currentFolder(char* buffer, size_t size);
bool PLATFORM_CALL changeFolder(const char* path);

// The folder of a game path among the player's own files, as the system names
// it. It is made if it is not there, so that a dialog of the system can start
// in it, unless makes is false.
std::string PLATFORM_CALL playersFolder(const char* path, bool makes = true);
// The same folder of the installed game.
std::string PLATFORM_CALL installedFolder(const char* path);

// The first name that matches a pattern such as "*.h3m", and a search for
// the others; -1 if there is none.
intptr_t PLATFORM_CALL findFirst(const char* pattern, FoundFile* found);
bool PLATFORM_CALL findNext(intptr_t search, FoundFile* found);
void PLATFORM_CALL closeFind(intptr_t search);

bool PLATFORM_CALL fileExists(const char* path);
bool PLATFORM_CALL deleteFile(const char* path);

// Gives a file of the player's another name in the player's folder. A file
// that has the name already is replaced at once: there is no moment without one.
bool PLATFORM_CALL replaceFile(const char* path, const char* replaced);

// Whether two names are of one file. They can differ in the case of the letters
// where the system does not mind it.
bool PLATFORM_CALL isSameFile(const char* path, const char* other);

// Whether the file is one of the installed game's, which the game only reads.
bool PLATFORM_CALL fileIsInstalled(const char* path);

// Whether the file is there and may be changed: it is not one of the installed
// game's, and nobody made it read-only. A new file can take the place of any
// other, so a program that respects this asks first.
bool PLATFORM_CALL fileIsWritable(const char* path);

// Makes a file in the player's folder, if it is not there, and holds it until
// the program ends. False if a program holds it already: two that would write
// the same files agree in this way who does.
bool PLATFORM_CALL holdFile(const char* path);

// Writes a whole file of the player's. It lies beside the old one under the
// name "Gem.h3c.new" until all of it is written, and then takes the old one's
// place and its permissions. A link stays, and the file that it points to is
// written, unless that is one of the installed game's. False with errno set if
// it cannot, and the old one is as it was.
bool PLATFORM_CALL writeWholeFile(const char* path, const std::string& data);

// The current drive; its free bytes are the product of the first three.
bool PLATFORM_CALL diskSpace(u32* sectorsPerCluster, u32* bytesPerSector,
                             u32* freeClusters, u32* totalClusters);

}

#endif
