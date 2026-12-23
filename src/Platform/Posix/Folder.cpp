// Folder.h over the game's two roots (../Files.h).
#include "Platform/Folder.h"

#include "../Files.h"
#include "../Host.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <sys/statvfs.h>
#include <unistd.h>

namespace {

struct Search {
    std::vector<platform::files::Entry> entries;
    std::size_t next = 0;
};

bool take(Search& search, platform::FoundFile* found)
{
    if (search.next >= search.entries.size())
        return false;
    const platform::files::Entry& entry = search.entries[search.next++];
    std::snprintf(found->name, sizeof(found->name), "%s", entry.name.c_str());
    found->time_write = static_cast<long>(entry.modified);
    return true;
}

}

void platform::currentFolder(char* buffer, std::size_t size)
{
    std::string folder = files::currentFolder();
    if (folder.size() >= size)
        host::report("folder", "the current folder %s does not fit in %zu bytes", folder.c_str(), size);
    std::snprintf(buffer, size, "%s", folder.c_str());
}

bool platform::changeFolder(const char* path)
{
    // The game goes on in the wrong folder, as it does on Windows.
    bool changed = files::changeFolder(path);
    if (!changed)
        host::log("no folder %s in %s", path, files::currentFolder().c_str());
    return changed;
}

// The search is an address, which the 32-bit port can keep in a long.
long platform::findFirst(const char* pattern, FoundFile* found)
{
    Search* search = new Search { files::list(pattern), 0 };
    if (take(*search, found))
        return reinterpret_cast<long>(search);
    delete search;
    return -1;
}

bool platform::findNext(long search, FoundFile* found)
{
    return take(*reinterpret_cast<Search*>(search), found);
}

void platform::closeFind(long search)
{
    delete reinterpret_cast<Search*>(search);
}

bool platform::fileExists(const char* path)
{
    return !files::forReading(path).empty();
}

// Only the player's own files; the installed game stays as it is.
bool platform::deleteFile(const char* path)
{
    std::string found = files::forReading(path);
    if (found.empty()) {
        host::log("no file %s to delete in %s", path, files::currentFolder().c_str());
        return false;
    }
    if (files::inInstalledGame(found)) {
        host::log("%s belongs to the installed game and is not deleted", found.c_str());
        return false;
    }
    if (unlink(found.c_str()) != 0) {
        host::report("file", "cannot delete %s: %s", found.c_str(), std::strerror(errno));
        return false;
    }
    return true;
}

// The space for the player's folder, in clusters of 32 KB as FAT had them.
// More than 2 GB is reported as 2 GB, as Windows 98 does: the game's
// product of the three would wrap at 4 GB and could come out small.
bool platform::diskSpace(unsigned long* sectorsPerCluster, unsigned long* bytesPerSector,
                         unsigned long* freeClusters, unsigned long* totalClusters)
{
    struct statvfs status;
    if (statvfs(host::userRoot().c_str(), &status) != 0) {
        host::report("folder", "no free space of %s: %s", host::userRoot().c_str(), std::strerror(errno));
        return false;
    }
    const unsigned long long cluster = 64 * 512;
    auto clusters = [&](unsigned long long blocks) {
        return static_cast<unsigned long>(
            std::min(blocks * status.f_frsize / cluster, 0x10000ull));
    };
    *sectorsPerCluster = 64;
    *bytesPerSector = 512;
    *freeClusters = clusters(status.f_bavail);
    *totalClusters = clusters(status.f_blocks);
    return true;
}
