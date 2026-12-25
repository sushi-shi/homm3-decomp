#include "Console.h"
#include "Profile.h"

#include "fixed_ints.h"

#include <switch.h>

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <sys/stat.h>
#include <utility>

namespace platform::console {
namespace {

// The SD card is the default device, so these are paths that start with
// '/', which Files.h takes for the host's.
const char kFolder[] = "/switch/homm3";
// Beside the game, which can so be replaced as a whole.
const char kSavesFolder[] = "/switch/homm3-saves";

void (*g_beforeExit)() = nullptr;

bool exists(const std::string& path)
{
    struct stat status;
    return stat(path.c_str(), &status) == 0;
}

// The folder of the player's profile, or none when the player chose none.
std::optional<std::string> profileFolder()
{
    const std::optional<Profile> profile = chooseProfile();
    if (!profile)
        return std::nullopt;
    const std::string folder = std::string(kSavesFolder) + "/" + profile->id;
    mkdir(kSavesFolder, 0777);
    mkdir(folder.c_str(), 0777);
    // The folder's name tells a person nothing.
    if (std::FILE* file = std::fopen((folder + "/profile.txt").c_str(), "w")) {
        std::fprintf(file, "%s\n", profile->nickname.c_str());
        std::fclose(file);
    }
    return folder;
}

}

void beforeExit(void (*function)())
{
    g_beforeExit = function;
}

bool prepare()
{
    const std::string folder = kFolder;
    mkdir("/switch", 0777);
    mkdir(kFolder, 0777);
    std::string log = folder + "/log.txt";
    if (std::freopen(log.c_str(), "w", stderr))
        std::setvbuf(stderr, nullptr, _IOLBF, 4096);
    setenv("HOMM3_DATA", kFolder, 0);
    // The card is slow to write to, so sessions are not recorded.
    setenv("HOMM3_INPUT_RECORD", "off", 0);

    const std::string data = std::getenv("HOMM3_DATA");
    if (!exists(data + "/Data/H3bitmap.lod")) {
        showError("Heroes III Complete is not on the SD card.",
                  "Copy the folders Data, Maps and Mp3 of an installed Heroes III Complete to\n"
                  "sdmc:/switch/homm3/\n"
                  "so that sdmc:/switch/homm3/Data/H3bitmap.lod exists.");
        return false;
    }
    if (std::getenv("HOMM3_USER_DATA"))
        return true;
    const std::optional<std::string> player = profileFolder();
    if (!player) {
        showError("No user was chosen.",
                  "Heroes III keeps the saved games of each user apart.\n"
                  "Start it again and choose one.");
        return false;
    }
    setenv("HOMM3_USER_DATA", player->c_str(), 1);
    return true;
}

void showError(const char* text, const char* details)
{
    ErrorApplicationConfig config;
    errorApplicationCreate(&config, text, details);
    errorApplicationShow(&config);
}

}

// The linker sends every call of exit here (--wrap=exit).
extern "C" [[noreturn]] void __real_exit(i32 status);
extern "C" [[noreturn]] void __wrap_exit(i32 status)
{
    // An exit from within the function ends the program.
    if (void (*function)() = std::exchange(platform::console::g_beforeExit, nullptr))
        function();
    __real_exit(status);
}
