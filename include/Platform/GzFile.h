#ifndef HOMM3_PLATFORM_GZFILE_H
#define HOMM3_PLATFORM_GZFILE_H

#include <zlib.h>

#include "OpenFile.h"
#include "PlatformTypes.h"

// zlib's gzopen of a game path (File.h): saved games, maps and campaigns.
namespace platform {

gzFile PLATFORM_CALL openGzFile(const char* path, const char* mode);

// What a file says before anything is unpacked.
struct FileStart {
    FileTime changed;
    char bytes[10];     // the header of a gzip file
    u32 count;          // of these, fewer for a shorter file
};

// Opens a file to be read and tells its start. The game opens it once for all
// of it, which on a slow card is most of the time; the editors open it twice.
gzFile PLATFORM_CALL openGzFile(const char* path, FileStart* start);

}

#endif
