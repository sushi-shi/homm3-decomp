// The browser. web/shell.html mounts the two folders and starts the program.
#include "../FileName.h"
#include "../System.h"

#include <SDL3/SDL_hints.h>

#include <emscripten.h>

#include <cstdlib>
#include <vector>

namespace platform::system {

// The page sizes the canvas; SDL makes it that many device pixels. The page
// scales the screen by any factor, and pixel art keeps the pixels sharp and
// of equal size, blending only the edges between them.
const WindowKind kWindow = {
    SDL_WINDOW_HIGH_PIXEL_DENSITY,
    SDL_SCALEMODE_PIXELART,
    FullScreen::ByPlayer,
    false,
};

std::string playerFolder()
{
    return "/user";
}

// The page asks for the game before it starts the program.
std::optional<std::string> installedGame(Ask)
{
    return "/game";
}

// The page's file system has Unicode names.
std::string hostName(const std::string& gameName)
{
    return files::utf8Name(gameName);
}

std::string gameName(const std::string& hostName)
{
    return files::nameFromUtf8(hostName);
}

// All pages of this address share the player's folder. The browser's lock is
// held until the page is left: after that the browser can keep the page for the
// way back, and the lock with it, while the next one asks. A page that came over
// plain http from another computer has no locks and does not know of the others.
EM_ASYNC_JS(bool, homm3_hold, (const char* path), {
    if (!navigator.locks) return true;
    const name = UTF8ToString(path);
    const untilLeft = () => new Promise((resolve) => addEventListener('pagehide', resolve, { once: true }));
    const isHeld = await new Promise((resolve) => {
        navigator.locks.request(name, { ifAvailable: true }, (lock) => {
            resolve(!!lock);
            return lock && untilLeft();
        });
    });
    if (isHeld) {
        addEventListener('pageshow', (event) => {
            if (event.persisted) navigator.locks.request(name, untilLeft);
        });
    }
    return isHeld;
});

bool holdFile(const std::string& hostPath)
{
    return homm3_hold(hostPath.c_str());
}

// The page says that the game has ended, and its button starts it again.
void startAgain(char**)
{
    std::exit(EXIT_SUCCESS);
}

void setSdlHints()
{
    // SDL would give the browser a turn at every presented frame and every
    // delay, each a timer of at least a millisecond; Time.cpp gives them.
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY, "0");
}

// The page's sound device cannot wait for a piece of a file, so the whole
// sound is decoded first.
audio::SoundPointer movieSound(movie::Movie& movie)
{
    const movie::Audio& decoded = movie.audio();
    if (decoded.samples.empty())
        return nullptr;
    auto sound = std::make_shared<audio::Sound>();
    sound->rate = decoded.rate;
    sound->channels = decoded.channels;
    sound->samples = decoded.samples;
    return sound;
}

// A page gets no signals, and the browser's console shows where a program
// stopped.
void installCrashHandler(const std::string&, const std::string&) {}

void writeBacktrace(std::FILE* file)
{
    std::vector<char> text(1 << 14);
    emscripten_get_callstack(EM_LOG_C_STACK, text.data(), static_cast<i32>(text.size()));
    std::fputs(text.data(), file);
}

// WebAssembly code cannot see return addresses.
void callers(void**, i32) {}

}
