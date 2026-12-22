// Temporary: the kernel calls of the game over the platform layer: files
// in the game's two roots, synchronization over the platform's tasks,
// and the clock. See include/Platform/Win32Shim/windows.h.
#define NOMINMAX
#include <windows.h>
#include <process.h>

#include "Kernel.h"

#include "../Files.h"
#include "../Host.h"

#include "Platform/Time.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

DWORD g_lastError = ERROR_SUCCESS;

struct File : shim::KernelObject {
    int descriptor = -1;
    ~File() override
    {
        if (descriptor >= 0)
            close(descriptor);
    }
};

struct Event : shim::KernelObject {
    bool manualReset = false;
    bool signaled = false;
};

struct Thread : shim::KernelObject {
    platform::host::TaskId task = 0;
};

struct Find : shim::KernelObject {
    std::vector<platform::files::Entry> entries;
    std::size_t next = 0;
};

// Seconds since 1970 as a FILETIME: 100 ns units since 1601.
FILETIME fileTime(std::time_t seconds)
{
    unsigned long long value = (static_cast<unsigned long long>(seconds) + 11644473600ull) * 10000000ull;
    FILETIME result;
    result.dwLowDateTime = static_cast<DWORD>(value);
    result.dwHighDateTime = static_cast<DWORD>(value >> 32);
    return result;
}

void fill(const platform::files::Entry& entry, WIN32_FIND_DATAA& data)
{
    memset(&data, 0, sizeof(data));
    data.dwFileAttributes = entry.directory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE;
    if (entry.readOnly && !entry.directory)
        data.dwFileAttributes |= FILE_ATTRIBUTE_READONLY;
    data.ftCreationTime = data.ftLastAccessTime = data.ftLastWriteTime = fileTime(entry.modified);
    data.nFileSizeLow = static_cast<DWORD>(entry.size);
    data.nFileSizeHigh = static_cast<DWORD>(entry.size >> 32);
    snprintf(data.cFileName, sizeof(data.cFileName), "%s", entry.name.c_str());
}

void setErrorFromErrno()
{
    g_lastError = errno == ENOENT ? ERROR_FILE_NOT_FOUND : ERROR_FILE_NOT_FOUND;
}

}

shim::KernelObject::~KernelObject() = default;

DWORD GetLastError(void)
{
    return g_lastError;
}

void SetLastError(DWORD error)
{
    g_lastError = error;
}

HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition,
                   DWORD, HANDLE)
{
    bool write = (access & GENERIC_WRITE) != 0;
    std::string path;
    int flags = write ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
    switch (disposition) {
    case CREATE_NEW:
        flags |= O_CREAT | O_EXCL;
        break;
    case CREATE_ALWAYS:
        flags |= O_CREAT | O_TRUNC;
        break;
    case OPEN_ALWAYS:
        flags |= O_CREAT;
        break;
    case TRUNCATE_EXISTING:
        flags |= O_TRUNC;
        break;
    default:
        break;
    }
    if (flags & O_CREAT) {
        path = platform::files::forWriting(name);
    } else {
        path = platform::files::forReading(name);
        if (path.empty()) {
            g_lastError = ERROR_FILE_NOT_FOUND;
            return INVALID_HANDLE_VALUE;
        }
        // The installed game is only read.
        if (platform::files::inInstalledGame(path))
            flags = (flags & ~(O_WRONLY | O_RDWR | O_TRUNC)) | O_RDONLY;
    }
    int descriptor = open(path.c_str(), flags, 0644);
    if (descriptor < 0) {
        setErrorFromErrno();
        return INVALID_HANDLE_VALUE;
    }
    File* file = new File;
    file->descriptor = descriptor;
    g_lastError = ERROR_SUCCESS;
    return file;
}

int shim::fileDescriptor(HANDLE handle)
{
    File* file = dynamic_cast<File*>(static_cast<KernelObject*>(handle));
    return file ? file->descriptor : -1;
}

BOOL CloseHandle(HANDLE object)
{
    if (!object || object == INVALID_HANDLE_VALUE)
        return FALSE;
    delete static_cast<shim::KernelObject*>(object);
    return TRUE;
}

