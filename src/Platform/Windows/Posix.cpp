// What include/ declares.
#include "include/sys/statvfs.h"

#include <windows.h>

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>

// Files are opened as bytes, as on other hosts, and not as lines of text.
namespace {
[[gnu::constructor]] void openAsBytes()
{
    _set_fmode(_O_BINARY);
}
}

ssize_t pread(int descriptor, void* buffer, size_t size, long long offset)
{
    // A descriptor's place moves along all the same, so it is put back.
    const long long before = _lseeki64(descriptor, 0, SEEK_CUR);
    OVERLAPPED at = {};
    at.Offset = static_cast<DWORD>(offset);
    at.OffsetHigh = static_cast<DWORD>(offset >> 32);
    DWORD got = 0;
    const HANDLE file = reinterpret_cast<HANDLE>(_get_osfhandle(descriptor));
    const bool read = ReadFile(file, buffer, static_cast<DWORD>(size), &got, &at)
        || GetLastError() == ERROR_HANDLE_EOF;
    _lseeki64(descriptor, before, SEEK_SET);
    if (!read) {
        errno = EIO;
        return -1;
    }
    return static_cast<ssize_t>(got);
}

int statvfs(const char* path, struct statvfs* status)
{
    ULARGE_INTEGER available;
    ULARGE_INTEGER total;
    if (!GetDiskFreeSpaceExA(path, &available, &total, nullptr)) {
        errno = ENOENT;
        return -1;
    }
    status->f_frsize = 1;
    status->f_bavail = available.QuadPart;
    status->f_blocks = total.QuadPart;
    return 0;
}
