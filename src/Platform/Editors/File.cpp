#include "Platform/File.h"

#include <stdlib.h>
#include <string.h>

namespace platform {

bool PLATFORM_CALL resolvePath(const char* path, char* buffer, size_t size)
{
    if (strlen(path) >= size)
        return false;
    strcpy(buffer, path);
    return true;
}

std::string PLATFORM_CALL absolutePath(const char* path)
{
    char absolute[_MAX_PATH];
    return _fullpath(absolute, path, sizeof(absolute)) ? absolute : path;
}

FILE* PLATFORM_CALL openFile(const char* path, const char* mode)
{
    return fopen(path, mode);
}

// The game draws on the display itself here, so the player has already
// seen it.
void PLATFORM_CALL beforeLoading()
{
}

}