BOOL ReadFile(HANDLE handle, LPVOID buffer, DWORD count, LPDWORD done, LPOVERLAPPED)
{
    if (done)
        *done = 0;
    int descriptor = shim::fileDescriptor(handle);
    if (descriptor < 0)
        return FALSE;
    DWORD total = 0;
    while (total < count) {
        ssize_t got = read(descriptor, static_cast<char*>(buffer) + total, count - total);
        if (got < 0)
            return FALSE;
        if (got == 0)
            break;
        total += static_cast<DWORD>(got);
    }
    if (done)
        *done = total;
    return TRUE;
}

BOOL WriteFile(HANDLE handle, LPCVOID buffer, DWORD count, LPDWORD done, LPOVERLAPPED)
{
    if (done)
        *done = 0;
    int descriptor = shim::fileDescriptor(handle);
    if (descriptor < 0)
        return FALSE;
    ssize_t wrote = write(descriptor, buffer, count);
    if (wrote < 0)
        return FALSE;
    if (done)
        *done = static_cast<DWORD>(wrote);
    return TRUE;
}

DWORD SetFilePointer(HANDLE handle, LONG distance, PLONG distanceHigh, DWORD method)
{
    int descriptor = shim::fileDescriptor(handle);
    if (descriptor < 0)
        return INVALID_SET_FILE_POINTER;
    int whence = method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : SEEK_SET;
    off_t at = lseek(descriptor, distance, whence);
    if (at < 0)
        return INVALID_SET_FILE_POINTER;
    if (distanceHigh)
        *distanceHigh = 0;
    return static_cast<DWORD>(at);
}

DWORD GetFileSize(HANDLE handle, LPDWORD sizeHigh)
{
    struct stat status;
    int descriptor = shim::fileDescriptor(handle);
    if (descriptor < 0 || fstat(descriptor, &status) != 0)
        return INVALID_FILE_SIZE;
    if (sizeHigh)
        *sizeHigh = 0;
    return static_cast<DWORD>(status.st_size);
}

BOOL GetFileTime(HANDLE handle, LPFILETIME creation, LPFILETIME access, LPFILETIME write)
{
    struct stat status;
    int descriptor = shim::fileDescriptor(handle);
    if (descriptor < 0 || fstat(descriptor, &status) != 0)
        return FALSE;
    FILETIME time = fileTime(platform::files::modified(status.st_mtime));
    if (creation)
        *creation = time;
    if (access)
        *access = time;
    if (write)
        *write = time;
    return TRUE;
}

// The time stamps are UTC on the host as on Windows; local time follows
// the host's time zone.
BOOL FileTimeToLocalFileTime(const FILETIME* source, LPFILETIME local)
{
    unsigned long long value = (static_cast<unsigned long long>(source->dwHighDateTime) << 32)
        | source->dwLowDateTime;
    std::time_t seconds = static_cast<std::time_t>(value / 10000000ull - 11644473600ull);
    struct tm parts;
    localtime_r(&seconds, &parts);
    // A replay keeps to UTC, as its clock does.
    long long offset = platform::host::virtualClock() ? 0 : parts.tm_gmtoff;
    value += static_cast<unsigned long long>(offset * 10000000ll);
    local->dwLowDateTime = static_cast<DWORD>(value);
    local->dwHighDateTime = static_cast<DWORD>(value >> 32);
    return TRUE;
}

BOOL FileTimeToSystemTime(const FILETIME* source, LPSYSTEMTIME result)
{
    unsigned long long value = (static_cast<unsigned long long>(source->dwHighDateTime) << 32)
        | source->dwLowDateTime;
    std::time_t seconds = static_cast<std::time_t>(value / 10000000ull - 11644473600ull);
    struct tm parts;
    gmtime_r(&seconds, &parts);
    result->wYear = static_cast<WORD>(parts.tm_year + 1900);
    result->wMonth = static_cast<WORD>(parts.tm_mon + 1);
    result->wDayOfWeek = static_cast<WORD>(parts.tm_wday);
    result->wDay = static_cast<WORD>(parts.tm_mday);
    result->wHour = static_cast<WORD>(parts.tm_hour);
    result->wMinute = static_cast<WORD>(parts.tm_min);
    result->wSecond = static_cast<WORD>(parts.tm_sec);
    result->wMilliseconds = static_cast<WORD>((value / 10000ull) % 1000ull);
    return TRUE;
}

