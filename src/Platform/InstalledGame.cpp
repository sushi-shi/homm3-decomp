#include "InstalledGame.h"

#include "Host.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <system_error>
#include <vector>

namespace platform::host {
namespace {

namespace fs = std::filesystem;

const char kTitle[] = "Heroes of Might and Magic III";

// The entry of folder with this name in any mix of upper and lower case.
fs::path entryNamed(const fs::path& folder, const char* name)
{
    std::error_code error;
    for (fs::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
        if (SDL_strcasecmp(at->path().filename().c_str(), name) == 0)
            return at->path();
    }
    return fs::path();
}

std::vector<fs::path> usualPlaces()
{
    std::vector<fs::path> places;
    // The program can lie in the game's folder. SDL names the folder of a
    // program, and for a Mac application the Resources folder inside it:
    //
    //   Heroes3/Heroes III.app/Contents/Resources/
    if (const char* base = SDL_GetBasePath()) {
        fs::path folder = fs::path(base).parent_path();
        places.push_back(folder);
#ifdef __APPLE__
        places.push_back(folder.parent_path().parent_path().parent_path());
#endif
    }
    if (const char* home = std::getenv("HOME")) {
        const fs::path steam = "steamapps/common/Heroes Of Might And Magic III";
#ifdef __APPLE__
        places.push_back(fs::path(home) / "Library/Application Support/Steam" / steam);
#else
        places.push_back(fs::path(home) / ".local/share/Steam" / steam);
        places.push_back(fs::path(home) / ".steam/steam" / steam);
        places.push_back(fs::path(home) / "GOG Games/HoMM 3 Complete");
#endif
    }
    return places;
}

struct Choice {
    std::mutex guard;
    std::string folder;
    std::string failure;
    std::atomic<bool> made{ false };
};

void SDLCALL onChoice(void* data, const char* const* folders, int)
{
    Choice& choice = *static_cast<Choice*>(data);
    {
        std::lock_guard<std::mutex> lock(choice.guard);
        if (!folders)
            choice.failure = SDL_GetError();
        else if (*folders)
            choice.folder = *folders;
    }
    choice.made = true;
}

// The system's own folder dialog. Empty when the player closes it.
std::string chooseFolder()
{
    Choice choice;
    SDL_ShowOpenFolderDialog(onChoice, &choice, nullptr, nullptr, false);
    while (!choice.made) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    std::lock_guard<std::mutex> lock(choice.guard);
    if (!choice.failure.empty())
        log("the folder dialog cannot be shown: %s", choice.failure.c_str());
    return choice.folder;
}

bool wantsToChoose(const std::string& problem)
{
    std::string text = problem.empty() ? "" : problem + "\n\n";
    text += "Choose the folder of your installed Heroes III Complete. "
            "It has the folders Data, Maps and MP3 in it.";
    const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit" },
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose..." },
    };
    SDL_MessageBoxData box = {};
    box.flags = SDL_MESSAGEBOX_INFORMATION;
    box.title = kTitle;
    box.message = text.c_str();
    box.numbuttons = 2;
    box.buttons = buttons;
    int pressed = 0;
    if (!SDL_ShowMessageBox(&box, &pressed)) {
        log("cannot ask for the installed game: %s", SDL_GetError());
        return false;
    }
    return pressed == 1;
}

// The player may choose the Data folder itself.
fs::path withoutDataFolder(fs::path folder)
{
    if (!folder.has_filename())
        folder = folder.parent_path();
    if (SDL_strcasecmp(folder.filename().c_str(), "Data") == 0)
        folder = folder.parent_path();
    return folder;
}

}

std::string installedGameProblem(const std::string& folder)
{
    std::error_code error;
    if (!fs::is_directory(folder, error))
        return folder + " is not a folder.";
    fs::path data = entryNamed(folder, "Data");
    std::string missing;
    for (const char* name : { "h3bitmap.lod", "h3sprite.lod", "heroes3.snd", "video.vid",
                              "h3ab_bmp.lod" }) {
        if (data.empty() || entryNamed(data, name).empty())
            missing += std::string(missing.empty() ? "" : ", ") + name;
    }
    if (missing.empty())
        return std::string();
    return folder + " has no Data folder with these files of Heroes III Complete: " + missing + ".";
}

std::string findInstalledGame(const std::string& configFolder, bool ask)
{
    const std::string remembered = configFolder + "/installed-game";
    std::string folder;
    std::string problem;
    if (std::ifstream file(remembered); file && std::getline(file, folder)) {
        problem = installedGameProblem(folder);
        if (problem.empty())
            return folder;
        log("%s (from %s)", problem.c_str(), remembered.c_str());
    }
    for (const fs::path& place : usualPlaces()) {
        if (installedGameProblem(place.string()).empty())
            return place.string();
    }
    if (!ask)
        return std::string();
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        log("SDL_Init: %s", SDL_GetError());
        return std::string();
    }
    folder.clear();
    while (wantsToChoose(problem)) {
        std::string chosen = chooseFolder();
        if (chosen.empty())
            continue;
        chosen = withoutDataFolder(chosen).string();
        problem = installedGameProblem(chosen);
        if (!problem.empty())
            continue;
        folder = chosen;
        std::error_code error;
        fs::create_directories(configFolder, error);
        std::ofstream file(remembered);
        file << folder << '\n';
        if (!file.flush())
            log("cannot remember the installed game in %s", remembered.c_str());
        break;
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return folder;
}

}
