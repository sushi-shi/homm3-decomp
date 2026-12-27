#include "Platform/OpenFile.h"

#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>

#include "Handles.h"

namespace platform {

HOMM3_SAME_NUMBER(seekBegin, FILE_BEGIN);
HOMM3_SAME_NUMBER(seekCurrent, FILE_CURRENT);
HOMM3_SAME_NUMBER(seekEnd, FILE_END);

FileHandle PLATFORM_CALL openForReading(const char* path)
{
    return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
}

FileHandle PLATFORM_CALL openForAccess(const char* path, u32 access, bool create)
{
    return CreateFileA(path, access, FILE_SHARE_READ, NULL, create ? CREATE_NEW : OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
}

void PLATFORM_CALL closeFile(FileHandle file)
{
    CloseHandle(file);
}

bool PLATFORM_CALL readFile(FileHandle file, void* data, u32 size, u32* done)
{
    DWORD count = 0;
    const bool read = ReadFile(file, data, size, &count, NULL) != 0;
    *done = count;
    return read;
}

bool PLATFORM_CALL writeFile(FileHandle file, const void* data, u32 size, u32* done)
{
    DWORD count = 0;
    const bool wrote = WriteFile(file, data, size, &count, NULL) != 0;
    *done = count;
    return wrote;
}

u32 PLATFORM_CALL seekFile(FileHandle file, i32 distance, SeekOrigin origin)
{
    return SetFilePointer(file, distance, NULL, origin);
}

void PLATFORM_CALL getFileTime(FileHandle file, FileTime* changed)
{
    FILETIME time;
    if (GetFileTime(file, NULL, NULL, &time)) {
        changed->low = time.dwLowDateTime;
        changed->high = time.dwHighDateTime;
    }
}

FileDate PLATFORM_CALL localFileDate(const FileTime& changed)
{
    FILETIME time;
    FILETIME local;
    SYSTEMTIME parts;
    FileDate date;
    time.dwLowDateTime = changed.low;
    time.dwHighDateTime = changed.high;
    FileTimeToLocalFileTime(&time, &local);
    FileTimeToSystemTime(&local, &parts);
    date.year = parts.wYear;
    date.month = parts.wMonth;
    date.day = parts.wDay;
    date.hour = parts.wHour;
    date.minute = parts.wMinute;
    return date;
}

i32 PLATFORM_CALL openDescriptor(const char* path)
{
    return _open(path, _O_BINARY);
}

i32 PLATFORM_CALL createDescriptor(const char* path)
{
    return _open(path, _O_BINARY | _O_CREAT | _O_TRUNC | _O_WRONLY, _S_IWRITE);
}

i32 PLATFORM_CALL readDescriptor(i32 descriptor, void* data, u32 size)
{
    return _read(descriptor, data, size);
}

i32 PLATFORM_CALL writeDescriptor(i32 descriptor, const void* data, u32 size)
{
    return _write(descriptor, data, size);
}

void PLATFORM_CALL closeDescriptor(i32 descriptor)
{
    _close(descriptor);
}

}
