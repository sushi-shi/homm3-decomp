#ifndef HOMM3_PLATFORM_GZFILE_H
#define HOMM3_PLATFORM_GZFILE_H

#include <zlib.h>

#include "PlatformTypes.h"
#include "Platform/Folder.h"

// zlib's gzopen of a game path (File.h): saved games, maps and campaigns.
namespace platform {

gzFile PLATFORM_CALL openGzFile(const char* path, const char* mode);
// The same for reading a file of a listing (Folder.h), whose game path is
// path, without searching for it again.
gzFile PLATFORM_CALL openFoundGzFile(const FoundFile& found, const char* path);

}

#endif
