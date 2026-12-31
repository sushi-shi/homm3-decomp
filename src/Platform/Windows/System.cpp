// Windows: where the player's files and the installed game are, the timer, and the calls that led somewhere.
#include "../Desktop/Desktop.h"
#include "../FileName.h"
#include "../Host.h"
#include "../System.h"

#include <SDL3/SDL.h>

#include <windows.h>
#include <timeapi.h>

#include <algorithm>
#include <iterator>
#include <thread>

namespace {

namespace fs = std::filesystem;

// Windows' timer wakes a program every 15.6 ms unless asked for more, and the
// game waits single milliseconds.
struct FineTimer {
    FineTimer() { timeBeginPeriod(1); }
    ~FineTimer() { timeEndPeriod(1); }
};
const FineTimer g_fineTimer;

fs::path applicationData()
{
    return fs::path(platform::host::environment("APPDATA")) / "homm3";
}

}

const platform::system::WindowKind platform::system::kWindow = {
    SDL_WINDOW_HIGH_PIXEL_DENSITY,
    SDL_SCALEMODE_NEAREST,
    FullScreen::ByGame,
    true,
};

void platform::system::sleepUntil(std::chrono::steady_clock::time_point moment)
{
    std::this_thread::sleep_until(moment);
}

void platform::system::giveTurn() {}

void platform::system::setSdlHints()
{
    // About 12 ms a block: a sound starts with what is seen.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
}

platform::audio::SoundPointer platform::system::movieSound(movie::Movie& movie)
{
    return movie.sound();
}

std::string platform::system::playerFolder()
{
    return applicationData().generic_string();
}

fs::path platform::desktop::configFolder()
{
    return applicationData();
}

// The program can lie in the game's folder.
std::vector<fs::path> platform::desktop::usualPlaces()
{
    return {
        SDL_GetBasePath(),
        "C:/GOG Games/HoMM 3 Complete",
        "C:/Program Files (x86)/GOG Galaxy/Games/HoMM 3 Complete",
        "C:/Program Files (x86)/Steam/steamapps/common/Heroes Of Might And Magic III",
    };
}

// Windows' names are Unicode, and the manifest makes them UTF-8 here.
std::string platform::system::hostName(const std::string& gameName)
{
    return files::utf8Name(gameName);
}

std::string platform::system::gameName(const std::string& hostName)
{
    return files::nameFromUtf8(hostName);
}

// Open for this program and shared with no other. Windows closes it.
bool platform::system::holdFile(const std::string& hostPath)
{
    return CreateFileA(hostPath.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)
        != INVALID_HANDLE_VALUE;
}

void platform::system::callers(void** addresses, i32 count)
{
    // Not this function and its caller.
    void* calls[16];
    const i32 found = CaptureStackBackTrace(2, static_cast<ULONG>(std::size(calls)), calls, nullptr);
    std::copy_n(calls, std::clamp(found, 0, count), addresses);
}

void platform::system::writeBacktrace(std::FILE* file)
{
    void* calls[16];
    const i32 found = CaptureStackBackTrace(0, static_cast<ULONG>(std::size(calls)), calls, nullptr);
    for (i32 i = 0; i < found; ++i)
        std::fprintf(file, "%p\n", calls[i]);
}