BOOL DeleteFileA(LPCSTR name)
{
    std::string path = platform::files::forReading(name);
    if (path.empty() || platform::files::inInstalledGame(path) || unlink(path.c_str()) != 0) {
        g_lastError = ERROR_FILE_NOT_FOUND;
        return FALSE;
    }
    return TRUE;
}

DWORD GetFileAttributesA(LPCSTR name)
{
    std::string path = platform::files::forReading(name);
    struct stat status;
    if (path.empty() || stat(path.c_str(), &status) != 0) {
        g_lastError = ERROR_FILE_NOT_FOUND;
        return 0xFFFFFFFF;
    }
    if (S_ISDIR(status.st_mode))
        return FILE_ATTRIBUTE_DIRECTORY;
    DWORD attributes = FILE_ATTRIBUTE_ARCHIVE;
    if (platform::files::inInstalledGame(path) || (status.st_mode & S_IWUSR) == 0)
        attributes |= FILE_ATTRIBUTE_READONLY;
    return attributes;
}

// Only the read-only bit has a host meaning, and only in the player's
// folder.
BOOL SetFileAttributesA(LPCSTR name, DWORD attributes)
{
    std::string path = platform::files::forReading(name);
    struct stat status;
    if (path.empty() || stat(path.c_str(), &status) != 0)
        return FALSE;
    if (platform::files::inInstalledGame(path))
        return (attributes & FILE_ATTRIBUTE_READONLY) != 0;
    mode_t mode = status.st_mode & 07777;
    mode = (attributes & FILE_ATTRIBUTE_READONLY) ? (mode & ~0222) : (mode | S_IWUSR);
    return chmod(path.c_str(), mode) == 0;
}

