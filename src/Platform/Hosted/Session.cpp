// The session folder: its log, its copies of the player's files and the
// crash handler. Session.h describes what a session keeps.
#include "Session.h"

#include "Host.h"
#include "System.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <set>
#include <system_error>
#include <vector>

namespace platform::session {
namespace {

namespace fs = std::filesystem;

bool g_active = false;
std::string g_folder;
std::string g_userRoot;
std::string g_start;
std::FILE* g_log = nullptr;
// Files of the player's folder copied into start/ or written, relative.
std::set<std::string> g_seen;
void (*g_flushRecording)() = [] {};

std::string stamp(const char* format)
{
    std::time_t now = std::time(nullptr);
    struct tm parts;
    localtime_r(&now, &parts);
    char text[64];
    std::strftime(text, sizeof(text), format, &parts);
    return text;
}

// The newest session folders stay; the oldest go first. The names sort
// by their time.
void rotate(const fs::path& sessions, std::size_t keep)
{
    std::error_code error;
    std::vector<fs::path> folders;
    for (fs::directory_iterator it(sessions, error), end; !error && it != end; it.increment(error)) {
        if (it->is_directory(error))
            folders.push_back(it->path());
    }
    std::sort(folders.begin(), folders.end());
    while (folders.size() > keep) {
        fs::remove_all(folders.front(), error);
        folders.erase(folders.begin());
    }
}

// The path relative to the player's folder, or "" when it lies outside
// it or among the sessions.
std::string relativeToUser(const std::string& path)
{
    if (g_userRoot.empty() || path.size() <= g_userRoot.size()
        || path.compare(0, g_userRoot.size(), g_userRoot) != 0 || path[g_userRoot.size()] != '/')
        return "";
    std::string relative = path.substr(g_userRoot.size() + 1);
    if (relative == "sessions" || relative.compare(0, 9, "sessions/") == 0)
        return "";
    return relative;
}

}

std::optional<std::string> startup(const std::string& userRoot)
{
    g_userRoot = userRoot;
    fs::path sessions = fs::path(userRoot) / "sessions";
    std::error_code error;
    fs::create_directories(sessions, error);
    rotate(sessions, kKeptSessions - 1);
    std::string name = stamp("%Y-%m-%d_%H-%M-%S");
    fs::path folder = sessions / name;
    for (i32 suffix = 2; fs::exists(folder, error); ++suffix)
        folder = sessions / (name + "-" + std::to_string(suffix));
    if (!fs::create_directories(folder / "start", error)) {
        std::fprintf(stderr, "[homm3] cannot create the session folder %s\n", folder.c_str());
        return std::nullopt;
    }
    g_folder = folder.string();
    g_start = (folder / "start").string();
    g_log = std::fopen((folder / "session.log").c_str(), "w");
    g_active = true;
    // The settings are read before the game asks for any file.
    noteRead(userRoot + "/registry.reg");
    system::installCrashHandler(g_folder + "/crash.txt", g_folder + "/last-screen.bmp");
    return (folder / "input.replay.gz").string();
}

bool active()
{
    return g_active;
}

const std::string& folder()
{
    return g_folder;
}

void describeHost()
{
    if (!g_active)
        return;
    host::log("session %s", g_folder.c_str());
    host::log("installed game %s", host::dataRoot().c_str());
    host::log("player's folder %s", host::userRoot().c_str());
    const char* video = SDL_GetCurrentVideoDriver();
    host::log("SDL %d.%d.%d, video driver %s", SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
              SDL_MICRO_VERSION, video ? video : "none");
}

void log(const char* line)
{
    if (!g_log)
        return;
    std::fprintf(g_log, "%s %10u %s\n", stamp("%H:%M:%S").c_str(), host::ticks(), line);
    std::fflush(g_log);
}

void noteRead(const std::string& hostPath)
{
    if (!g_active)
        return;
    std::string relative = relativeToUser(hostPath);
    if (relative.empty() || !g_seen.insert(relative).second)
        return;
    std::error_code error;
    fs::path target = fs::path(g_start) / relative;
    if (fs::is_directory(hostPath, error)) {
        fs::create_directories(target, error);
    } else if (fs::exists(hostPath, error)) {
        fs::create_directories(target.parent_path(), error);
        fs::copy_file(hostPath, target, fs::copy_options::overwrite_existing, error);
    }
}

void noteWritten(const std::string& hostPath)
{
    if (!g_active)
        return;
    std::string relative = relativeToUser(hostPath);
    if (!relative.empty() && g_seen.insert(relative).second)
        host::log("writes %s", relative.c_str());
}

void setRecordingFlush(void (*flush)())
{
    g_flushRecording = flush;
}

void flushRecording()
{
    g_flushRecording();
}

void finish()
{
    if (!g_active)
        return;
    const char* audio = SDL_GetCurrentAudioDriver();
    host::log("audio driver %s", audio ? audio : "none");
    host::log("the program ends normally");
    if (g_log)
        std::fclose(g_log);
    g_log = nullptr;
}

}
