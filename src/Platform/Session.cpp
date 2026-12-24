// The session folder: its log, its copies of the player's files and the
// crash handler. Session.h describes what a session keeps.
#include "Session.h"

#include "Host.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <set>
#include <system_error>
#include <vector>

#ifndef __EMSCRIPTEN__
#include <execinfo.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#endif

#if defined(__SANITIZE_ADDRESS__)
#define HOMM3_ADDRESS_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HOMM3_ADDRESS_SANITIZER 1
#endif
#endif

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
[[maybe_unused]] void (*g_flushRecording)() = nullptr;

// The crash handler has only these.
char g_crashPath[4096];
char g_screenPath[4096];
[[maybe_unused]] char g_stack[1 << 16];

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

#ifdef __EMSCRIPTEN__
// The browser build keeps no sessions (Host.cpp).
void installHandler()
{
}
#else
// --- The crash handler: only calls that are safe in a signal handler. ---

void put(i32 descriptor, const char* text)
{
    std::size_t length = std::strlen(text);
    while (length > 0) {
        ssize_t written = write(descriptor, text, length);
        if (written <= 0)
            return;
        text += written;
        length -= static_cast<std::size_t>(written);
    }
}

#ifdef __APPLE__
// Where the system loaded the program, and from which file; atos needs both.
std::uintptr_t g_loadAddress = 0;
const char* g_programPath = "";
#endif

void putNumber(i32 descriptor, u64 value, u32 base)
{
    char text[32];
    char* at = text + sizeof(text) - 1;
    *at = 0;
    do {
        *--at = "0123456789abcdef"[value % base];
        value /= base;
    } while (value);
    if (base == 16) {
        *--at = 'x';
        *--at = '0';
    }
    put(descriptor, at);
}

// The screen as a 24-bit BMP, as Window.cpp's saveScreen writes it.
void writeScreen(const char* path)
{
    const std::uint16_t* pixels = window::screen();
    if (!pixels)
        return;
    i32 descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (descriptor < 0)
        return;
    const i32 rowBytes = window::kWidth * 3;
    const std::uint32_t imageBytes = rowBytes * window::kHeight;
    u8 header[54] = { 'B', 'M' };
    auto put32 = [&](i32 at, std::uint32_t value) {
        for (i32 i = 0; i < 4; ++i)
            header[at + i] = static_cast<u8>(value >> (8 * i));
    };
    put32(2, 54 + imageBytes);
    put32(10, 54);
    put32(14, 40);
    put32(18, window::kWidth);
    put32(22, window::kHeight);
    header[26] = 1;
    header[28] = 24;
    put32(34, imageBytes);
    if (write(descriptor, header, sizeof(header)) == sizeof(header)) {
        static u8 row[window::kWidth * 3];
        for (i32 y = window::kHeight - 1; y >= 0; --y) {
            const std::uint16_t* line = pixels + y * window::kWidth;
            for (i32 x = 0; x < window::kWidth; ++x) {
                i32 r = (line[x] >> 11) & 0x1f;
                i32 g = (line[x] >> 5) & 0x3f;
                i32 b = line[x] & 0x1f;
                row[x * 3 + 0] = static_cast<u8>((b << 3) | (b >> 2));
                row[x * 3 + 1] = static_cast<u8>((g << 2) | (g >> 4));
                row[x * 3 + 2] = static_cast<u8>((r << 3) | (r >> 2));
            }
            if (write(descriptor, row, sizeof(row)) != static_cast<ssize_t>(sizeof(row)))
                break;
        }
    }
    close(descriptor);
}

