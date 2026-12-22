#ifndef HOMM3_PLATFORM_GZFILE_H
#define HOMM3_PLATFORM_GZFILE_H

#include <zlib.h>

// zlib's gzopen of a game path (File.h): saved games, maps and campaigns.
// On Windows it is zlib's own call; elsewhere the path is resolved first
// and zlib reads the open file.
namespace platform {

#ifdef _WIN32

inline gzFile openGzFile(const char* path, const char* mode)
{
    return gzopen(path, mode);
}

#else

gzFile openGzFile(const char* path, const char* mode);

#endif

}

#endif
