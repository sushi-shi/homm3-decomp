#include "InstalledGame.h"

#include "../Hosted/Host.h"
#include "Desktop.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <fstream>
#include <future>
#include <system_error>
#include <utility>

namespace platform::desktop {
namespace {

namespace fs = std::filesystem;

const char kTitle[] = "Heroes of Might and Magic III";

// The entry of folder with this name in any mix of upper and lower case.
std::optional<fs::path> entryNamed(const fs::path& folder, const char* name)
{
    std::error_code error;
    for (fs::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
        if (SDL_strcasecmp(at->path().filename().string().c_str(), name) == 0)
            return at->path();
    }
    return std::nullopt;
}

using Choice = std::optional<fs::path>;

// SDL may call this from a thread of the system's dialog.
void SDLCALL onChoice(void* data, const char* const* folders, i32)
{
    Choice choice;
    if (!folders)
        host::log("the folder dialog cannot be shown: %s", SDL_GetError());
    else if (*folders)
        choice = *folders;
    static_cast<std::promise<Choice>*>(data)->set_value(choice);
}

// The system's own folder dialog. Nothing when the player closes it.
Choice chooseFolder()
{
    std::promise<Choice> promise;
    std::future<Choice> choice = promise.get_future();
    SDL_ShowOpenFolderDialog(onChoice, &promise, nullptr, nullptr, false);
    while (choice.wait_for(std::chrono::milliseconds(10)) != std::future_status::ready)
        SDL_PumpEvents();
    return choice.get();
}

bool wantsToChoose(const InstalledGame::Problem& problem)
{
    std::string text = problem.empty() ? "" : problem + "\n\n";
    text += "Choose the folder of your installed Heroes III Complete. "
            "It has the folders Data, Maps and MP3 in it.";
    enum { quit, choose };
    const SDL_MessageBoxButtonData buttons[] = {
        { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, quit, "Quit" },
        { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, choose, "Choose..." },
    };
    SDL_MessageBoxData box = {};
    box.flags = SDL_MESSAGEBOX_INFORMATION;
    box.title = kTitle;
    box.message = text.c_str();
    box.numbuttons = SDL_arraysize(buttons);
    box.buttons = buttons;
    i32 pressed = quit;
    if (!SDL_ShowMessageBox(&box, &pressed))
        host::log("cannot ask for the installed game: %s", SDL_GetError());
    return pressed == choose;
}

void remember(const fs::path& file, const InstalledGame& game)
{
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    std::ofstream out(file);
    out << game.folder().string() << '\n';
    if (!out.flush())
        host::log("cannot remember the installed game in %s", file.string().c_str());
}

// Asks until the player names an installed game or gives up.
std::optional<InstalledGame> askForGame(InstalledGame::Problem problem)
{
    while (wantsToChoose(problem)) {
        const Choice choice = chooseFolder();
        if (!choice)
            continue;
        auto found = InstalledGame::in(*choice);
        if (auto* game = std::get_if<InstalledGame>(&found))
            return std::move(*game);
        problem = std::get<InstalledGame::Problem>(found);
    }
    return std::nullopt;
}

}

InstalledGame::InstalledGame(fs::path folder) : m_folder(std::move(folder)) {}

std::variant<InstalledGame, InstalledGame::Problem> InstalledGame::in(const fs::path& named)
{
    const fs::path folder = host::gameFolder(named);
    std::error_code error;
    if (!fs::is_directory(folder, error))
        return folder.string() + " is not a folder.";
    const std::optional<fs::path> data = entryNamed(folder, "Data");
    std::string missing;
    for (const char* name : { "h3bitmap.lod", "h3sprite.lod", "heroes3.snd", "video.vid",
                              "h3ab_bmp.lod" }) {
        if (!data || !entryNamed(*data, name))
            missing += (missing.empty() ? "" : ", ") + std::string(name);
    }
    if (missing.empty())
        return InstalledGame(folder);
    return folder.string() + " has no Data folder with these files of Heroes III Complete: "
        + missing + ".";
}

std::optional<InstalledGame> findInstalledGame(const fs::path& configFolder, system::Ask ask)
{
    const fs::path remembered = configFolder / "installed-game";
    InstalledGame::Problem problem;
    std::ifstream file(remembered);
    for (std::string line; std::getline(file, line);) {
        auto found = InstalledGame::in(line);
        if (auto* game = std::get_if<InstalledGame>(&found))
            return std::move(*game);
        problem = std::get<InstalledGame::Problem>(found);
        host::log("%s (from %s)", problem.c_str(), remembered.string().c_str());
    }
    for (const fs::path& place : usualPlaces()) {
        auto found = InstalledGame::in(place);
        if (auto* game = std::get_if<InstalledGame>(&found))
            return std::move(*game);
    }
    if (ask == system::Ask::Nobody)
        return std::nullopt;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        host::log("SDL_Init: %s", SDL_GetError());
        return std::nullopt;
    }
    std::optional<InstalledGame> chosen = askForGame(std::move(problem));
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    if (chosen)
        remember(remembered, *chosen);
    return chosen;
}

}

std::optional<std::string> platform::system::installedGame(Ask ask)
{
    const std::optional<desktop::InstalledGame> game =
        desktop::findInstalledGame(desktop::configFolder(), ask);
    if (!game)
        return std::nullopt;
    return game->folder().string();
}
