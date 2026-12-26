// zlib is compiled for the fastcall convention, as in the original, and so
// is this file.
#include "Platform/GzFile.h"

namespace platform {

gzFile PLATFORM_CALL openGzFile(const char* path, const char* mode)
{
    return gzopen(path, mode);
}

gzFile PLATFORM_CALL openGzFile(const char* path, FileStart* start)
{
    const FileHandle file = openForReading(path);
    if (file == noFile)
        return NULL;
    getFileTime(file, &start->changed);
    if (!readFile(file, start->bytes, sizeof(start->bytes), &start->count))
        start->count = 0;
    closeFile(file);
    return gzopen(path, "rb");
}

}
