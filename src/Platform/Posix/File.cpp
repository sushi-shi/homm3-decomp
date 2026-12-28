#include "Platform/File.h"
#include "Platform/GzFile.h"
#include "Platform/Time.h"

#include "../Files.h"
#include "../Host.h"
#include "../Session.h"
#include "../System.h"
#include "../Window.h"
#include "text_compare.h"

#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace {

bool exists(const std::string& path, bool* directory = nullptr)
{
    struct stat status;
    if (stat(path.c_str(), &status) != 0)
        return false;
    if (directory)
        *directory = S_ISDIR(status.st_mode);
    return true;
}

std::string join(const std::string& directory, const std::string& name)
{
    if (directory.empty())
        return name;
    if (directory.back() == '/')
        return directory + name;
    return directory + "/" + name;
}

enum class Match { Found, Missing, Ambiguous };

// Names the entry that directory lists under name. The exact spelling
// wins; otherwise exactly one entry may differ in case.
Match listedEntry(const std::string& directory, const std::string& name, std::string& entry)
{
    DIR* listing = opendir(directory.empty() ? "." : directory.c_str());
    if (!listing)
        return Match::Missing;
    i32 matches = 0;
    bool exact = false;
    std::string match;
    while (const dirent* item = readdir(listing)) {
        if (name == item->d_name)
            exact = true;
        else if (compareIgnoringCase(name.c_str(), item->d_name) == 0) {
            match = item->d_name;
            ++matches;
        }
    }
    closedir(listing);
    if (exact) {
        entry = name;
        return Match::Found;
    }
    if (matches > 1)
        return Match::Ambiguous;
    if (matches == 0)
        return Match::Missing;
    entry = match;
    return Match::Found;
}

// Names the entry of directory that is spelled like name. A name that
// opens as it is needs no listing.
Match findEntry(const std::string& directory, const std::string& name, std::string& entry)
{
    if (exists(join(directory, name))) {
        entry = name;
        return Match::Found;
    }
    return listedEntry(directory, name, entry);
}

// A game path taken apart: a host path from the host's root, or the
// components below the top of the game's folders, as the host spells them.
struct Parsed {
    bool host = false;
    bool trailing = false;
    std::vector<std::string> components;
};

std::vector<std::string> g_currentFolder;

