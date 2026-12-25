// The Nintendo Switch. Console.h has what only it needs.
#include "../Hosted/FileName.h"
#include "../Hosted/Host.h"
#include "../Hosted/System.h"
#include "Console.h"
#include "Controls.h"
#include "Platform/Pointer.h"
#include "Platform/ReadAhead.h"

#include <SDL3/SDL.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <switch.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace platform::system {

// The console scales the screen by 1.2 or, in its dock, 1.8. Pixel art keeps
// the pixels sharp and of equal size, blending only the edges between them.
// There is nothing but full screen: 720 lines, and 1080 when the console
// goes into its dock.
const WindowKind kWindow = {
    0,
    SDL_SCALEMODE_PIXELART,
    FullScreen::ByPlayer,
    WindowSize::Display,
    ScreenShape::Window,
    Showing::WaitsForDisplay,
    QuitRequests::Repeated,
};

bool prepare()
{
    gamepad = Gamepad::Leads;
    return console::prepare();
}

void beforeExit(void (*function)())
{
    console::beforeExit(function);
}

// The console's loader unmaps a program that ended but leaves its threads
// running: SDL's would mix on, in memory that is gone.
void endAtOnce(i32 status)
{
    audio::close();
    endReadAhead();
    std::_Exit(status);
}

// The game's thread has the first core and goes before this one there, and
// the sound has the second.
void placeReader()
{
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, 1u << 2);
}

void showError(const char* caption, const char* text)
{
    console::showError(caption, text);
}

// The console renames no file over another. A stop between the two steps
// leaves only the finished file.
bool replaceFile(const std::string& finished, const std::string& name)
{
    if (std::remove(name.c_str()) != 0 && errno != ENOENT)
        return false;
    return std::rename(finished.c_str(), name.c_str()) == 0;
}

void finishReplacing(const std::string& finished, const std::string& name)
{
    struct stat status;
    if (stat(name.c_str(), &status) != 0 && stat(finished.c_str(), &status) == 0)
        std::rename(finished.c_str(), name.c_str());
}

void startControls()
{
    console::startControls();
}

void pollControls(i32 pointerX, i32 pointerY, const GiveInput& give)
{
    console::pollControls(pointerX, pointerY, give);
}

bool editText(std::u32string& text, i32 longest)
{
    return console::editText(text, longest);
}

void sleepUntil(std::chrono::steady_clock::time_point moment)
{
    std::this_thread::sleep_until(moment);
}

// The system runs beside the program.
void giveTurn() {}

// console::prepare has named both folders and looked for the game.
std::string playerFolder()
{
    return host::environment("HOMM3_USER_DATA");
}

std::optional<std::string> installedGame(Ask)
{
    return std::nullopt;
}

// The card's names are Unicode.
std::string hostName(const std::string& gameName)
{
    return files::utf8Name(gameName);
}

std::string gameName(const std::string& hostName)
{
    return files::nameFromUtf8(hostName);
}

void setSdlHints()
{
    // About 23 ms: the console's renderer takes a block every 5 ms at best.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "1024");
}

audio::SoundPointer movieSound(movie::Movie& movie)
{
    return movie.sound();
}

// The console's system writes its own crash reports.
void installCrashHandler(const std::string&, const std::string&) {}
void writeBacktrace(std::FILE*) {}
void callers(void**, i32) {}

}

// The console's C library declares pread and lacks it. The game's threads
// take turns, so nobody sees the descriptor moved.
extern "C" ssize_t pread(i32 descriptor, void* data, size_t size, off_t offset)
{
    const off_t before = lseek(descriptor, 0, SEEK_CUR);
    if (before < 0 || lseek(descriptor, offset, SEEK_SET) < 0)
        return -1;
    const ssize_t got = read(descriptor, data, size);
    lseek(descriptor, before, SEEK_SET);
    return got;
}
