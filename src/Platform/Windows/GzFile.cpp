// zlib is compiled for the fastcall convention, as in the original, and so
// is this file.
#include "Platform/GzFile.h"
#include "Platform/ReadAhead.h"

namespace platform {

gzFile PLATFORM_CALL openGzFile(const char* path, const char* mode)
{
    return gzopen(path, mode);
}

gzFile PLATFORM_CALL openFoundGzFile(const FoundFile&, const char* path)
{
    return gzopen(path, "rb");
}

// The game reads by itself, as the original did.
bool PLATFORM_CALL startReadAhead(const std::vector<FoundFile>&, FileWork* (*)())
{
    return false;
}
void PLATFORM_CALL readAhead(i32) {}
bool PLATFORM_CALL isReadAhead(i32) { return false; }
FileWork* PLATFORM_CALL takeRead(i32) { return NULL; }
void PLATFORM_CALL endReadAhead() {}

}
