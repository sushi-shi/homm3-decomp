#ifndef HOMM3_PLATFORM_GZFILE_H
#define HOMM3_PLATFORM_GZFILE_H

#include "Platform/Utf8.h"
#include <zlib.h>

#include "PlatformTypes.h"

// zlib's gzopen of a game path (File.h): saved games, maps and campaigns.
namespace platform {

gzFile PLATFORM_CALL openGzFile(utf8::View path, const char* mode);

}

#endif