std::vector<std::string> split(const std::string& path)
{
    std::vector<std::string> components;
    std::string::size_type start = 0;
    while (start <= path.size()) {
        std::string::size_type end = path.find('/', start);
        if (end == std::string::npos)
            end = path.size();
        if (end > start)
            components.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    return components;
}

// "." is dropped and ".." removes the component before it; neither
// climbs above the top.
void append(std::vector<std::string>& out, const std::vector<std::string>& components)
{
    for (const std::string& component : components) {
        if (component == ".")
            continue;
        if (component == "..") {
            if (!out.empty())
                out.pop_back();
            continue;
        }
        out.push_back(component);
    }
}

// The game's own folders are ASCII. A backslash right after a byte above
// 0x80 is therefore the second byte of a double-byte character in a saved
// game's or a map's name, as in Big5's A5 5C, whatever the language is now.
std::string withSlashes(const char* gamePath)
{
    std::string path(gamePath);
    for (std::string::size_type i = 0; i < path.size(); ++i) {
        if (path[i] == '\\' && (i == 0 || static_cast<u8>(path[i - 1]) <= 0x80))
            path[i] = '/';
    }
    return path;
}

Parsed parse(const char* gamePath)
{
    std::string path = withSlashes(gamePath);
    Parsed parsed;
    parsed.trailing = !path.empty() && path.back() == '/';
    if (!path.empty() && path[0] == '/') {
        parsed.host = true;
        append(parsed.components, split(path));
        return parsed;
    }
    // A drive letter starts at the top; so does kGameFolder itself.
    bool top = false;
    if (path.size() >= 2 && path[1] == ':') {
        path.erase(0, 2);
        top = true;
        const std::string root = std::string(platform::files::kGameFolder).substr(2);
        std::string slashed = root;
        std::replace(slashed.begin(), slashed.end(), '\\', '/');
        if (path.size() >= slashed.size()
            && compareIgnoringCase(path.c_str(), slashed.c_str(), slashed.size()) == 0
            && (path.size() == slashed.size() || path[slashed.size()] == '/'))
            path.erase(0, slashed.size());
    }
    if (!top)
        parsed.components = g_currentFolder;
    std::vector<std::string> names = split(path);
    std::transform(names.begin(), names.end(), names.begin(), platform::system::hostName);
    append(parsed.components, names);
    return parsed;
}

// The host spelling of components below root; true if all exist.
bool spellIn(const std::string& root, const std::vector<std::string>& components,
             std::string& result)
{
    result = root;
    bool found = true;
    for (const std::string& component : components) {
        std::string entry = component;
        if (found && findEntry(result, component, entry) != Match::Found)
            found = false;
        result = join(result, entry);
    }
    return found;
}

// A host with drives has them below the root: "/C:/Games" is "C:/Games".
// Without the slash "C:" is the current folder of that drive.
bool hasDrive(const std::string& path)
{
    return path.size() >= 2 && path[1] == ':';
}

bool spellHost(const Parsed& parsed, std::string& result)
{
    // The drive itself is in no folder.
    std::vector<std::string> names = parsed.components;
    std::string root = "/";
    if (!names.empty() && hasDrive(names[0])) {
        root = names[0] + "/";
        names.erase(names.begin());
    }
    const bool found = spellIn(root, names, result);
    if (parsed.trailing && result.back() != '/')
        result += '/';
    return found;
}

// The installed game's spelling of a folder, for creating the same one in
// the player's folder: the name as the folder above lists it, because a
// system whose file names ignore case opens it under any spelling.
std::string installedSpelling(const std::vector<std::string>& components)
{
    std::string spelled;
    spellIn(platform::host::dataRoot(), components, spelled);
    const std::string::size_type slash = spelled.rfind('/');
    if (slash == std::string::npos)
        return spelled;
    std::string entry = spelled.substr(slash + 1);
    listedEntry(spelled.substr(0, slash), entry, entry);
    return entry;
}

std::string spellForWriting(const Parsed& parsed, bool createFolders)
{
    if (parsed.host) {
        std::string result;
        spellHost(parsed, result);
        return result;
    }
    std::string result = platform::host::userRoot();
    std::vector<std::string> prefix;
    for (std::size_t i = 0; i < parsed.components.size(); ++i) {
        const std::string& component = parsed.components[i];
        prefix.push_back(component);
        std::string entry;
        if (findEntry(result, component, entry) != Match::Found) {
            entry = installedSpelling(prefix);
            if (entry.empty())
                entry = component;
            if (createFolders && i + 1 < parsed.components.size())
                mkdir(join(result, entry).c_str(), 0755);
        }
        result = join(result, entry);
    }
    if (parsed.trailing)
        result += '/';
    if (createFolders)
        platform::session::noteWritten(result);
    return result;
}

// A session keeps a copy of each file of the player's folder that the
// game finds there (Session.h).
std::optional<std::string> spellForReading(const Parsed& parsed)
{
    std::string result;
    if (parsed.host)
        return spellHost(parsed, result) ? std::optional(result) : std::nullopt;
    if (spellIn(platform::host::userRoot(), parsed.components, result)) {
        platform::session::noteRead(result);
        return result;
    }
    if (spellIn(platform::host::dataRoot(), parsed.components, result))
        return result;
    return std::nullopt;
}

std::string lowered(const std::string& text)
{
    std::string result = text;
    for (char& value : result)
        value = static_cast<char>(foldCase(value));
    return result;
}

bool wildcard(const char* pattern, const char* name)
{
    if (*pattern == '\0')
        return *name == '\0';
    if (*pattern == '*') {
        for (const char* rest = name;; ++rest) {
            if (wildcard(pattern + 1, rest))
                return true;
            if (*rest == '\0')
                return false;
        }
    }
    if (*name == '\0')
        return false;
    if (*pattern != '?' && foldCase(*pattern) != foldCase(*name))
        return false;
    return wildcard(pattern + 1, name + 1);
}

// What a mode of fopen or gzopen does with the file:
//
//     r, rb          Read     finds a file in either root
//     r+, rb+        Update   finds one too, and changes it
//     w, a, wb6+     Create   makes one in the player's folder if need be
enum class Access { Read, Update, Create };

Access accessOf(const char* mode)
{
    if (strpbrk(mode, "wa"))
        return Access::Create;
    return strchr(mode, '+') ? Access::Update : Access::Read;
}

void reportUnwritten(const std::string& file)
{
    platform::host::report("file", "write %s: %s", file.c_str(), strerror(errno));
}

}

