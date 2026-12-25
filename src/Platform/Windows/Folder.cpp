#include "Platform/Folder.h"

#include <direct.h>
#include <io.h>
#include <string.h>

namespace platform {

namespace {

// Windows' own search, whose dates are those that getFileTime gives.
void copyFound(const WIN32_FIND_DATAA& from, FoundFile* to)
{
    // Both count from 1601, in units of 100 ns.
    const i64 start1970 = static_cast<i64>(116444736) * 1000000000;
    const i64 units = (static_cast<i64>(from.ftLastWriteTime.dwHighDateTime) << 32)
        | from.ftLastWriteTime.dwLowDateTime;
    strcpy(to->name, from.cFileName);
    to->time_write = static_cast<i32>((units - start1970) / 10000000);
    to->changed.low = from.ftLastWriteTime.dwLowDateTime;
    to->changed.high = from.ftLastWriteTime.dwHighDateTime;
    to->written = units;
    to->size = (static_cast<i64>(from.nFileSizeHigh) << 32) | from.nFileSizeLow;
}

}

bool PLATFORM_CALL isUnchanged(const FoundFile& before, const FoundFile& now)
{
    return before.written == now.written && before.size == now.size;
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
    WIN32_FIND_DATAA data;
    const HANDLE search = FindFirstFileA(pattern, &data);
    if (search == INVALID_HANDLE_VALUE)
        return -1;
    copyFound(data, found);
    return reinterpret_cast<intptr_t>(search);
}

bool PLATFORM_CALL findNext(intptr_t search, FoundFile* found)
{
    WIN32_FIND_DATAA data;
    if (!FindNextFileA(reinterpret_cast<HANDLE>(search), &data))
        return false;
    copyFound(data, found);
    return true;
}

void PLATFORM_CALL closeFind(intptr_t search)
{
    FindClose(reinterpret_cast<HANDLE>(search));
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