void onSignal(i32 signal, siginfo_t* info, void*)
{
    bool fault = signal != SIGTERM && signal != SIGINT && signal != SIGHUP;
    i32 descriptor = open(g_crashPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (descriptor >= 0) {
        put(descriptor, fault ? "Heroes III crashed: signal " : "Heroes III was stopped: signal ");
        putNumber(descriptor, static_cast<u32>(signal), 10);
        put(descriptor, " (");
        put(descriptor, strsignal(signal));
        put(descriptor, ")");
        if (fault) {
            put(descriptor, ", address ");
            putNumber(descriptor, reinterpret_cast<std::uintptr_t>(info->si_addr), 16);
        }
        put(descriptor, ", game clock ");
        putNumber(descriptor, host::ticks(), 10);
#ifdef __APPLE__
        put(descriptor, "\n\nBacktrace (atos -o \"");
        put(descriptor, g_programPath);
        put(descriptor, "\" -l ");
        putNumber(descriptor, g_loadAddress, 16);
        put(descriptor, " <address> names the lines):\n");
#else
        put(descriptor, "\n\nBacktrace (addr2line -f -C -e heroes3 <offset> names the lines):\n");
#endif
        void* frames[128];
        i32 count = backtrace(frames, 128);
        backtrace_symbols_fd(frames, count, descriptor);
#ifndef __APPLE__
        // The executable mappings place the addresses above.
        put(descriptor, "\nExecutable mappings:\n");
        i32 maps = open("/proc/self/maps", O_RDONLY);
        if (maps >= 0) {
            static char line[1024];
            std::size_t length = 0;
            char byte;
            while (read(maps, &byte, 1) == 1) {
                if (length + 1 < sizeof(line))
                    line[length++] = byte;
                if (byte != '\n')
                    continue;
                line[length] = 0;
                // "start-end perms ...": the third letter of perms is x.
                const char* perms = std::strchr(line, ' ');
                if (perms && perms[1] && perms[2] && perms[3] == 'x')
                    put(descriptor, line);
                length = 0;
            }
            close(maps);
        }
#endif
        close(descriptor);
    }
    writeScreen(g_screenPath);
    if (g_flushRecording)
        g_flushRecording();
    put(2, "[homm3] ");
    put(2, fault ? "crashed" : "stopped");
    put(2, "; the session's folder keeps the evidence: ");
    put(2, g_crashPath);
    put(2, "\n");
    // The default action follows: a core dump, or the end of the program.
    struct sigaction standard;
    std::memset(&standard, 0, sizeof(standard));
    standard.sa_handler = SIG_DFL;
    sigaction(signal, &standard, nullptr);
    raise(signal);
}

void installHandler()
{
    // backtrace loads its unwinder on first use, which is not safe in a
    // signal handler; use it once now.
    void* frames[4];
    backtrace(frames, 4);
#ifdef __APPLE__
    g_loadAddress = reinterpret_cast<std::uintptr_t>(_dyld_get_image_header(0));
    g_programPath = _dyld_get_image_name(0);
#endif

    stack_t alternate;
    alternate.ss_sp = g_stack;
    alternate.ss_size = sizeof(g_stack);
    alternate.ss_flags = 0;
    sigaltstack(&alternate, nullptr);

    struct sigaction action;
    std::memset(&action, 0, sizeof(action));
    action.sa_sigaction = onSignal;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    sigemptyset(&action.sa_mask);
    // AddressSanitizer reports faults itself.
#ifndef HOMM3_ADDRESS_SANITIZER
    for (i32 signal : { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT })
        sigaction(signal, &action, nullptr);
#endif
    for (i32 signal : { SIGTERM, SIGINT, SIGHUP })
        sigaction(signal, &action, nullptr);
}
#endif

}

bool startup(const std::string& userRoot, std::string& recordPath)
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
        return false;
    }
    g_folder = folder.string();
    g_start = (folder / "start").string();
    g_log = std::fopen((folder / "session.log").c_str(), "w");
    std::snprintf(g_crashPath, sizeof(g_crashPath), "%s/crash.txt", g_folder.c_str());
    std::snprintf(g_screenPath, sizeof(g_screenPath), "%s/last-screen.bmp", g_folder.c_str());
    g_active = true;
    recordPath = (folder / "input.replay.gz").string();
    // The settings are read before the game asks for any file.
    noteRead(userRoot + "/registry.reg");
    installHandler();
    return true;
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
