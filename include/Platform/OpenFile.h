#ifndef HOMM3_PLATFORM_OPENFILE_H
#define HOMM3_PLATFORM_OPENFILE_H

// The game's open files other than the C library's streams (File.h): the
// archives of sound and video and winfile.cpp's binary files, which are
// Windows file handles, and the descriptors of the C runtime with which
// saved games go over the network. Paths are game paths (File.h). On
// Windows each function is the original call, inline here; elsewhere see
// src/Platform/Posix/OpenFile.cpp.
#include <stddef.h>

#ifdef _WIN32
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif

namespace platform {

// A file's time of change, and the same in local time for the player.
struct FileDate {
    int year;
    int month;
    int day;
    int hour;
    int minute;
};

// What seekFile counts from; the values of FILE_BEGIN and its fellows.
enum SeekOrigin { seekBegin = 0, seekCurrent = 1, seekEnd = 2 };

typedef void* FileHandle;

#ifdef _WIN32

typedef FILETIME FileTime;

const FileHandle noFile = INVALID_HANDLE_VALUE;

// Opens an existing file to be read from one end to the other or, like
// an archive, in long runs; noFile if there is none.
inline FileHandle openForReading(const char* path)
{
    return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
}

// access holds the bits of GENERIC_READ and GENERIC_WRITE. An existing
// file keeps its contents; create makes a new one and fails if it exists.
inline FileHandle openForAccess(const char* path, unsigned long access, bool create)
{
    return CreateFileA(path, access, FILE_SHARE_READ, NULL, create ? CREATE_NEW : OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
}

inline void closeFile(FileHandle file)
{
    CloseHandle(file);
}

// done becomes the number of bytes read, fewer than size at the end.
inline bool readFile(FileHandle file, void* data, unsigned long size, unsigned long* done)
{
    return ReadFile(file, data, size, done, NULL) != 0;
}

inline bool writeFile(FileHandle file, const void* data, unsigned long size, unsigned long* done)
{
    return WriteFile(file, data, size, done, NULL) != 0;
}

// Returns the new position.
inline unsigned long seekFile(FileHandle file, long distance, SeekOrigin origin)
{
    return SetFilePointer(file, distance, NULL, origin);
}

inline void getFileTime(FileHandle file, FileTime* changed)
{
    GetFileTime(file, NULL, NULL, changed);
}

inline FileDate localFileDate(const FileTime& changed)
{
    FILETIME local;
    SYSTEMTIME parts;
    FileDate date;
    FileTimeToLocalFileTime(&changed, &local);
    FileTimeToSystemTime(&local, &parts);
    date.year = parts.wYear;
    date.month = parts.wMonth;
    date.day = parts.wDay;
    date.hour = parts.wHour;
    date.minute = parts.wMinute;
    return date;
}

// The runtime's descriptors: -1 if the file cannot be opened or made.
inline int openDescriptor(const char* path)
{
    return _open(path, _O_BINARY);
}

inline int createDescriptor(const char* path)
{
    return _open(path, _O_BINARY | _O_CREAT | _O_TRUNC | _O_WRONLY, _S_IWRITE);
}

inline int readDescriptor(int descriptor, void* data, unsigned size)
{
    return _read(descriptor, data, size);
}

inline int writeDescriptor(int descriptor, const void* data, unsigned size)
{
    return _write(descriptor, data, size);
}

inline void closeDescriptor(int descriptor)
{
    _close(descriptor);
}

#else

// 100 ns units since 1601, as saved-game headers send it.
struct FileTime {
    unsigned long low;
    unsigned long high;
};

const FileHandle noFile = reinterpret_cast<void*>(-1);

FileHandle openForReading(const char* path);
FileHandle openForAccess(const char* path, unsigned long access, bool create);
void closeFile(FileHandle file);
bool readFile(FileHandle file, void* data, unsigned long size, unsigned long* done);
bool writeFile(FileHandle file, const void* data, unsigned long size, unsigned long* done);
unsigned long seekFile(FileHandle file, long distance, SeekOrigin origin);
void getFileTime(FileHandle file, FileTime* changed);
FileDate localFileDate(const FileTime& changed);

int openDescriptor(const char* path);
int createDescriptor(const char* path);
int readDescriptor(int descriptor, void* data, unsigned size);
int writeDescriptor(int descriptor, const void* data, unsigned size);
void closeDescriptor(int descriptor);

#endif

}

#endif
