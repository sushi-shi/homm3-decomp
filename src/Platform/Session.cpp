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
#include <optional>
#include <set>
#include <system_error>
#include <utility>
#include <vector>

namespace platform::session {
namespace {

namespace fs = std::filesystem;

struct Session {
    std::string userRoot;
    std::string folder;
    std::string start;
    std::FILE* log = nullptr;
    // Files of the player's folder copied into start/ or written, relative.
    std::set<std::string> seen;
};

// The program's session, if it keeps one.
std::optional<Session> g_session;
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

// The path relative to the player's folder, or nothing when it lies
// outside it, is the folder itself or belongs to the sessions.
std::optional<std::string> relativeToUser(const Session& session, const std::string& path)
{
    const std::string& root = session.userRoot;
    if (path.size() <= root.size() + 1 || path.compare(0, root.size(), root) != 0
        || path[root.size()] != '/')
        return std::nullopt;
    std::string relative = path.substr(root.size() + 1);
    if (relative == "sessions" || relative.compare(0, 9, "sessions/") == 0)
        return std::nullopt;
    return relative;
}

}

std::optional<std::string> startup(const std::string& userRoot)
{
    fs::path sessions = fs::path(userRoot) / "sessions";
    std::error_code error;
    fs::create_directories(sessions, error);
    rotate(sessions, kKeptSessions - 1);
    std::string name = stamp("%Y-%m-%d_%H-%M-%S");
    fs::path folder = sessions / name;
    for (i32 suffix = 2; fs::exists(folder, error); ++suffix)
        folder = sessions / (name + "-" + std::to_string(suffix));
    if (!fs::create_directories(folder / "start", error)) {
        std::fprintf(stderr, "[homm3] cannot create the session folder %s\n", folder.string().c_str());
        return std::nullopt;
    }
    g_session.emplace();
    g_session->userRoot = userRoot;
    g_session->folder = folder.string();
    g_session->start = (folder / "start").string();
    g_session->log = std::fopen((folder / "session.log").string().c_str(), "w");
    // The settings are read before the game asks for any file.
    noteRead(userRoot + "/registry.reg");
    system::installCrashHandler(g_session->folder + "/crash.txt",
                                g_session->folder + "/last-screen.bmp");
    return (folder / "input.replay.gz").string();
}

void describeHost()
{
    if (!g_session)
        return;
    host::log("session %s", g_session->folder.c_str());
    host::log("installed game %s", host::dataRoot().c_str());
    host::log("player's folder %s", host::userRoot().c_str());
    const char* video = SDL_GetCurrentVideoDriver();
    host::log("SDL %d.%d.%d, video driver %s", SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
              SDL_MICRO_VERSION, video ? video : "none");
}

void log(const char* line)
{
    if (!g_session || !g_session->log)
        return;
    std::fprintf(g_session->log, "%s %10u %s\n", stamp("%H:%M:%S").c_str(), host::ticks(), line);
    std::fflush(g_session->log);
}

void noteRead(const std::string& hostPath)
{
    if (!g_session)
        return;
    const std::optional<std::string> relative = relativeToUser(*g_session, hostPath);
    if (!relative || !g_session->seen.insert(*relative).second)
        return;
    std::error_code error;
    fs::path target = fs::path(g_session->start) / *relative;
    if (fs::is_directory(hostPath, error)) {
        fs::create_directories(target, error);
    } else if (fs::exists(hostPath, error)) {
        fs::create_directories(target.parent_path(), error);
        fs::copy_file(hostPath, target, fs::copy_options::overwrite_existing, error);
    }
}

void noteWritten(const std::string& hostPath)
{
    if (!g_session)
        return;
    const std::optional<std::string> relative = relativeToUser(*g_session, hostPath);
    if (relative && g_session->seen.insert(*relative).second)
        host::log("writes %s", relative->c_str());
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
    if (!g_session)
        return;
    const char* audio = SDL_GetCurrentAudioDriver();
    host::log("audio driver %s", audio ? audio : "none");
    host::log("the program ends normally");
    if (std::FILE* log = std::exchange(g_session->log, nullptr))
        std::fclose(log);
}

}
