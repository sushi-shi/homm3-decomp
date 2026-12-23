// Temporary: the runtime's low-level file calls (io.h, direct.h) over the
// game's file system.
#define NOMINMAX
#include <windows.h>
#include <direct.h>
#include <io.h>

#include "Kernel.h"

#include "../Host.h"

#include <cstdarg>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

void fill(const platform::files::Entry& entry, _finddata_t& data)
{
    memset(&data, 0, sizeof(data));
    data.attrib = entry.directory ? _A_SUBDIR : _A_ARCH;
    if (entry.readOnly && !entry.directory)
        data.attrib |= _A_RDONLY;
    data.time_create = data.time_access = data.time_write = static_cast<long>(entry.modified);
    data.size = static_cast<_fsize_t>(entry.size);
    snprintf(data.name, sizeof(data.name), "%s", entry.name.c_str());
}

}

long _findfirst(const char* pattern, _finddata_t* data)
{
    std::vector<platform::files::Entry> entries = platform::files::list(pattern);
    if (entries.empty())
        return -1;
    fill(entries[0], *data);
    void* find = shim::newFind(std::move(entries));
    std::size_t* next;
    shim::findEntries(find, &next);
    *next = 1;
    return reinterpret_cast<long>(find);
}

int _findnext(long handle, _finddata_t* data)
{
    std::size_t* next;
    std::vector<platform::files::Entry>* entries =
        shim::findEntries(reinterpret_cast<void*>(handle), &next);
    if (!entries || *next >= entries->size())
        return -1;
    fill((*entries)[(*next)++], *data);
    return 0;
}

int _findclose(long handle)
{
    return CloseHandle(reinterpret_cast<HANDLE>(handle)) ? 0 : -1;
}

// Mode 0 asks whether the file exists, 2 whether it can be written.
int _access(const char* path, int mode)
{
    std::string found = platform::files::forReading(path);
    if (found.empty())
        return -1;
    if ((mode & 2) && platform::files::inInstalledGame(found))
        return -1;
    return 0;
}

int _open(const char* path, int flags, ...)
{
    int permissions = 0644;
    if (flags & O_CREAT) {
        std::va_list arguments;
        va_start(arguments, flags);
        permissions = va_arg(arguments, int);
        va_end(arguments);
        permissions = (permissions & _S_IWRITE) ? 0644 : 0444;
        int created = open(platform::files::forWriting(path).c_str(), flags, permissions);
        if (created < 0)
            platform::host::report("file", "create %s: %s", path, strerror(errno));
        return created;
    }
    std::string found = platform::files::forReading(path);
    if (found.empty())
        return -1;
    if (platform::files::inInstalledGame(found))
        flags = (flags & ~(O_WRONLY | O_RDWR | O_TRUNC | O_APPEND)) | O_RDONLY;
    return open(found.c_str(), flags);
}

int _unlink(const char* path)
{
    std::string found = platform::files::forReading(path);
    if (found.empty() || platform::files::inInstalledGame(found))
        return -1;
    return unlink(found.c_str());
}

int _mkdir(const char* path)
{
    if (!platform::files::forReading(path).empty())
        return -1;
    std::string created = platform::files::forWriting(path);
    if (mkdir(created.c_str(), 0755) != 0) {
        platform::host::report("folder", "create %s: %s", created.c_str(), strerror(errno));
        return -1;
    }
    return 0;
}

int _chdir(const char* path)
{
    return platform::files::changeFolder(path) ? 0 : -1;
}

char* _getcwd(char* buffer, size_t size)
{
    std::string folder = platform::files::currentFolder();
    if (folder.size() + 1 > size)
        return nullptr;
    strcpy(buffer, folder.c_str());
    return buffer;
}