const char platform::files::kGameFolder[] = "C:\\HEROES3";

std::string platform::files::currentFolder()
{
    std::string folder = kGameFolder;
    for (const std::string& component : g_currentFolder)
        folder += "\\" + platform::system::gameName(component);
    return folder;
}

bool platform::files::changeFolder(const char* gamePath)
{
    Parsed parsed = parse(gamePath);
    if (parsed.host)
        return false;
    if (!parsed.components.empty()) {
        const std::optional<std::string> found = spellForReading(parsed);
        bool directory = false;
        if (!found || !exists(*found, &directory) || !directory)
            return false;
    }
    g_currentFolder = parsed.components;
    return true;
}

std::optional<std::string> platform::files::forReading(const char* gamePath)
{
    return spellForReading(parse(gamePath));
}

std::string platform::files::forWriting(const char* gamePath, bool createsFolders)
{
    return spellForWriting(parse(gamePath), createsFolders);
}

std::string platform::files::installed(const char* gamePath)
{
    std::string spelled;
    spellIn(platform::host::dataRoot(), parse(gamePath).components, spelled);
    return spelled;
}

bool platform::files::inInstalledGame(const std::string& hostPath)
{
    const std::string& root = platform::host::dataRoot();
    return !root.empty() && hostPath.compare(0, root.size(), root) == 0
        && (hostPath.size() == root.size() || hostPath[root.size()] == '/');
}

bool platform::files::matches(const char* pattern, const char* name)
{
    if (std::string(pattern) == "*.*")
        return true;
    return wildcard(pattern, name);
}

std::vector<platform::files::Entry> platform::files::list(const char* gamePattern)
{
    Parsed parsed = parse(gamePattern);
    std::vector<Entry> entries;
    if (parsed.components.empty())
        return entries;
    std::string pattern = platform::system::gameName(parsed.components.back());
    parsed.components.pop_back();

    std::vector<std::string> folders;
    std::string spelled;
    if (parsed.host) {
        if (spellHost(parsed, spelled))
            folders.push_back(spelled);
    } else {
        if (spellIn(platform::host::userRoot(), parsed.components, spelled))
            folders.push_back(spelled);
        if (spellIn(platform::host::dataRoot(), parsed.components, spelled))
            folders.push_back(spelled);
    }

    std::vector<std::string> seen;
    for (const std::string& folder : folders) {
        DIR* listing = opendir(folder.c_str());
        // The game lists folders that need not exist.
        if (!listing)
            continue;
        platform::session::noteRead(folder);
        while (const dirent* item = readdir(listing)) {
            std::string name = platform::system::gameName(item->d_name);
            if (!matches(pattern.c_str(), name.c_str()))
                continue;
            std::string key = lowered(name);
            if (std::find(seen.begin(), seen.end(), key) != seen.end())
                continue;
            struct stat status;
            std::string path = join(folder, item->d_name);
            if (stat(path.c_str(), &status) != 0)
                continue;
            seen.push_back(key);
            platform::session::noteRead(path);
            Entry entry;
            entry.name = name;
            entry.hostPath = path;
            entry.directory = S_ISDIR(status.st_mode);
            entry.readOnly = inInstalledGame(path) || (status.st_mode & S_IWUSR) == 0;
            entry.size = static_cast<std::uint64_t>(status.st_size);
            entry.modified = platform::files::modified(status.st_mtime);
            entries.push_back(entry);
        }
        closedir(listing);
    }
    // NTFS lists a folder in the order of its upper-cased names.
    std::sort(entries.begin(), entries.end(), [](const Entry& left, const Entry& right) {
        return lowered(left.name) < lowered(right.name);
    });
    return entries;
}

