// What Linux and the Mac do alike.
#include "../Hosted/Host.h"
#include "../Hosted/System.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <execinfo.h>
#include <iterator>
#include <thread>

namespace platform::system {

// The program needs nothing before the host starts.
bool prepare()
{
    return true;
}

void beforeExit(void (*function)())
{
    std::atexit(function);
}

void endAtOnce(i32 status)
{
    std::_Exit(status);
}

// The system finds a core.
void placeReader() {}

void showError(const char* caption, const char* text)
{
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, caption, text, nullptr))
        host::report("notice", "cannot be shown: %s", SDL_GetError());
}

// One step, so there is nothing to finish.
bool replaceFile(const std::string& finished, const std::string& name)
{
    return std::rename(finished.c_str(), name.c_str()) == 0;
}

void finishReplacing(const std::string&, const std::string&) {}

// SDL tells of every device.
void startControls() {}
void pollControls(i32, i32, const GiveInput&) {}

bool editText(std::u32string&, i32)
{
    return false;
}

void sleepUntil(std::chrono::steady_clock::time_point moment)
{
    std::this_thread::sleep_until(moment);
}

// The system runs beside the program.
void giveTurn() {}

void setSdlHints()
{
    // About 12 ms a block: a sound starts with what is seen.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
}

audio::SoundPointer movieSound(movie::Movie& movie)
{
    return movie.sound();
}

void writeBacktrace(std::FILE* file)
{
    void* calls[16];
    std::fflush(file);
    backtrace_symbols_fd(calls, backtrace(calls, 16), fileno(file));
}

void callers(void** addresses, i32 count)
{
    // The first two are this function and its caller.
    void* calls[18];
    const i32 found = backtrace(calls, static_cast<i32>(std::size(calls)));
    std::copy_n(calls + 2, std::clamp(found - 2, 0, count), addresses);
}

}
