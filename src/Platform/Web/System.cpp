// The browser. web/shell.html mounts the two folders and starts the program.
#include "../Hosted/FileName.h"
#include "../Hosted/Host.h"
#include "../Hosted/System.h"

#include <SDL3/SDL.h>

#include <emscripten.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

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

// The page sizes the canvas; SDL makes it that many device pixels. The page
// scales the screen by any factor, and pixel art keeps the pixels sharp and
// of equal size, blending only the edges between them.
const WindowKind kWindow = {
    SDL_WINDOW_HIGH_PIXEL_DENSITY,
    SDL_SCALEMODE_PIXELART,
    FullScreen::ByPlayer,
    WindowSize::Game,
    ScreenShape::Fixed,
    Showing::AtOnce,
    QuitRequests::Once,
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