bool platform::resolvePath(const char* path, char* buffer, size_t size)
{
    Parsed parsed = parse(path);
    const std::optional<std::string> found = spellForReading(parsed);
    std::string result = found ? *found : spellForWriting(parsed, false);
    if (hasDrive(result))
        result.insert(0, "/");
    if (result.size() >= size)
        return false;
    result.copy(buffer, result.size());
    buffer[result.size()] = 0;
    return found.has_value();
}

std::string platform::absolutePath(const char* path)
{
    std::string text = withSlashes(path);
    const bool trailing = !text.empty() && text.back() == '/';
    std::string drive;
    if (text.empty() || text[0] != '/') {
        const std::string folder = withSlashes(files::currentFolder().c_str());
        drive = folder.substr(0, 2);
        if (hasDrive(text)) {
            drive = text.substr(0, 2);
            text.erase(0, 2);
        } else {
            text = folder.substr(2) + "/" + text;
        }
    }
    std::vector<std::string> components;
    append(components, split(text));
    std::string result = drive;
    for (const std::string& component : components)
        result += "/" + component;
    if (components.empty() || trailing)
        result += "/";
    return result;
}

// A host path starts with '/', and one with a drive has it behind that.
std::string platform::gamePathOf(const std::string& systemPath)
{
    std::string path = systemPath;
    if (hasDrive(path)) {
        std::replace(path.begin(), path.end(), '\\', '/');
        path.insert(0, "/");
    }
    return path;
}

std::string platform::systemPathOf(const std::string& gamePath)
{
    const Parsed parsed = parse(gamePath.c_str());
    const std::optional<std::string> found = spellForReading(parsed);
    return found ? *found : spellForWriting(parsed, false);
}

// The installed game is never written: "r+" of one of its files opens it
// for reading only, which is all the game does with them.
FILE* platform::openFile(const char* path, const char* mode)
{
    const Parsed parsed = parse(path);
    const Access access = accessOf(mode);
    if (access == Access::Create) {
        const std::string written = spellForWriting(parsed, true);
        FILE* file = fopen(written.c_str(), mode);
        if (!file)
            reportUnwritten(written);
        return file;
    }
    const std::optional<std::string> found = spellForReading(parsed);
    if (!found) {
        errno = ENOENT;
        return nullptr;
    }
    const bool kept = access == Access::Update && files::inInstalledGame(*found);
    return fopen(found->c_str(), kept ? "rb" : mode);
}

void platform::beforeLoading()
{
    window::presentStanding();
}

// zlib opens the file itself: its mode is not one of fopen's. A saved
// game's "wb6+" has the compression level in it, and a Mac's fopen
// ignores the level and all that follows.
gzFile platform::openGzFile(const char* path, const char* mode)
{
    const Parsed parsed = parse(path);
    if (accessOf(mode) != Access::Create) {
        const std::optional<std::string> found = spellForReading(parsed);
        return found ? gzopen(found->c_str(), mode) : nullptr;
    }
    const std::string written = spellForWriting(parsed, true);
    gzFile file = gzopen(written.c_str(), mode);
    if (!file)
        reportUnwritten(written);
    return file;
}

// Under a replay every file is as old as the replay's day, so that the
// lists of saved games look the same in every run.
std::time_t platform::files::modified(std::time_t onDisk)
{
    return host::virtualClock() ? static_cast<std::time_t>(currentTime()) : onDisk;
}
