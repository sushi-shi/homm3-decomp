#ifndef HOMM3_PLATFORM_OPENFILE_H
#define HOMM3_PLATFORM_OPENFILE_H

#include "Platform/Utf8.h"
#include <stddef.h>

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's open files other than the C library's streams (File.h): the
// archives of sound and video and winfile.cpp's binary files, and the
// descriptors of the C runtime with which saved games go over the network.
// Paths are game paths (File.h).
namespace platform {

// A file's time of change, and the same in local time for the player.
struct FileDate {
    i32 year;
    i32 month;
    i32 day;
    i32 hour;
    i32 minute;
};

// 100 ns units since 1601, as saved-game headers send it.
struct FileTime {
    u32 low;
    u32 high;
};

// What seekFile counts from.
enum SeekOrigin { seekBegin = 0, seekCurrent = 1, seekEnd = 2 };

typedef void* FileHandle;

const FileHandle noFile = reinterpret_cast<FileHandle>(-1);

// Opens an existing file to be read from one end to the other or, like
// an archive, in long runs; noFile if there is none.
FileHandle PLATFORM_CALL openForReading(utf8::View path);

// access holds the bits of winfile.h's FileMode. An existing file keeps
// its contents; create makes a new one and fails if it exists.
FileHandle PLATFORM_CALL openForAccess(utf8::View path, u32 access, bool create);
void PLATFORM_CALL closeFile(FileHandle file);

// done becomes the number of bytes read, fewer than size at the end.
bool PLATFORM_CALL readFile(FileHandle file, void* data, u32 size, u32* done);
bool PLATFORM_CALL writeFile(FileHandle file, const void* data, u32 size, u32* done);

// Returns the new position.
u32 PLATFORM_CALL seekFile(FileHandle file, i32 distance, SeekOrigin origin);

void PLATFORM_CALL getFileTime(FileHandle file, FileTime* changed);
FileDate PLATFORM_CALL localFileDate(const FileTime& changed);

// The runtime's descriptors: -1 if the file cannot be opened or made.
i32 PLATFORM_CALL openDescriptor(utf8::View path);
i32 PLATFORM_CALL createDescriptor(utf8::View path);
i32 PLATFORM_CALL readDescriptor(i32 descriptor, void* data, u32 size);
i32 PLATFORM_CALL writeDescriptor(i32 descriptor, const void* data, u32 size);
void PLATFORM_CALL closeDescriptor(i32 descriptor);

}

#endif
