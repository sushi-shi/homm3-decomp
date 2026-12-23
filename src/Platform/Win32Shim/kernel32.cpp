// Temporary: the kernel calls that describe the system and the process. See include/Platform/Win32Shim/windows.h.
#define NOMINMAX
#include <windows.h>

#include "../Files.h"
#include "../Host.h"

#include "Platform/Time.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

DWORD GetCurrentDirectoryA(DWORD size, LPSTR buffer)
{
    std::string folder = platform::files::currentFolder();
    if (folder.size() + 1 > size)
        return static_cast<DWORD>(folder.size() + 1);
    strcpy(buffer, folder.c_str());
    return static_cast<DWORD>(folder.size());
}

DWORD GetModuleFileNameA(HMODULE, LPSTR buffer, DWORD size)
{
    std::string path = std::string(platform::files::kGameFolder) + "\\HEROES3.EXE";
    snprintf(buffer, size, "%s", path.c_str());
    return static_cast<DWORD>(strlen(buffer));
}

HMODULE GetModuleHandleA(LPCSTR)
{
    return reinterpret_cast<HMODULE>(0x00400000);
}

// Windows 98, which the game treats as the ordinary case.
BOOL GetVersionExA(LPOSVERSIONINFOA info)
{
    info->dwMajorVersion = 4;
    info->dwMinorVersion = 10;
    info->dwBuildNumber = 2222;
    info->dwPlatformId = VER_PLATFORM_WIN32_WINDOWS;
    info->szCSDVersion[0] = 0;
    return TRUE;
}

void GlobalMemoryStatus(LPMEMORYSTATUS status)
{
    memset(status, 0, sizeof(*status));
    status->dwLength = sizeof(*status);
    status->dwTotalPhys = 256u << 20;
    status->dwAvailPhys = 128u << 20;
    status->dwTotalPageFile = 512u << 20;
    status->dwAvailPageFile = 256u << 20;
    status->dwTotalVirtual = 2047u << 20;
    status->dwAvailVirtual = 1024u << 20;
}

void GetLocalTime(LPSYSTEMTIME result)
{
    std::time_t now = static_cast<std::time_t>(platform::currentTime(nullptr));
    struct tm parts;
    if (platform::host::virtualClock())
        gmtime_r(&now, &parts);
    else
        localtime_r(&now, &parts);
    memset(result, 0, sizeof(*result));
    result->wYear = static_cast<WORD>(parts.tm_year + 1900);
    result->wMonth = static_cast<WORD>(parts.tm_mon + 1);
    result->wDayOfWeek = static_cast<WORD>(parts.tm_wday);
    result->wDay = static_cast<WORD>(parts.tm_mday);
    result->wHour = static_cast<WORD>(parts.tm_hour);
    result->wMinute = static_cast<WORD>(parts.tm_min);
    result->wSecond = static_cast<WORD>(parts.tm_sec);
}

void GetSystemTime(LPSYSTEMTIME result)
{
    GetLocalTime(result);
}

void OutputDebugStringA(LPCSTR text)
{
    if (std::getenv("HOMM3_DEBUG_OUTPUT"))
        std::fputs(text, stderr);
}

HANDLE GetCurrentProcess(void)
{
    return reinterpret_cast<HANDLE>(-1);
}

DWORD GetCurrentThreadId(void)
{
    return platform::host::currentTask();
}

DWORD GetCurrentProcessId(void)
{
    return 1;
}

BOOL TerminateProcess(HANDLE, UINT exitCode)
{
    std::fflush(nullptr);
    std::_Exit(static_cast<int>(exitCode));
}

void ExitProcess(UINT exitCode)
{
    std::exit(static_cast<int>(exitCode));
}

HGLOBAL GlobalAlloc(UINT flags, DWORD bytes)
{
    return (flags & GMEM_ZEROINIT) ? std::calloc(1, bytes ? bytes : 1) : std::malloc(bytes ? bytes : 1);
}

HGLOBAL GlobalFree(HGLOBAL memory)
{
    std::free(memory);
    return nullptr;
}

LPVOID GlobalLock(HGLOBAL memory)
{
    return memory;
}

BOOL GlobalUnlock(HGLOBAL)
{
    return TRUE;
}

int wsprintfA(LPSTR buffer, LPCSTR format, ...)
{
    std::va_list arguments;
    va_start(arguments, format);
    int written = std::vsnprintf(buffer, 1024, format, arguments);
    va_end(arguments);
    return written;
}

// The game has no version resource on the host.
DWORD GetFileVersionInfoSizeA(LPCSTR, LPDWORD handle)
{
    if (handle)
        *handle = 0;
    return 0;
}

BOOL GetFileVersionInfoA(LPCSTR, DWORD, DWORD, LPVOID)
{
    return FALSE;
}

BOOL VerQueryValueA(const void*, LPCSTR, LPVOID* buffer, UINT* size)
{
    if (buffer)
        *buffer = nullptr;
    if (size)
        *size = 0;
    return FALSE;
}
