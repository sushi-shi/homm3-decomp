// zlib is compiled for the fastcall convention, as in the original, and so
// is this file.
#include "Platform/GzFile.h"

namespace platform {

gzFile PLATFORM_CALL openGzFile(const char* path, const char* mode)
{
    return gzopen(path, mode);
}

}
