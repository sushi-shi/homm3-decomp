#include "Platform/Folder.h"

#include <direct.h>
#include <io.h>
#include <string.h>

namespace platform {

namespace {

void copyFound(const _finddata_t& from, FoundFile* to)
{
    strcpy(to->name, from.name);
    to->time_write = static_cast<i32>(from.time_write);
}

}

void PLATFORM_CALL currentFolder(char* buffer, size_t size)
{
    _getcwd(buffer, static_cast<i32>(size));
}

bool PLATFORM_CALL changeFolder(const char* path)
{
    return _chdir(path) == 0;
}

intptr_t PLATFORM_CALL findFirst(const char* pattern, FoundFile* found)
{
    _finddata_t data;
    const intptr_t search = _findfirst(const_cast<char*>(pattern), &data);
    if (search != -1)
        copyFound(data, found);
    return search;
}

bool PLATFORM_CALL findNext(intptr_t search, FoundFile* found)
{
    _finddata_t data;
    if (_findnext(search, &data) != 0)
        return false;
    copyFound(data, found);
    return true;
}

void PLATFORM_CALL closeFind(intptr_t search)
{
    _findclose(search);
}

bool PLATFORM_CALL fileExists(const char* path)
{
    return _access(path, 0) == 0;
}

bool PLATFORM_CALL deleteFile(const char* path)
{
    return DeleteFileA(path) != 0;
}

bool PLATFORM_CALL diskSpace(u32* sectorsPerCluster, u32* bytesPerSector,
                             u32* freeClusters, u32* totalClusters)
{
    DWORD sectors;
    DWORD bytes;
    DWORD freeCount;
    DWORD totalCount;
    if (!GetDiskFreeSpaceA(NULL, &sectors, &bytes, &freeCount, &totalCount))
        return false;
    *sectorsPerCluster = sectors;
    *bytesPerSector = bytes;
    *freeClusters = freeCount;
    *totalClusters = totalCount;
    return true;
}

}