HANDLE FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA data)
{
    Find* find = new Find;
    find->entries = platform::files::list(pattern);
    if (find->entries.empty()) {
        delete find;
        g_lastError = ERROR_FILE_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    fill(find->entries[0], *data);
    find->next = 1;
    return find;
}

BOOL FindNextFileA(HANDLE handle, LPWIN32_FIND_DATAA data)
{
    Find* find = dynamic_cast<Find*>(static_cast<shim::KernelObject*>(handle));
    if (!find || find->next >= find->entries.size())
        return FALSE;
    fill(find->entries[find->next++], *data);
    return TRUE;
}

BOOL FindClose(HANDLE handle)
{
    return CloseHandle(handle);
}

std::vector<platform::files::Entry>* shim::findEntries(HANDLE handle, std::size_t** next)
{
    Find* find = dynamic_cast<Find*>(static_cast<KernelObject*>(handle));
    if (!find)
        return nullptr;
    *next = &find->next;
    return &find->entries;
}

HANDLE shim::newFind(std::vector<platform::files::Entry> entries)
{
    Find* find = new Find;
    find->entries = std::move(entries);
    return find;
}

DWORD GetCurrentDirectoryA(DWORD size, LPSTR buffer)
{
    std::string folder = platform::files::currentFolder();
    if (folder.size() + 1 > size)
        return static_cast<DWORD>(folder.size() + 1);
    strcpy(buffer, folder.c_str());
    return static_cast<DWORD>(folder.size());
}

BOOL SetCurrentDirectoryA(LPCSTR path)
{
    return platform::files::changeFolder(path);
}

// The game's folders are on drive C:, a fixed disk.
UINT GetDriveTypeA(LPCSTR root)
{
    if (root && (root[0] == 'C' || root[0] == 'c'))
        return DRIVE_FIXED;
    return DRIVE_NO_ROOT_DIR;
}

DWORD GetLogicalDrives(void)
{
    return 1u << 2;
}

// Reported in 512-byte sectors of 64 per cluster, as small as the
// game's free-space check needs.
BOOL GetDiskFreeSpaceA(LPCSTR, LPDWORD sectorsPerCluster, LPDWORD bytesPerSector,
                       LPDWORD freeClusters, LPDWORD totalClusters)
{
    if (sectorsPerCluster)
        *sectorsPerCluster = 64;
    if (bytesPerSector)
        *bytesPerSector = 512;
    if (freeClusters)
        *freeClusters = 0x10000;
    if (totalClusters)
        *totalClusters = 0x20000;
    return TRUE;
}

BOOL GetVolumeInformationA(LPCSTR, LPSTR, DWORD, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD)
{
    return FALSE;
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

DWORD GetTickCount(void)
{
    return platform::host::ticks();
}

DWORD timeGetTime(void)
{
    return platform::host::ticks();
}

MMRESULT timeBeginPeriod(UINT)
{
    return TIMERR_NOERROR;
}

MMRESULT timeEndPeriod(UINT)
{
    return TIMERR_NOERROR;
}

BOOL QueryPerformanceCounter(LARGE_INTEGER* count)
{
    count->QuadPart = static_cast<LONGLONG>(platform::host::ticks()) * 1000;
    return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency)
{
    frequency->QuadPart = 1000000;
    return TRUE;
}

void Sleep(DWORD milliseconds)
{
    platform::host::sleep(milliseconds);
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

HANDLE GetCurrentThread(void)
{
    return reinterpret_cast<HANDLE>(-2);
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

BOOL SetThreadPriority(HANDLE, int)
{
    return TRUE;
}

// Named events: the game makes one to detect a second copy of itself,
// which a port does not need to refuse.
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manualReset, BOOL initialState, LPCSTR)
{
    Event* event = new Event;
    event->manualReset = manualReset != 0;
    event->signaled = initialState != 0;
    g_lastError = ERROR_SUCCESS;
    return event;
}

BOOL SetEvent(HANDLE handle)
{
    Event* event = dynamic_cast<Event*>(static_cast<shim::KernelObject*>(handle));
    if (!event)
        return FALSE;
    event->signaled = true;
    return TRUE;
}

BOOL ResetEvent(HANDLE handle)
{
    Event* event = dynamic_cast<Event*>(static_cast<shim::KernelObject*>(handle));
    if (!event)
        return FALSE;
    event->signaled = false;
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
    shim::KernelObject* object = static_cast<shim::KernelObject*>(handle);
    if (Event* event = dynamic_cast<Event*>(object)) {
        bool done = platform::host::waitUntil([event] { return event->signaled; }, milliseconds);
        if (!done)
            return WAIT_TIMEOUT;
        if (!event->manualReset)
            event->signaled = false;
        return WAIT_OBJECT_0;
    }
    if (Thread* thread = dynamic_cast<Thread*>(object)) {
        platform::host::TaskId task = thread->task;
        bool done = platform::host::waitUntil(
            [task] { return platform::host::taskFinished(task); }, milliseconds);
        return done ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
    }
    return WAIT_FAILED;
}

// The tasks take turns, so a critical section only has to remember its
// owner for the turn in which another task asks for it.
void InitializeCriticalSection(LPCRITICAL_SECTION section)
{
    section->m_mutex = new shim::CriticalSection;
}

void DeleteCriticalSection(LPCRITICAL_SECTION section)
{
    delete static_cast<shim::CriticalSection*>(section->m_mutex);
    section->m_mutex = nullptr;
}

void EnterCriticalSection(LPCRITICAL_SECTION section)
{
    shim::CriticalSection* lock = static_cast<shim::CriticalSection*>(section->m_mutex);
    platform::host::TaskId self = platform::host::currentTask();
    if (lock->owner != 0 && lock->owner != self)
        platform::host::waitUntil([lock] { return lock->owner == 0; }, ~0u);
    lock->owner = self;
    ++lock->depth;
}

void LeaveCriticalSection(LPCRITICAL_SECTION section)
{
    shim::CriticalSection* lock = static_cast<shim::CriticalSection*>(section->m_mutex);
    if (--lock->depth == 0)
        lock->owner = 0;
}

LONG InterlockedIncrement(LONG volatile* value)
{
    return ++*value;
}

LONG InterlockedDecrement(LONG volatile* value)
{
    return --*value;
}

LONG InterlockedExchange(LONG volatile* target, LONG value)
{
    LONG previous = *target;
    *target = value;
    return previous;
}

unsigned long _beginthread(void (*start)(void*), unsigned, void* argument)
{
    platform::host::startTask([start, argument] { start(argument); });
    return 1;
}

void _endthread(void)
{
    platform::host::exitTask();
}

unsigned long _beginthreadex(void*, unsigned, unsigned (*start)(void*), void* argument, unsigned,
                             unsigned* threadId)
{
    Thread* thread = new Thread;
    thread->task = platform::host::startTask([start, argument] { start(argument); });
    if (threadId)
        *threadId = thread->task;
    return reinterpret_cast<unsigned long>(static_cast<HANDLE>(thread));
}

void _endthreadex(unsigned)
{
    platform::host::exitTask();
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
