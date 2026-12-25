// OpenFile.h over POSIX descriptors in the game's two roots (../Files.h).
// The installed game is only read: a file of it opened for writing too
// opens for reading. A file that does not exist is for the game to handle;
// every other failure is logged, for the game rarely looks.
#include "Platform/OpenFile.h"

#include "../Files.h"
#include "../Host.h"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <optional>
#include <string>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const u32 kRead = 0x80000000u;
const u32 kWrite = 0x40000000u;
const u64 kUnitsPerSecond = 10000000ull;
const u64 kSeconds1601To1970 = 11644473600ull;

struct OpenFile {
    i32 descriptor;
};

i32 openAt(const std::string& hostPath, i32 flags)
{
    i32 descriptor = open(hostPath.c_str(), flags, 0644);
    if (descriptor < 0)
        platform::host::report("file", "cannot %s %s: %s", (flags & O_CREAT) ? "create" : "open",
                            hostPath.c_str(), std::strerror(errno));
    return descriptor;
}

// Logs a transfer that failed or fell short of what the game asked for.
void check(const char* what, i32 descriptor, i64 done, u32 wanted)
{
    if (done < 0)
        platform::host::report("file", "%s of %u bytes on descriptor %d: %s", what, wanted, descriptor,
                            std::strerror(errno));
    else if (static_cast<u64>(done) < wanted)
        platform::host::report("file", "%s of %u bytes on descriptor %d ended after %lld", what, wanted,
                            descriptor, done);
}

i32 openExisting(const char* path, i32 flags)
{
    const std::optional<std::string> found = platform::files::forReading(path);
    if (!found)
        return -1;
    if (flags != O_RDONLY && platform::files::inInstalledGame(*found)) {
        platform::host::log("%s belongs to the installed game and opens for reading only",
                            found->c_str());
        flags = O_RDONLY;
    }
    return openAt(*found, flags);
}

platform::FileHandle handle(i32 descriptor)
{
    return descriptor < 0 ? platform::noFile : new OpenFile { descriptor };
}

}

i32 platform::files::descriptor(FileHandle file)
{
    return !file || file == noFile ? -1 : static_cast<OpenFile*>(file)->descriptor;
}

platform::FileHandle platform::openForReading(const char* path)
{
    return handle(openExisting(path, O_RDONLY));
}

platform::FileHandle platform::openForAccess(const char* path, u32 access, bool create)
{
    i32 flags = !(access & kWrite) ? O_RDONLY : (access & kRead) ? O_RDWR : O_WRONLY;
    if (create)
        return handle(openAt(files::forWriting(path), flags | O_CREAT | O_EXCL));
    return handle(openExisting(path, flags));
}

void platform::closeFile(FileHandle file)
{
    i32 descriptor = files::descriptor(file);
    if (descriptor < 0) {
        host::report("file", "close of a file that is not open");
        return;
    }
    close(descriptor);
    delete static_cast<OpenFile*>(file);
}

bool platform::readFile(FileHandle file, void* data, u32 size, u32* done)
{
    *done = 0;
    i32 descriptor = files::descriptor(file);
    while (*done < size) {
        ssize_t got = read(descriptor, static_cast<char*>(data) + *done, size - *done);
        if (got < 0) {
            check("read", descriptor, got, size);
            return false;
        }
        if (got == 0)
            break;
        *done += static_cast<u32>(got);
    }
    check("read", descriptor, static_cast<i64>(*done), size);
    return true;
}

bool platform::writeFile(FileHandle file, const void* data, u32 size,
                         u32* done)
{
    ssize_t wrote = write(files::descriptor(file), data, size);
    check("write", files::descriptor(file), wrote, size);
    *done = wrote < 0 ? 0 : static_cast<u32>(wrote);
    return wrote >= 0;
}

u32 platform::seekFile(FileHandle file, i32 distance, SeekOrigin origin)
{
    i32 whence = origin == seekCurrent ? SEEK_CUR : origin == seekEnd ? SEEK_END : SEEK_SET;
    off_t at = lseek(files::descriptor(file), distance, whence);
    if (at < 0)
        host::report("file", "seek by %d on descriptor %d: %s", distance, files::descriptor(file),
                  std::strerror(errno));
    return static_cast<u32>(at);
}

void platform::getFileTime(FileHandle file, FileTime* changed)
{
    struct stat status;
    if (fstat(files::descriptor(file), &status) != 0) {
        host::report("file", "no date of descriptor %d: %s", files::descriptor(file), std::strerror(errno));
        return;
    }
    *changed = files::fileTime(files::modified(status.st_mtime));
}

platform::FileTime platform::files::fileTime(std::time_t seconds)
{
    u64 value = kUnitsPerSecond * (static_cast<u64>(seconds) + kSeconds1601To1970);
    FileTime time;
    time.low = static_cast<std::uint32_t>(value);
    time.high = static_cast<std::uint32_t>(value >> 32);
    return time;
}

// A replay keeps to UTC, as its clock does.
platform::FileDate platform::localFileDate(const FileTime& changed)
{
    u64 value = (static_cast<u64>(changed.high) << 32) | changed.low;
    std::time_t seconds = static_cast<std::time_t>(value / kUnitsPerSecond - kSeconds1601To1970);
    struct tm parts;
    if (host::virtualClock())
        gmtime_r(&seconds, &parts);
    else
        localtime_r(&seconds, &parts);
    return { parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min };
}

i32 platform::openDescriptor(const char* path)
{
    return openExisting(path, O_RDONLY);
}

i32 platform::createDescriptor(const char* path)
{
    return openAt(files::forWriting(path), O_CREAT | O_TRUNC | O_WRONLY);
}

i32 platform::readDescriptor(i32 descriptor, void* data, u32 size)
{
    ssize_t got = read(descriptor, data, size);
    check("read", descriptor, got, size);
    return static_cast<i32>(got);
}

i32 platform::writeDescriptor(i32 descriptor, const void* data, u32 size)
{
    ssize_t wrote = write(descriptor, data, size);
    check("write", descriptor, wrote, size);
    return static_cast<i32>(wrote);
}

void platform::closeDescriptor(i32 descriptor)
{
    close(descriptor);
}
