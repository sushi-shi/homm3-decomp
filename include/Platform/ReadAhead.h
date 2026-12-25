#ifndef HOMM3_PLATFORM_READAHEAD_H
#define HOMM3_PLATFORM_READAHEAD_H

#include <string>
#include <vector>

#include "PlatformTypes.h"
#include "Platform/Folder.h"

// Reads listed files beside the game, so that a slow disk and long files do
// not hold up the window that lists them.
//
//     game     startReadAhead   readAhead 2, 1, 0        takeRead 0
//     beside                    |-- 0 --|-- 1 --|-- 2 --|
//                               read, run
namespace platform {

// What becomes of a file.
class FileWork {
public:
    virtual ~FileWork() {}
    // Runs beside the game, so it uses nothing that the game changes. data is
    // empty when the file cannot be read.
    virtual void run(const std::string& data) = 0;
};

// Files are known by their places in the list from here on. newWork runs beside
// the game too. False where the host does nothing beside the game, which then
// reads by itself.
bool PLATFORM_CALL startReadAhead(const std::vector<FoundFile>& files, FileWork* (*newWork)());
// This one next, before those that were asked for earlier.
void PLATFORM_CALL readAhead(i32 file);
bool PLATFORM_CALL isReadAhead(i32 file);
// Hands over what became of the file, for the caller to delete. NULL when it
// is not ready; it is not worked on any more then, unless that has begun.
FileWork* PLATFORM_CALL takeRead(i32 file);
// Waits for the file in work, and forgets the others.
void PLATFORM_CALL endReadAhead();

}

#endif
