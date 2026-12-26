// The Mac.
#include "../Desktop/Desktop.h"
#include "../Hosted/FileName.h"
#include "../Hosted/Host.h"
#include "../Hosted/System.h"

#include <SDL3/SDL_filesystem.h>

#include <mach-o/dyld.h>

#include <cstdint>

namespace {

namespace fs = std::filesystem;

fs::path applicationSupport()
{
    return fs::path(platform::host::environment("HOME")) / "Library/Application Support";
}

// Where the system loaded the program, and from which file. A signal
// handler may not ask the loader.
const std::uintptr_t g_loadAddress =
    reinterpret_cast<std::uintptr_t>(_dyld_get_image_header(0));
const char* const g_program = _dyld_get_image_name(0);

}

// Draw with the screen's own pixels. Without this a Retina screen shows a
// picture of half the size, enlarged and blurred.
const platform::system::WindowKind platform::system::kWindow = {
    SDL_WINDOW_HIGH_PIXEL_DENSITY,
    SDL_SCALEMODE_NEAREST,
    FullScreen::ByGame,
    WindowSize::Game,
    ScreenShape::Window,
    Showing::AtOnce,
    QuitRequests::Once,
};

std::string platform::system::playerFolder()
{
    return (applicationSupport() / "homm3").string();
}

fs::path platform::desktop::configFolder()
{
    return applicationSupport() / "homm3";
}

// The application can lie in the game's folder. SDL names the Resources
// folder inside it, and the folder of a bare program:
//
//     Heroes3/Heroes III.app/Contents/Resources/
std::vector<fs::path> platform::desktop::usualPlaces()
{
    const fs::path base = SDL_GetBasePath();
    return {
        base,
        base / "../../..",
        applicationSupport() / "Steam/steamapps/common/Heroes Of Might And Magic III",
    };
}

// A Mac's volumes take only UTF-8 for a name.
std::string platform::system::hostName(const std::string& gameName)
{
    return files::utf8Name(gameName);
}

std::string platform::system::gameName(const std::string& hostName)
{
    return files::nameFromUtf8(hostName);
}

void platform::desktop::describeAddresses(i32 descriptor)
{
    put(descriptor, "atos -o \"");
    put(descriptor, g_program);
    put(descriptor, "\" -l ");
    putNumber(descriptor, g_loadAddress, 16);
    put(descriptor, " <address> names the lines.\n");
}
