// Linux, and what else follows the XDG folders.
#include "../Desktop/Desktop.h"
#include "../Hosted/Host.h"
#include "../Hosted/System.h"

#include <SDL3/SDL_filesystem.h>

#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;

fs::path home()
{
    return platform::host::environment("HOME");
}

// The port's folder below one of the XDG folders.
fs::path below(const char* variable, const char* usual)
{
    const std::string base = platform::host::environment(variable);
    return (base.empty() ? home() / usual : fs::path(base)) / "homm3";
}

}

const platform::system::WindowKind platform::system::kWindow = {
    0,
    SDL_SCALEMODE_NEAREST,
    FullScreen::ByGame,
    WindowSize::Game,
    ScreenShape::Window,
    Showing::AtOnce,
    QuitRequests::Once,
};

std::string platform::system::playerFolder()
{
    return below("XDG_DATA_HOME", ".local/share").string();
}

fs::path platform::desktop::configFolder()
{
    return below("XDG_CONFIG_HOME", ".config");
}

std::vector<fs::path> platform::desktop::usualPlaces()
{
    const fs::path steam = "steamapps/common/Heroes Of Might And Magic III";
    return {
        SDL_GetBasePath(),
        home() / ".local/share/Steam" / steam,
        home() / ".steam/steam" / steam,
        home() / "GOG Games/HoMM 3 Complete",
    };
}

// Linux takes any bytes for a name.
std::string platform::system::hostName(const std::string& gameName)
{
    return gameName;
}

std::string platform::system::gameName(const std::string& hostName)
{
    return hostName;
}

// The executable mappings place the addresses of the backtrace.
void platform::desktop::describeAddresses(i32 descriptor)
{
    put(descriptor, "Executable mappings:\n");
    const i32 maps = open("/proc/self/maps", O_RDONLY);
    static char line[1024];
    std::size_t length = 0;
    for (char byte; read(maps, &byte, 1) == 1;) {
        if (length + 1 < sizeof(line))
            line[length++] = byte;
        if (byte != '\n')
            continue;
        line[length] = 0;
        length = 0;
        // "start-end perms ...": the third letter of perms is x.
        if (std::strchr(line, ' ')[3] == 'x')
            put(descriptor, line);
    }
    close(maps);
    put(descriptor, "\naddr2line -f -C -e heroes3 <offset> names the lines.\n");
}
