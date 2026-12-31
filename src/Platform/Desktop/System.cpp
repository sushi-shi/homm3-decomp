// What Linux and the Mac do alike.
#include "../Host.h"
#include "../System.h"
#include "Desktop.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <execinfo.h>
#include <fcntl.h>
#include <iterator>
#include <sys/file.h>
#include <thread>
#include <unistd.h>

namespace platform::system {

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

// The lock goes with the descriptor, which programs that this one starts do not
// get.
bool holdFile(const std::string& hostPath)
{
    const i32 descriptor = open(hostPath.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (descriptor == -1)
        return false;
    if (flock(descriptor, LOCK_EX | LOCK_NB) == 0)
        return true;
    close(descriptor);
    return false;
}

// The new program takes this one's process, whose descriptors close.
void startAgain(char** arguments)
{
    const std::filesystem::path program = desktop::programFile();
    execv(program.c_str(), arguments);
    host::log("cannot start %s again: %s", program.c_str(), std::strerror(errno));
    std::_Exit(EXIT_FAILURE);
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
