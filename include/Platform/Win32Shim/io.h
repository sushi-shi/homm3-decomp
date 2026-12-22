// Temporary: the runtime's low-level file calls. read, write, close and
// lseek are the host's on the descriptor _open returns. Calls that take a
// path resolve it as a game path first (src/Platform/Win32Shim/io.cpp):
// relative to the game's current folder, in either root of the game's
// file system. _findfirst matches the pattern's last component without
// regard to ASCII case, as Windows does.
#ifndef HOMM3_PLATFORM_WIN32SHIM_IO_H
#define HOMM3_PLATFORM_WIN32SHIM_IO_H

#include <fcntl.h>
#include <stddef.h>
#include <sys/stat.h>
#include <unistd.h>

#define _O_RDONLY O_RDONLY
#define _O_WRONLY O_WRONLY
#define _O_RDWR O_RDWR
#define _O_APPEND O_APPEND
#define _O_CREAT O_CREAT
#define _O_TRUNC O_TRUNC
#define _O_EXCL O_EXCL
#define _O_BINARY 0
#define _O_TEXT 0
#define _S_IREAD S_IRUSR
#define _S_IWRITE S_IWUSR

#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_SUBDIR 0x10
#define _A_ARCH 0x20

typedef unsigned long _fsize_t;

struct _finddata_t {
    unsigned attrib;
    long time_create;
    long time_access;
    long time_write;
    _fsize_t size;
    char name[260];
};

#ifdef __cplusplus
extern "C" {
#endif
long _findfirst(const char* pattern, struct _finddata_t* data);
int _findnext(long handle, struct _finddata_t* data);
int _findclose(long handle);
int _access(const char* path, int mode);
int _open(const char* path, int flags, ...);
int _unlink(const char* path);
#ifdef __cplusplus
}
#endif

#define _close close
#define _read read
#define _write write
#define _lseek lseek
#define access _access

#endif
