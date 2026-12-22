// Temporary: the part of <windows.h> that the shared sources compiled
// by the POSIX build still name. Each declaration is here because a file
// of that build uses it, and goes when that use moves behind a platform
// interface (docs/porting.md). Layouts are the 32-bit Windows ones.
#ifndef HOMM3_PLATFORM_WIN32SHIM_WINDOWS_H
#define HOMM3_PLATFORM_WIN32SHIM_WINDOWS_H

#ifdef _WIN32
#error "The Win32 shim is for hosts without Windows headers"
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned int UINT;
typedef const char* LPCSTR;
typedef void* HANDLE;
typedef struct HWND__* HWND;
typedef struct HBITMAP__* HBITMAP;

#define TRUE 1
#define FALSE 0
#define WINAPI
#define MAX_PATH 260

// palette.cpp and the Victor image descriptor (pcx.h).
typedef struct tagRGBQUAD {
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;

typedef struct tagBITMAPINFOHEADER {
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

// The resource manager's missing-resource reports. The text goes to the
// standard error stream as "caption: text".
#define MB_OK 0x00000000L
#define IDOK 1
HWND GetForegroundWindow(void);
int MessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type);

// The sound archive handles of resourcemanager_archive.h. Only the sound
// loader in the game opens them, and this build has no CreateFile, so
// every handle is invalid and both calls fail as Windows does for one.
#define INVALID_HANDLE_VALUE ((HANDLE)(long)-1)
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define FILE_BEGIN 0
DWORD SetFilePointer(HANDLE file, LONG distance, LONG* distanceHigh, DWORD method);
BOOL ReadFile(HANDLE file, void* buffer, DWORD count, DWORD* done, void* overlapped);

#ifdef __cplusplus
}
#endif

#endif
